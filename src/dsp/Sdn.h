// SDNReverb - Scattering Delay Network (De Sena, Hacihabiboglu, Cvetkovic and
// Smith, "Efficient synthesis of room acoustics via scattering delay networks",
// IEEE/ACM TASLP 23(9), 2015).
//
// One scattering node sits on each surface of the room (each wall of the plan,
// the ceiling and the floor), at the point where the first-order reflection from
// the source to the listener hits it. The nodes are joined by bidirectional
// delay lines whose lengths are the distances between them:
//
//   source --(D_Sk, g_Sk)--> node k <==(D_kj)==> node j ...
//                              |
//                              +--(D_kc, g_kc)--> capsule c of the array
//
// * Source to node: delay d_Sk / c, gain 1 / d_Sk times the source's directivity
//   towards the node and the broadband reflectance of the surface (first bounce).
//   The pressure is shared equally (x 1/2) between the node's incoming waves.
// * Scattering: at node k with d_k links, outgoing = S p_in with the isotropic
//   matrix S = (2 / d_k) 1 1^T - I, which is orthogonal (lossless). An optional
//   slow rotation of pairs of incoming waves before S keeps the network lossless
//   and moves its resonances (as the time-varying matrix of an FDN).
// * Losses: each line carries a 12-band attenuation cascade (AttenuationEq.h)
//   designed so that every path loses 60 dB in T60(f) seconds (Jot and Chaigne
//   1991). The T60 comes from the room (Eyring or Sabine with the materials and
//   the air), from the drawn curve or from both (decay modes). A lossless network
//   with losses proportional to the delay decays exactly at T60 whatever its
//   topology, so the SDN keeps the calibrated decay of the room while its
//   echo pattern, its density and its spatial image come from the geometry.
// * Node to capsule: the node pressure (2 / d_k) sum(outgoing), delayed by the
//   node-to-capsule path and weighted by g_kc = 1 / (1 + d_kc / d_Sk) and the
//   capsule's pattern towards the node. A first-order reflection therefore comes
//   out with the exact image-source delay and level 1 / (d_Sk + d_kc). The output
//   is split in two: the first-order part (the injected source) and the scattered
//   part (order 2 and above), with separate gains, so that the first order can
//   come from the image sources (exact material filters) or from the nodes.
// * Line diffusion: optionally, the last quarter of each line is a Schroeder
//   all-pass (as in Fdn.h): denser echoes, same mean loop delay.
//
// Every capsule sees the network from its own position: the late field reaches
// each capsule from the directions of the surfaces, with the real inter-capsule
// delays and pattern gains. With one node per surface, the nodes of the front
// and back walls, the floor and the ceiling sit in the median plane of a
// centred listener, so the scattered field alone would reach a stereo pair
// nearly in phase. Each node therefore also sends decorrelated "variants" of its
// scattered pressure: v_m = (2 / d) sum_j c_m(j) p_j with orthogonal cosine
// weights c_m (DCT-II rows, m >= 1, orthogonal to the pressure's all-ones
// row and of the same energy). Each capsule reads every variant of every node
// with its own delay and gain, and mixes them, in two bands, so that the
// coherence between capsules reaches that of a diffuse field for the array
// (spatial::DiffuseCoherence): the mix only adds what the geometry does not
// already decorrelate.
//
// Level: the scattered part is scaled so that its energy matches the diffuse
// field of the room, 4 pi c / V per second for a source of unit power at 1 m
// (the same calibration as the late reverb of a feedback delay network).
//
// Real-time safe after Prepare(): the line buffers are carved from a pool
// allocated once. Rebuild() changes the topology (and clears the network); the
// engine crossfades between two instances when it has to.
#pragma once

#include "acoustics/Room.h"
#include "dsp/AttenuationEq.h"
#include "dsp/Biquad.h"
#include "dsp/DelayLine.h"
#include "spatial/MicArray.h"

#include <array>
#include <vector>

namespace sdnr::dsp {

/** Wall links offered by the "Wall links" menu: walls joined up to this distance along the plan. */
/// The last entry, 0, is "Auto": the most links that keep the network within kSdnAutoMaxLines.
inline constexpr int kSdnReachValues[] = { 1, 2, 3, 4, 6, acoustics::kMaxPolygonVertices, 0 };
constexpr int kNumSdnReach = 7;
constexpr int kDefaultSdnReach = 6; // menu index: Auto
constexpr int kSdnAutoMaxLines = 100;

/** Nodes above the walls: one flat ceiling, or the two halves of a vault. */
inline int SdnTopNodes(const acoustics::RoomGeometry& g) { return g.vaultRise > 0.05 ? 2 : 1; }

/**
 * Number of delay lines for a plan of `walls` walls, a wall reach (both directions
 * counted) and `top` ceiling or vault nodes. The ceiling, vault and floor nodes are
 * linked to every node.
 */
inline int SdnLineCount(int walls, int reach, int top = 1)
{
  const int wallLinks = std::min(walls - 1, 2 * std::max(1, reach));
  const int others = top + 1;
  return walls * (wallLinks + others) + others * (walls + others - 1);
}

/** The wall reach actually used: `reach`, or for Auto (0) the largest that keeps at most kSdnAutoMaxLines lines. */
inline int ResolveSdnReach(int walls, int reach, int top = 1)
{
  if (reach > 0)
    return reach;
  for (int r : { acoustics::kMaxPolygonVertices, 6, 4, 3, 2 })
    if (SdnLineCount(walls, r, top) <= kSdnAutoMaxLines)
      return r;
  return 1;
}

/** Everything the network needs: nodes, links, paths. Computed off the audio data path. */
struct SdnLayout
{
  static constexpr int kMaxNodes = acoustics::kMaxPolygonVertices + 3; // walls, ceiling (or two vault halves), floor
  static constexpr int kMaxLines = kMaxNodes * (kMaxNodes - 1);
  static constexpr int kSources = 2;
  static constexpr int kMaxVariants = 4; // decorrelated node outputs (variant 0 is the node pressure)
  static constexpr int kMaxHeadTaps = 6;  // binaural: torso echo and 5 pinna echoes per node and ear part

  int nodes = 0;
  int lines = 0;
  int walls = 0;
  int reach = 3;
  int sources = 2;   // 1: one centre source fed by (L + R) / 2
  int capsules = 2;

  std::array<acoustics::Vec3, kMaxNodes> position {};
  std::array<int, kMaxNodes> surface {};          // 0 walls, 1 ceiling or vault, 2 floor
  int top = 1;                                    // ceiling nodes: 1, or 2 under a vault (nodes walls .. walls + top - 1)
  std::array<int, kMaxNodes> inStart {}, inCount {}; // incoming lines of each node (grouped by destination)
  std::array<int, kMaxLines> from {}, to {}, reverse {};
  std::array<double, kMaxLines> delay {};         // samples, node to node

  // Paths (samples, linear gains). Source gains: 1 / d_Sk, the source's directivity
  // and the surface's reflectance; the network shares them between the incoming waves.
  // Capsule gains: g_kc, the capsule's pattern and the normalization gain.
  double srcDelay[kSources][kMaxNodes] {};
  double srcGain[kSources][kMaxNodes] {};
  double micDelay[spatial::kMaxCapsules][kMaxNodes] {};
  double micGain[spatial::kMaxCapsules][kMaxNodes] {};

  // Binaural: the head echoes (torso, pinna) of each node at each ear part, as extra
  // reads of the node's output, later by tapDelay samples and scaled by tapGain
  // relative to micGain. headTaps = 0 outside binaural.
  int headTaps = 0;
  double tapDelay[spatial::kMaxCapsules][kMaxNodes][kMaxHeadTaps] {};
  double tapGain[spatial::kMaxCapsules][kMaxNodes][kMaxHeadTaps] {};

  // Mix of the node variants at each capsule, below and above the crossover
  // (rows of unit norm). Filled by the engine (coherence); default: pressure only.
  int variants = 1;
  double mixLow[spatial::kMaxCapsules][kMaxVariants] {};
  double mixHigh[spatial::kMaxCapsules][kMaxVariants] {};
  double crossoverHz = 500.;

  // Energy bookkeeping for the level calibration (unit impulse in source 0).
  double injectedEnergy = 0.;  // energy entering the lines: sum_k d_k (g_Sk / 2)^2
  double omniPickup = 0.;      // sum_k g_k^2 (4 / d_k) for an omni at the listening point
  double injectionTimeS = 0.;  // energy-weighted source-to-node time (physical)

  /** Same nodes and links (the buffers and the filter layout can be kept). */
  bool SameTopology(const SdnLayout& o) const
  {
    if (nodes != o.nodes || lines != o.lines)
      return false;
    for (int i = 0; i < lines; i++)
      if (from[i] != o.from[i] || to[i] != o.to[i])
        return false;
    return true;
  }
  double MeanDelay() const
  {
    double s = 0.;
    for (int i = 0; i < lines; i++)
      s += delay[i];
    return lines > 0 ? s / lines : 1.;
  }
  double ShortestDelay() const
  {
    double m = 1e30;
    for (int i = 0; i < lines; i++)
      m = std::min(m, delay[i]);
    return lines > 0 ? m : 1.;
  }
  double SumDelay() const
  {
    double s = 0.;
    for (int i = 0; i < lines; i++)
      s += delay[i];
    return s;
  }
  double LongestDelay() const
  {
    double m = 0.;
    for (int i = 0; i < lines; i++)
      m = std::max(m, delay[i]);
    return m;
  }
};

/**
 * Places the nodes and computes every path for a room and an array.
 * reach: walls linked within this distance along the plan (the ceiling and the
 * floor are linked to every node). commonDelayS / commonGain: the propagation
 * removed in normalized mode (see EarlyInfo).
 */
SdnLayout MakeSdnLayout(const acoustics::RoomSettings& room, bool stereoSource, const spatial::MicArray& array, int reach,
                        double commonDelayS, double commonGain, double fs, const spatial::ArraySettings* mics = nullptr);

/**
 * Coherence that the node pressures alone give between two capsules at frequency f
 * (their gains and delays towards each node): sum_k ga gb cos(w dt) / sqrt(sum ga^2 sum gb^2).
 */
double SdnGeometricCoherence(const SdnLayout& layout, int capA, int capB, double freqHz, double fs);

class Sdn
{
public:
  static constexpr int kMaxNodes = SdnLayout::kMaxNodes;
  static constexpr int kMaxLines = SdnLayout::kMaxLines;
  static constexpr double kPoolSeconds = 48.;   // total line memory (all lines together)
  static constexpr double kMaxPathS = 1.25;     // longest source-to-node path
  static constexpr double kMaxBusS = 0.6;       // longest node-to-capsule path
  static constexpr int kMaxVariants = SdnLayout::kMaxVariants;
  static constexpr double kMaxModDepthMs = 2.;
  static constexpr double kMaxMatrixModRad = 1.5;
  static constexpr double kLineAllpassShare = 0.25;
  static constexpr double kMaxLineAllpassGain = 0.6;
  static constexpr double kLineApGlideMs = 50.;
  static constexpr int kMaxChunk = 64;

  /** Allocates everything for this sample rate. Not real-time safe. */
  void Prepare(double sampleRate);

  /** Silences the network (keeps the layout). */
  void Clear();

  /** True when this layout needs other nodes, links or more line memory than the current buffers. */
  bool NeedsRebuild(const SdnLayout& layout) const;

  /** New topology: carves the line buffers, clears the network and jumps to the layout. */
  void Rebuild(const SdnLayout& layout);

  /** New paths for the same topology: delays glide and gains ramp towards them. */
  void SetLayout(const SdnLayout& layout, bool snap);

  const SdnLayout& GetLayout() const { return mLayout; }
  /** Mean target line delay (samples), for the attenuation design. */
  double MeanDelay() const { return mLayout.MeanDelay(); }

  /** Computes the attenuation filters of every line for its target delay. */
  void ApplyDesign(const AttenuationDesign& design);
  /**
   * Material filters (the SDN of the paper): every line arriving at a node of
   * surface class s (0 walls, 1 ceiling, 2 floor) gets the same filter, the
   * sections of designs[s] for a line of refDelay[s] samples.
   */
  void ApplyClassDesigns(const AttenuationDesign (&designs)[3], const double (&refDelay)[3]);
  /** True when the line delays moved since the last ApplyDesign(). */
  bool DesignStale() const { return mDesignStale; }
  /** Removes all attenuation (tests). */
  void SetLossless();

  void SetModulation(double rateHz, double depthMs);
  void SetMatrixModulation(double rateHz, double depthRad);
  void SetLineAllpass(double gain) { mLineApTarget = static_cast<float>(std::clamp(gain, 0., kMaxLineAllpassGain)); }
  void SnapControls();

  /** Gains of the first-order part and of the scattered part at the capsules (ramped per chunk). */
  void SetGains(double firstOrder, double scattered) { mFirstTarget = static_cast<float>(firstOrder); mScatTarget = static_cast<float>(scattered); }

  /**
   * Renders the network fed by the left and right sources and ADDS each capsule's
   * output to out[c], c < nCap. n <= kMaxChunk.
   */
  void Process(const float* inL, const float* inR, float* const* out, int nCap, int n);

  /** Energy stored in the node-to-node lines (tests). */
  double StoredEnergy() const;

private:
  struct Ring
  {
    int offset = 0, size = 1, write = 0;
  };
  inline float RingRead(const Ring& r, int delay) const
  {
    int i = r.write - delay; // delay < size: one wrap at most
    i += (i >> 31) & r.size;
    return mPool[static_cast<size_t>(r.offset + i)];
  }
  inline void RingWrite(Ring& r, float x)
  {
    mPool[static_cast<size_t>(r.offset + r.write)] = x;
    if (++r.write >= r.size)
      r.write = 0;
  }
  static int LineAllpassLength(float loopDelay) { return std::max(1, static_cast<int>(loopDelay * static_cast<float>(kLineAllpassShare) + 0.5f)); }
  void UpdateRotations();

  double mFs = 48000.;
  SdnLayout mLayout;   // target
  bool mDesignStale = true;
  std::array<double, kMaxLines> mDesignedDelay {};

  // Line memory.
  std::vector<float> mPool;
  std::array<Ring, kMaxLines> mLine {}, mAp {};
  std::array<float, kMaxLines> mCurrent {};   // gliding line delay (samples)
  std::array<int, kMaxLines> mApLength {};
  std::array<float, kMaxLines> mApLengthF {};
  std::array<float, kMaxLines> mTarget {};
  std::array<float, kMaxLines> mApState {};   // all-pass interpolator memory

  // Attenuation filters, section by section across the lines (vectorizable).
  static constexpr int kBankSize = (kMaxLines + 7) / 8 * 8; // whole 32-byte rows
  struct SectionBank
  {
    alignas(32) float b0[kBankSize], b1[kBankSize], b2[kBankSize], a1[kBankSize], a2[kBankSize];
    alignas(32) float z1[kBankSize], z2[kBankSize];
  };
  std::vector<SectionBank> mEq;                // kEqSections banks (heap: large)
  std::array<float, kMaxLines> mLineGain {};
  bool mLossless = false;

  // Delay modulation: one quadrature oscillator per line.
  std::array<float, kMaxLines> mOscCos {}, mOscSin {}, mOscRotC {}, mOscRotS {};
  float mModDepth = 0.f;
  int mRenormCounter = 0;
  int mBusVariants = kMaxVariants;
  std::array<float, SdnLayout::kMaxVariants> mBusFade { 1.f, 1.f, 1.f, 1.f };
  double mTapDelay[spatial::kMaxCapsules][kMaxNodes][SdnLayout::kMaxHeadTaps] {};
  double mTapGain[spatial::kMaxCapsules][kMaxNodes][SdnLayout::kMaxHeadTaps] {};
  int mHeadTaps = 0; // taps read (the layout's, or more while some fade out) // variant buses written in the last chunk

  // Time-varying scattering: a rotation per pair of incoming waves of each node.
  static constexpr int kMatrixUpdate = 16;
  static constexpr int kMaxPairs = kMaxLines / 2 + 1;
  std::array<double, kMaxPairs> mRotPhase {}, mRotInc {};
  std::array<float, kMaxPairs> mRotC {}, mRotS {};
  double mRotDepth = 0., mRotDepthTarget = 0.;
  int mRotCounter = 0;
  bool mRotActive = false;

  float mLineApGain = 0.f, mLineApTarget = 0.f;

  // Sources (after the pre-delay) and node outputs read by the capsules: bus 0 is
  // the first-order part, buses 1.. the variants of the scattered pressure.
  std::array<DelayLine, SdnLayout::kSources> mSource;
  std::array<std::array<DelayLine, kMaxVariants + 1>, kMaxNodes> mBus;
  // Variant weights for a node of d links: mWeight[d][m][j].
  float mWeight[kMaxNodes][kMaxVariants][kMaxNodes] {};
  // Two-band mix per capsule (ramped per chunk) and the crossover states.
  float mMixLow[spatial::kMaxCapsules][kMaxVariants] {};
  float mMixHigh[spatial::kMaxCapsules][kMaxVariants] {};
  float mLowState[spatial::kMaxCapsules] {}, mHighState[spatial::kMaxCapsules] {};
  float mCrossCoef = 0.f;
  double mCrossHz = 500.;
  // Current path values (ramped per chunk towards mLayout).
  double mSrcDelay[SdnLayout::kSources][kMaxNodes] {};
  double mSrcGain[SdnLayout::kSources][kMaxNodes] {};
  double mMicDelay[spatial::kMaxCapsules][kMaxNodes] {};
  double mMicGain[spatial::kMaxCapsules][kMaxNodes] {};
  float mFirst = 0.f, mFirstTarget = 0.f, mScat = 1.f, mScatTarget = 1.f;
};

} // namespace sdnr::dsp
