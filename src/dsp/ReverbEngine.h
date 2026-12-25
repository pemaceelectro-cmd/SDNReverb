// SDNReverb - reverb engine: direct sound and first-order reflections of the
// room picked up by a microphone array, scattering delay network (SDN) for the
// higher orders, early diffuse field, inter-capsule coherence and width.
//
//   in ---------------------> direct sound, per capsule -----------------------> capsules -> L/R -> dry
//    \-> pre-delay -+-> first-order reflections (image sources), per capsule ---+
//                   |                                                           +-> capsules -> L/R -> width -> wet
//                   +-> diffusion -> SDN: one node per surface, per capsule ----+
//                   |                                                           |
//                   +-> early diffuse field -> all-pass -> coherence mix -------+
//
// The SDN (Sdn.h) renders every reflection from the second order on (or from
// the first, in "SDN nodes" mode), with its nodes on the walls, the ceiling and
// the floor. Each capsule reads every node with its own delay and pattern gain,
// so the late field arrives from the directions of the surfaces. Its losses are
// designed from the decay time of each band, so the tail decays at the room's
// RT60 (or the drawn curve).
//
// The early diffuse field (EarlyDiffuse.h) is the energy scattered by the
// surfaces: it starts at the direct sound, grows with the number of reflections,
// and fades out while the network builds up. It is mixed to the capsules with the
// diffuse-field coherence of the array.
//
// Each capsule of the array gets the direct sound and the image sources with
// its own delay and pattern gain, and one diffuse late signal whose coherence
// with the other capsules follows the array geometry (spaced omnis decorrelate
// above a frequency set by their spacing; coincident capsules stay partly
// coherent at every frequency). The capsules are then mixed to left and right
// by the array (pairs, Decca tree centre, Mid-Side decoding).
//
// Output formats (M6): the capsules are mixed to up to 8 output channels
// (stereo, 5.1, 7.1 or binaural, spatial/MicArray.h). A binaural ear sums its
// high part directly and the difference (low - high) through a one-pole
// low-pass at 2c/a (the Brown and Duda head-shadow filter). Width works on the
// left/right pairs (L/R, Ls/Rs, Lss/Rss).
//
// Independent of iPlug2. Settings may change every block: the derived data
// (geometry, reflections, nodes, decay times, filter designs) are recomputed at
// most every kDesignInterval samples while values move, continuous values are
// smoothed, and changes of the network's topology (another plan, other wall
// links) crossfade between two network instances.
#pragma once

#include "acoustics/Room.h"
#include "dsp/Allpass.h"
#include "dsp/AttenuationEq.h"
#include "dsp/DelayLine.h"
#include "dsp/EarlyDiffuse.h"
#include "dsp/EarlyReflections.h"
#include "dsp/Sdn.h"
#include "spatial/MicArray.h"

#include <array>
#include <vector>

namespace sdnr::dsp {

struct ReverbSettings
{
  // Scattering delay network
  int sdnReach = 0;                // walls linked up to this distance along the plan (ceiling and floor: all); 0 = auto
  bool sdnMaterialFilters = false; // line filters from the surface materials (else from the target decay)
  bool sdnFirstOrder = false;      // the nodes render the first-order reflections (else the image sources do)
  double diffusion = 0.3;          // 0..1, input diffusion
  double modRateHz = 0.4;
  double modDepthMs = 0.25;
  double matrixModRateHz = 2.0;    // time-varying matrix: rotation rate
  double matrixModRad = 1.2;       // time-varying matrix: rotation depth (0 = fixed matrix)
  double lineAllpassGain = 0.1;    // all-pass in each network line (0 = plain delay)

  // Decay
  BandArray bandFreqs = DefaultBandFreqs();
  acoustics::DecayMode decayMode = acoustics::DecayMode::Physical;
  BandArray rt60 = DefaultRt60();  // manual decay times (seconds)
  BandArray trims = { 1., 1., 1., 1., 1., 1., 1., 1., 1., 1., 1., 1. }; // hybrid mode
  double decayScale = 1.;          // multiplies every decay time

  // Room, positions and materials (room.scale is the "Size" control)
  acoustics::RoomSettings room;
  bool stereoSource = true;        // false: one centre source fed by (L + R) / 2

  // Microphone array at the listening point
  spatial::ArraySettings mics;

  // Mix
  double preDelayMs = 0.;
  double earlyGain = 1.;           // linear
  double lateGain = 1.;            // linear
  double scattering = 0.2;         // early diffuse field: scattering coefficient of the surfaces, 0..1 (0 = off)
  double diffuseGain = 1.;         // early diffuse field level, linear
  double spatialization = 0.;      // 0 = normalized propagation, 1 = fully spatialized
  double width = 1.;               // 0 = mono, 1 = natural, 2 = extra wide
};

class ReverbEngine
{
public:
  static constexpr double kMaxPreDelayMs = 500.;
  static constexpr double kMaxEarlyDelayS = 1.2;  // longest order-2 path (largest room)
  static constexpr double kMaxLateDelayS = 0.05;
  static constexpr int kDesignInterval = 256;     // samples between redesigns while values move

  /** Allocates everything for this sample rate. Not real-time safe. */
  void Prepare(double sampleRate);

  /** Silences all internal state and jumps to the current settings. */
  void Reset();

  /** New target settings; applied smoothly by Process(). */
  void SetSettings(const ReverbSettings& settings);

  /** Renders the wet signal, first two output channels (overwrites wetL/wetR). In-place use is allowed. */
  void Process(const float* inL, const float* inR, float* wetL, float* wetR, int nFrames)
  {
    Process(inL, inR, wetL, wetR, nullptr, nullptr, nFrames);
  }

  /** Renders the wet signal and the spatialized direct sound (dry), first two output channels. */
  void Process(const float* inL, const float* inR, float* wetL, float* wetR, float* dryL, float* dryR, int nFrames)
  {
    float* wet[spatial::kNumOutputs] = { wetL, wetR };
    float* dry[spatial::kNumOutputs] = { dryL, dryR };
    Process(inL, inR, wet, dryL && dryR ? dry : nullptr, nFrames);
  }

  /**
   * Renders the wet signal and the direct sound into up to kNumOutputs channels
   * (spatial::EOutputChannel order). A null channel pointer is skipped; dry may be
   * null (the direct sound is then not rendered). Overwrites the outputs.
   */
  void Process(const float* inL, const float* inR, float* const* wet, float* const* dry, int nFrames);

  /** The current filter design and derived data (for tests and display). */
  const AttenuationDesign& GetDesign() const { return mDesign; }
  const Sdn& GetActiveSdn() const { return mSdn[mActive]; }
  /** Nodes, links and paths the network is heading for. */
  const SdnLayout& GetLayout() const { return mLayout; }
  const EarlyReflections& GetEarly() const { return mEarly; }
  const EarlyInfo& GetEarlyInfo() const { return mEarlyInfo; }
  /** Decay time per band that the late reverb is heading for. */
  const BandArray& GetTargetRt60() const { return mDerived.rt60; }
  double GetLateGain() const { return mDerived.lateGain; }
  double GetLateDelaySamples() const { return mDerived.lateDelay; }
  /** Late-field coherence target between two capsules, below and above the crossover. */
  double GetLateCoherence(int a, int b, bool high) const { return high ? mCohHigh[a][b] : mCohLow[a][b]; }
  double GetCrossoverHz() const { return mDerived.crossoverHz; }

  /** The early diffuse field, and its current envelope (for tests and display). */
  const EarlyDiffuse& GetDiffuse() const { return mDiffuse; }
  const DiffuseEnvelope& GetDiffuseEnvelope() const { return mDerived.diffuse; }

  /**
   * Renders only some parts (for the tests). The early diffuse field follows
   * both by default: on only when the early reflections and the late reverb are.
   */
  void SetPartsEnabled(bool early, bool late) { SetPartsEnabled(early, late, early && late); }
  void SetPartsEnabled(bool early, bool late, bool diffuse) { mEarlyOn = early; mLateOn = late; mDiffuseOn = diffuse; }

private:
  /** Values computed from the settings that the audio processing follows. */
  struct Derived
  {
    BandArray freqs {};      // sanitized band frequencies
    BandArray rt60 {};       // effective decay time per band
    double lateDelay = 0.;   // samples (0: the network's own paths set the timing)
    double lateGain = 0.;    // linear, the Late level (the network's level comes from the geometry)
    double earlyGain = 1.;
    double diffusion = 0.6, width = 1., modDepthMs = 0.25;
    double crossoverHz = 500.; // coherence crossover
    // Capsule mixes: late-field matrices (FDN output -> capsule, low and high band,
    // diffuse sensitivity included) and capsule -> output gains.
    double lateLow[kMaxCapsules][kMaxCapsules] {};
    double lateHigh[kMaxCapsules][kMaxCapsules] {};
    double mix[spatial::kNumOutputs][kMaxCapsules] {};
    double mixLp[spatial::kNumOutputs][kMaxCapsules] {};
    double shadowHz = 1248.;  // corner of the head-shadow low-pass (2c / a)
    double midRt = 1.;        // mid-band decay time (bands 5 to 9, geometric mean)
    DiffuseEnvelope diffuse;  // early diffuse field
    double diffuseCentroidS = 0.; // energy centroid of the early diffuse field (physical time)
  };

  void ProcessChunk(const float* inL, const float* inR, float* const* wet, float* const* dry, int pos, int n);
  void UpdateLateMatrices(const MicArray& array, double speedOfSound);
  void UpdateSdnMix(const MicArray& array);
  void UpdateDerived(bool snap);
  void UpdateSmoothed(int n, bool snap);
  void Redesign(Sdn& sdn);
  void ConfigureSdn(Sdn& sdn, bool snap);

  double mFs = 48000.;
  ReverbSettings mTarget;
  bool mTargetChanged = true;
  int mSamplesSinceDerived = 0;

  Derived mDerived;   // targets computed from mTarget
  Derived mSmoothed;  // smoothed values used by the processing
  Derived mDesigned;  // values of the last attenuation design
  SdnLayout mLayout; // nodes and paths computed from mTarget
  AttenuationDesign mDesign;
  bool mDesignedMaterial = false; // the active network's filters come from the materials
  int mSamplesSinceDesign = 0;

  // Early reflections
  EarlyReflections mEarly;
  EarlyInfo mEarlyInfo;
  float mEarlyGain = 1.f;

  // Two network instances for click-free topology changes.
  std::array<Sdn, 2> mSdn;
  int mActive = 0;
  int mFadeRemaining = 0;
  int mFadeLength = 1;

  DelayLine mPreDelayL, mPreDelayR;
  float mPreDelayCurrent = 0.f;  // samples, gliding
  DelayLine mLateDelayL, mLateDelayR;
  float mLateDelayCurrent = 0.f; // samples, gliding
  float mLateGain = 0.f;

  std::array<Allpass, 4> mDiffuseL, mDiffuseR;
  std::array<std::array<Allpass, 2>, kMaxCapsules> mOutAllpass;
  float mDiffusionGain = 0.f;
  float mWidth = 1.f;
  bool mEarlyOn = true, mLateOn = true, mDiffuseOn = true;
  int mLateChannels = 2; // late channels processed by the previous chunk

  // Early diffuse field: its taps read the network's input.
  EarlyDiffuse mDiffuse;
  bool mDiffuseSpectrumDirty = true;
  double mDiffuseSpectrumCentroid = 0.; // centroid of the current spectrum
  int mSamplesSinceDiffuseSpectrum = 0;
  void UpdateDiffuseSpectrum();

  // Late-field coherence and capsule mixes (current values, ramped per chunk).
  float mLateLow[kMaxCapsules][kMaxCapsules] {};
  float mLateHigh[kMaxCapsules][kMaxCapsules] {};
  float mMix[spatial::kNumOutputs][kMaxCapsules] {};
  float mMixLp[spatial::kNumOutputs][kMaxCapsules] {};
  float mShadowCoef = 0.f;
  float mShadowWet[spatial::kNumOutputs] {};  // head-shadow low-pass states
  float mShadowDry[spatial::kNumOutputs] {};
  float mCrossoverCoef = 0.f;
  std::array<float, kMaxCapsules> mCrossoverState {};
  double mCohLow[kMaxCapsules][kMaxCapsules] {};  // target coherences (for tests and display)
  double mCohHigh[kMaxCapsules][kMaxCapsules] {};

  // Scratch buffers (allocated in Prepare).
  std::vector<float> mPreL, mPreR, mBufL, mBufR, mDiffInL, mDiffInR;
  std::array<std::vector<float>, kMaxCapsules> mLate, mFade, mEarlyCap, mDirectCap, mDiffOut, mSdnCap;
};

} // namespace sdnr::dsp
