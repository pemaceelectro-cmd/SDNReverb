// SDNReverb - Scattering Delay Network (see Sdn.h).
#include "dsp/Sdn.h"

#include "acoustics/AirAbsorption.h"
#include "spatial/HeadModel.h"

#include <algorithm>
#include <cmath>

namespace sdnr::dsp {

using acoustics::Plan;
using acoustics::RoomGeometry;
using acoustics::Vec2;
using acoustics::Vec3;

namespace {

/** Mean absorption of a surface class over the mid bands (500 Hz to 2 kHz of the default layout). */
double MidAbsorption(const acoustics::RoomSettings& room, int surface)
{
  double a = 0.;
  for (int k = 4; k <= 8; k++)
    a += std::clamp(room.absorption[static_cast<size_t>(surface)][static_cast<size_t>(k)], 0., 0.99);
  return a / 5.;
}

} // namespace

SdnLayout MakeSdnLayout(const acoustics::RoomSettings& room, bool stereoSource, const spatial::MicArray& array, int reach,
                        double commonDelayS, double commonGain, double fs, const spatial::ArraySettings* mics)
{
  SdnLayout L;
  const RoomGeometry g = acoustics::MakeGeometry(room);
  const double c = acoustics::SpeedOfSound(room.temperatureC);
  const Plan& plan = g.plan;
  const int W = std::clamp(plan.n, 3, acoustics::kMaxPolygonVertices);
  const int T = SdnTopNodes(g);
  L.walls = W;
  L.top = T;
  L.nodes = W + T + 1;
  L.reach = std::clamp(ResolveSdnReach(W, reach, T), 1, acoustics::kMaxPolygonVertices);
  L.sources = stereoSource ? 2 : 1;
  L.capsules = std::clamp(array.count, 1, spatial::kMaxCapsules);

  const Vec3 S = g.sourceCentre;
  const Vec3 R = g.listener;
  const double ceiling = std::max(0.5, g.h);
  const double wallTop = std::max(0.3, std::min(g.wallHeight, ceiling));

  // --- Nodes: first-order reflection points of the centre source towards the listener ---
  const Vec2 s2 { S.x, S.y }, r2 { R.x, R.y };
  for (int w = 0; w < W; w++)
  {
    const Vec2 a = plan.A(w), b = plan.B(w);
    const Vec2 image = acoustics::detail::Mirror(s2, a, b);
    double u = 0.5, v = 0.5;
    if (!acoustics::detail::Intersect(r2, image, a, b, u, v))
      u = v = 0.5;
    v = std::clamp(v, 0.05, 0.95);
    u = std::clamp(u, 0., 1.);
    const Vec2 q = a + (b - a) * v;
    const double z = R.z + (S.z - R.z) * u;
    L.position[static_cast<size_t>(w)] = { q.x, q.y, std::clamp(z, 0.1, wallTop - 0.1) };
    L.surface[static_cast<size_t>(w)] = 0;
  }
  auto horizontal = [&](double dl, double ds, double z, int index, int surface) {
    dl = std::max(0.01, dl);
    ds = std::max(0.01, ds);
    const double t = dl / (dl + ds);
    Vec2 q = r2 + (s2 - r2) * t;
    q = acoustics::NearestInside(plan, q, 0.1);
    L.position[static_cast<size_t>(index)] = { q.x, q.y, z };
    L.surface[static_cast<size_t>(index)] = surface;
  };
  if (T == 1)
    horizontal(ceiling - R.z, ceiling - S.z, ceiling, W, 1);
  else
  {
    // Under a vault: one node on each half of the arch (across x for a barrel over the
    // nave, centred in the width; the same split for a dome), 50 degrees from the crown,
    // along the plan where the ceiling's first-order reflection would be.
    const double crown = wallTop + g.vaultRise;
    horizontal(crown - R.z, crown - S.z, crown, W, 1);
    const Vec3 base = L.position[static_cast<size_t>(W)];
    const double a = 0.5 * g.vaultSpan, b = g.vaultRise;
    constexpr double kTheta = 50. * kPi / 180.;
    for (int half = 0; half < 2; half++)
    {
      const double x = 0.5 * g.w + (half == 0 ? -1. : 1.) * a * std::sin(kTheta);
      const Vec2 q = acoustics::NearestInside(plan, { x, base.y }, 0.1);
      L.position[static_cast<size_t>(W + half)] = { q.x, q.y, wallTop + b * std::cos(kTheta) };
      L.surface[static_cast<size_t>(W + half)] = 1;
    }
  }
  horizontal(R.z, S.z, 0., W + T, 2);

  // --- Links, grouped by destination node ---
  auto linked = [&](int i, int j) {
    if (i == j)
      return false;
    if (i >= W || j >= W)
      return true;
    const int d = std::abs(i - j);
    return std::min(d, W - d) <= L.reach;
  };
  int n = 0;
  for (int k = 0; k < L.nodes; k++)
  {
    L.inStart[static_cast<size_t>(k)] = n;
    for (int j = 0; j < L.nodes; j++)
      if (linked(j, k) && n < SdnLayout::kMaxLines)
      {
        L.from[static_cast<size_t>(n)] = j;
        L.to[static_cast<size_t>(n)] = k;
        n++;
      }
    L.inCount[static_cast<size_t>(k)] = n - L.inStart[static_cast<size_t>(k)];
  }
  L.lines = n;
  for (int l = 0; l < n; l++)
  {
    const int j = L.from[static_cast<size_t>(l)], k = L.to[static_cast<size_t>(l)];
    // The reverse line (k -> j) arrives at j.
    int rev = l;
    const int start = L.inStart[static_cast<size_t>(j)];
    for (int m = start; m < start + L.inCount[static_cast<size_t>(j)]; m++)
      if (L.from[static_cast<size_t>(m)] == k)
        rev = m;
    L.reverse[static_cast<size_t>(l)] = rev;
    const double dist = (L.position[static_cast<size_t>(j)] - L.position[static_cast<size_t>(k)]).Length();
    L.delay[static_cast<size_t>(l)] = std::max(4., dist / c * fs);
  }

  // --- Source to node and node to capsule paths ---
  const double maxPath = Sdn::kMaxPathS * fs - 8.;
  const double maxBus = Sdn::kMaxBusS * fs - 8.;
  double reflect[SdnLayout::kMaxNodes] {};
  for (int k = 0; k < L.nodes; k++)
    reflect[k] = std::sqrt(1. - MidAbsorption(room, L.surface[static_cast<size_t>(k)]));
  const Vec3 sources[SdnLayout::kSources] = { stereoSource ? g.sourceL : g.sourceCentre, g.sourceR };
  for (int s = 0; s < SdnLayout::kSources; s++)
    for (int k = 0; k < L.nodes; k++)
    {
      const bool used = s < L.sources;
      const Vec3 toNode = L.position[static_cast<size_t>(k)] - sources[s];
      const double d = std::max(0.1, toNode.Length());
      const double gain = acoustics::SourceGain(g.sourceFacing, g.sourcePattern, toNode * (1. / d));
      L.srcGain[s][k] = used ? gain * reflect[k] / d : 0.;
      L.srcDelay[s][k] = std::clamp((d / c - commonDelayS) * fs, 1., maxPath);
    }
  for (int cc = 0; cc < spatial::kMaxCapsules; cc++)
  {
    const bool live = cc < L.capsules;
    const spatial::Capsule& cap = array.caps[static_cast<size_t>(std::min(cc, spatial::kMaxCapsules - 1))];
    for (int k = 0; k < L.nodes; k++)
    {
      const Vec3 node = L.position[static_cast<size_t>(k)];
      const double dS = std::max(0.1, (node - S).Length());
      const Vec3 toNode = node - cap.position;
      const double d = std::max(0.05, toNode.Length());
      const Vec3 dir = toNode * (1. / d);
      L.micGain[cc][k] = live ? commonGain * cap.GainFor(dir) / (1. + d / dS) : 0.;
      L.micDelay[cc][k] = std::clamp(cap.PathFrom(d, dir) / c * fs, 1., maxBus);
    }
    L.mixLow[cc][0] = L.mixHigh[cc][0] = 1.;
  }
  L.variants = 1;

  // Binaural head echoes of each node: the torso echo in the low part of the ear,
  // the pinna echoes in both parts (as for the direct sound and first-order images).
  if (mics != nullptr && array.format == spatial::OutputFormat::Binaural)
  {
    L.headTaps = SdnLayout::kMaxHeadTaps;
    for (int k = 0; k < L.nodes; k++)
    {
      const Vec3 toNode = L.position[static_cast<size_t>(k)] - R;
      const double d = std::max(0.05, toNode.Length());
      const spatial::HeadEchoes e = spatial::ComputeHeadEchoes(toNode * (1. / d), g.yawDeg, *mics, c);
      for (int cc = 0; cc < std::min(L.capsules, spatial::kMaxCapsules); cc++)
      {
        const bool lowPart = array.caps[static_cast<size_t>(cc)].kind == spatial::Capsule::Kind::EarLow;
        const double headroom = maxBus - L.micDelay[cc][k];
        auto set = [&](int t, double path, double gain) {
          L.tapDelay[cc][k][t] = std::clamp(path / c * fs, 0., std::max(0., headroom));
          L.tapGain[cc][k][t] = gain;
        };
        set(0, e.torsoPath, lowPart ? e.torsoGain : 0.);
        for (int e2 = 0; e2 < spatial::kPinnaEchoes; e2++)
          set(1 + e2, e.pinnaPath[e2], e.pinnaGain[e2]);
      }
    }
  }

  // Energy bookkeeping (source 0) for the level calibration.
  double wSum = 0., tSum = 0.;
  for (int k = 0; k < L.nodes; k++)
  {
    const double dk = L.inCount[static_cast<size_t>(k)];
    const double gs = L.srcGain[0][k];
    const double e = dk * 0.25 * gs * gs;
    L.injectedEnergy += e;
    wSum += e;
    tSum += e * (L.position[static_cast<size_t>(k)] - sources[0]).Length() / c;
    const Vec3 node = L.position[static_cast<size_t>(k)];
    const double dS = std::max(0.1, (node - S).Length());
    const double dR = std::max(0.05, (node - R).Length());
    const double gOmni = commonGain / (1. + dR / dS);
    L.omniPickup += gOmni * gOmni * 4. / std::max(1., dk);
  }
  L.injectionTimeS = wSum > 0. ? tSum / wSum : 0.;
  return L;
}

double SdnGeometricCoherence(const SdnLayout& layout, int capA, int capB, double freqHz, double fs)
{
  double num = 0., ea = 0., eb = 0.;
  const double w = 2. * kPi * freqHz / fs;
  for (int k = 0; k < layout.nodes; k++)
  {
    const double ga = layout.micGain[capA][k], gb = layout.micGain[capB][k];
    num += ga * gb * std::cos(w * (layout.micDelay[capA][k] - layout.micDelay[capB][k]));
    ea += ga * ga;
    eb += gb * gb;
  }
  return (ea > 0. && eb > 0.) ? num / std::sqrt(ea * eb) : 0.;
}

void Sdn::Prepare(double sampleRate)
{
  mFs = sampleRate;
  mPool.assign(static_cast<size_t>(kPoolSeconds * mFs) + 64, 0.f);
  mEq.assign(static_cast<size_t>(kEqSections), SectionBank {});
  const int maxPath = static_cast<int>(kMaxPathS * mFs) + 16;
  for (auto& s : mSource)
    s.Prepare(maxPath);
  const int maxBus = static_cast<int>(kMaxBusS * mFs) + 16;
  for (auto& node : mBus)
    for (auto& b : node)
      b.Prepare(maxBus);
  // Variant weights: the pressure (all ones), then DCT-II rows of the same energy.
  for (int d = 1; d < kMaxNodes; d++)
    for (int m = 0; m < kMaxVariants; m++)
      for (int j = 0; j < kMaxNodes; j++)
        mWeight[d][m][j] = j >= d ? 0.f
                         : m == 0 ? 1.f
                         : m < d  ? static_cast<float>(std::sqrt(2.) * std::cos(kPi * m * (j + 0.5) / d))
                                  : 0.f;
  for (int i = 0; i < kMaxLines; i++)
  {
    const double phase = 2.39996 * i;
    mOscCos[static_cast<size_t>(i)] = static_cast<float>(std::cos(phase));
    mOscSin[static_cast<size_t>(i)] = static_cast<float>(std::sin(phase));
  }
  for (int p = 0; p < kMaxPairs; p++)
    mRotPhase[static_cast<size_t>(p)] = std::fmod(2.39996 * p, 2. * kPi);
  SetModulation(0.4, 0.);
  SetMatrixModulation(2., 0.);
  SnapControls();
  mLayout = SdnLayout {};
  Clear();
}

void Sdn::Clear()
{
  for (int l = 0; l < mLayout.lines; l++)
  {
    const Ring& a = mLine[static_cast<size_t>(l)];
    const Ring& b = mAp[static_cast<size_t>(l)];
    std::fill(mPool.begin() + a.offset, mPool.begin() + a.offset + a.size, 0.f);
    std::fill(mPool.begin() + b.offset, mPool.begin() + b.offset + b.size, 0.f);
  }
  mApState.fill(0.f);
  for (auto& sec : mEq)
  {
    std::fill(std::begin(sec.z1), std::end(sec.z1), 0.f);
    std::fill(std::begin(sec.z2), std::end(sec.z2), 0.f);
  }
  for (auto& s : mSource)
    s.Clear();
  for (auto& node : mBus)
    for (auto& b : node)
      b.Clear();
  mBusVariants = kMaxVariants;
  for (int c = 0; c < spatial::kMaxCapsules; c++)
    mLowState[c] = mHighState[c] = 0.f;
}

namespace {
int LineCapacity(double delay, double fs) { return static_cast<int>(std::ceil(delay * 1.25 + Sdn::kMaxModDepthMs * 0.001 * fs + 16.)); }
} // namespace

bool Sdn::NeedsRebuild(const SdnLayout& layout) const
{
  if (!layout.SameTopology(mLayout))
    return true;
  const double mod = kMaxModDepthMs * 0.001 * mFs;
  for (int l = 0; l < layout.lines; l++)
    if (layout.delay[static_cast<size_t>(l)] + mod + 8. > mLine[static_cast<size_t>(l)].size)
      return true;
  return false;
}

void Sdn::Rebuild(const SdnLayout& layout)
{
  mLayout = layout;
  // Carve the line memory: each line gets 25 % of headroom over its delay; when the
  // pool is too small for the room (very large polygons), every line gets less.
  const int nLines = mLayout.lines;
  double total = 0.;
  for (int l = 0; l < nLines; l++)
  {
    const int cap = LineCapacity(mLayout.delay[static_cast<size_t>(l)], mFs);
    total += cap + std::ceil(cap * kLineAllpassShare) + 8;
  }
  const double scale = std::min(1., (static_cast<double>(mPool.size()) - 64.) / std::max(1., total));
  int offset = 0;
  for (int l = 0; l < nLines; l++)
  {
    const int cap = std::max(32, static_cast<int>(LineCapacity(mLayout.delay[static_cast<size_t>(l)], mFs) * scale));
    const int apCap = static_cast<int>(std::ceil(cap * kLineAllpassShare)) + 8;
    mLine[static_cast<size_t>(l)] = { offset, cap, 0 };
    offset += cap;
    mAp[static_cast<size_t>(l)] = { offset, apCap, 0 };
    offset += apCap;
  }
  Clear();
  SetLayout(layout, true);
  mDesignStale = true;
}

void Sdn::SetLayout(const SdnLayout& layout, bool snap)
{
  if (!layout.SameTopology(mLayout))
  {
    Rebuild(layout);
    return;
  }
  mLayout = layout;
  const double mod = kMaxModDepthMs * 0.001 * mFs;
  for (int l = 0; l < mLayout.lines; l++)
  {
    // A line never reads past its buffer (the engine rebuilds when it would).
    double& d = mLayout.delay[static_cast<size_t>(l)];
    d = std::min(d, mLine[static_cast<size_t>(l)].size - mod - 8.);
    if (std::abs(d - mDesignedDelay[static_cast<size_t>(l)]) > 1e-3 * d)
      mDesignStale = true;
  }
  if (snap)
  {
    for (int l = 0; l < mLayout.lines; l++)
    {
      mCurrent[static_cast<size_t>(l)] = static_cast<float>(mLayout.delay[static_cast<size_t>(l)]);
      mApLength[static_cast<size_t>(l)] = LineAllpassLength(mCurrent[static_cast<size_t>(l)]);
    }
    for (int s = 0; s < SdnLayout::kSources; s++)
      for (int k = 0; k < kMaxNodes; k++)
      {
        mSrcDelay[s][k] = mLayout.srcDelay[s][k];
        mSrcGain[s][k] = mLayout.srcGain[s][k];
      }
    for (int cc = 0; cc < spatial::kMaxCapsules; cc++)
    {
      for (int k = 0; k < kMaxNodes; k++)
      {
        mMicDelay[cc][k] = mLayout.micDelay[cc][k];
        mMicGain[cc][k] = mLayout.micGain[cc][k];
        for (int t = 0; t < SdnLayout::kMaxHeadTaps; t++)
        {
          mTapDelay[cc][k][t] = mLayout.tapDelay[cc][k][t];
          mTapGain[cc][k][t] = mLayout.tapGain[cc][k][t];
        }
      }
      for (int m = 0; m < kMaxVariants; m++)
      {
        mMixLow[cc][m] = static_cast<float>(mLayout.mixLow[cc][m]);
        mMixHigh[cc][m] = static_cast<float>(mLayout.mixHigh[cc][m]);
      }
    }
  }
  if (snap)
  {
    mCrossHz = std::clamp(mLayout.crossoverHz, 20., 0.4 * mFs);
    mCrossCoef = static_cast<float>(1. - std::exp(-2. * kPi * mCrossHz / mFs));
  }
}

void Sdn::ApplyDesign(const AttenuationDesign& design)
{
  mLossless = false;
  for (int l = 0; l < mLayout.lines; l++)
  {
    BiquadCoeffs sections[kEqSections];
    double broadbandDb = 0.;
    AttenuationDesigner::SectionsForDelay(design, mLayout.delay[static_cast<size_t>(l)], sections, broadbandDb);
    for (int k = 0; k < kEqSections; k++)
    {
      SectionBank& b = mEq[static_cast<size_t>(k)];
      b.b0[l] = static_cast<float>(sections[k].b0);
      b.b1[l] = static_cast<float>(sections[k].b1);
      b.b2[l] = static_cast<float>(sections[k].b2);
      b.a1[l] = static_cast<float>(sections[k].a1);
      b.a2[l] = static_cast<float>(sections[k].a2);
    }
    mLineGain[static_cast<size_t>(l)] = static_cast<float>(std::pow(10., broadbandDb / 20.));
    mDesignedDelay[static_cast<size_t>(l)] = mLayout.delay[static_cast<size_t>(l)];
  }
  mDesignStale = false;
}

void Sdn::ApplyClassDesigns(const AttenuationDesign (&designs)[3], const double (&refDelay)[3])
{
  mLossless = false;
  BiquadCoeffs sections[3][kEqSections];
  double broadbandDb[3] {};
  for (int c = 0; c < 3; c++)
    AttenuationDesigner::SectionsForDelay(designs[c], refDelay[c], sections[c], broadbandDb[c]);
  for (int l = 0; l < mLayout.lines; l++)
  {
    const int c = std::clamp(mLayout.surface[static_cast<size_t>(mLayout.to[static_cast<size_t>(l)])], 0, 2);
    for (int k = 0; k < kEqSections; k++)
    {
      SectionBank& b = mEq[static_cast<size_t>(k)];
      b.b0[l] = static_cast<float>(sections[c][k].b0);
      b.b1[l] = static_cast<float>(sections[c][k].b1);
      b.b2[l] = static_cast<float>(sections[c][k].b2);
      b.a1[l] = static_cast<float>(sections[c][k].a1);
      b.a2[l] = static_cast<float>(sections[c][k].a2);
    }
    mLineGain[static_cast<size_t>(l)] = static_cast<float>(std::pow(10., broadbandDb[c] / 20.));
    mDesignedDelay[static_cast<size_t>(l)] = mLayout.delay[static_cast<size_t>(l)];
  }
  mDesignStale = false;
}

void Sdn::SetLossless()
{
  mLossless = true;
  mLineGain.fill(1.f);
}

void Sdn::SetModulation(double rateHz, double depthMs)
{
  for (int i = 0; i < kMaxLines; i++)
  {
    const double rate = rateHz * (1. + 0.37 * (i % 32) / 32.);
    const double w = 2. * kPi * rate / mFs;
    mOscRotC[static_cast<size_t>(i)] = static_cast<float>(std::cos(w));
    mOscRotS[static_cast<size_t>(i)] = static_cast<float>(std::sin(w));
  }
  mModDepth = static_cast<float>(std::clamp(depthMs, 0., kMaxModDepthMs) * 0.001 * mFs);
}

void Sdn::SetMatrixModulation(double rateHz, double depthRad)
{
  for (int p = 0; p < kMaxPairs; p++)
    mRotInc[static_cast<size_t>(p)] = 2. * kPi * std::max(0., rateHz) * (1. + 0.29 * (p % 16) / 16.) * kMatrixUpdate / mFs;
  mRotDepthTarget = std::clamp(depthRad, 0., kMaxMatrixModRad);
}

void Sdn::SnapControls()
{
  mRotDepth = mRotDepthTarget;
  UpdateRotations();
  mLineApGain = mLineApTarget;
  mFirst = mFirstTarget;
  mScat = mScatTarget;
}

void Sdn::UpdateRotations()
{
  const double k = 1. - std::exp(-kMatrixUpdate / (0.03 * mFs));
  mRotDepth += (mRotDepthTarget - mRotDepth) * k;
  if (mRotDepthTarget == 0. && mRotDepth < 1e-4)
    mRotDepth = 0.;
  mRotActive = mRotDepth > 0.;
  // Only the pairs of lines in use (a rotunda with every link has 153, a shoebox 15).
  const int pairs = std::clamp((mLayout.lines + 1) / 2, 0, kMaxPairs);
  for (int p = 0; p < pairs; p++)
  {
    const double angle = mRotDepth * std::sin(mRotPhase[static_cast<size_t>(p)]);
    mRotC[static_cast<size_t>(p)] = static_cast<float>(std::cos(angle));
    mRotS[static_cast<size_t>(p)] = static_cast<float>(std::sin(angle));
    double& ph = mRotPhase[static_cast<size_t>(p)];
    ph += mRotInc[static_cast<size_t>(p)];
    if (ph >= 2. * kPi)
      ph -= 2. * kPi;
  }
}

void Sdn::Process(const float* inL, const float* inR, float* const* out, int nCap, int n)
{
  const SdnLayout& L = mLayout;
  const int nLines = L.lines;
  const int nNodes = L.nodes;
  const int nSrc = L.sources;
  nCap = std::clamp(nCap, 0, spatial::kMaxCapsules);
  if (nNodes == 0)
    return;

  // --- Path ramps over the chunk: delays glide (at most 1/4 sample per sample), gains ramp ---
  const double maxStep = 0.25 * n;
  // Gains and mixes approach their targets with a 30 ms time constant (then ramp over the chunk).
  const double kSmooth = 1. - std::exp(-n / (0.03 * mFs));
  float srcD0[SdnLayout::kSources][kMaxNodes], srcDs[SdnLayout::kSources][kMaxNodes];
  float srcG0[SdnLayout::kSources][kMaxNodes], srcGs[SdnLayout::kSources][kMaxNodes];
  for (int s = 0; s < nSrc; s++)
    for (int k = 0; k < nNodes; k++)
    {
      const double d1 = mSrcDelay[s][k] + std::clamp(L.srcDelay[s][k] - mSrcDelay[s][k], -maxStep, maxStep);
      srcD0[s][k] = static_cast<float>(mSrcDelay[s][k]);
      srcDs[s][k] = static_cast<float>((d1 - mSrcDelay[s][k]) / n);
      srcG0[s][k] = static_cast<float>(mSrcGain[s][k]);
      const double g1 = mSrcGain[s][k] + (L.srcGain[s][k] - mSrcGain[s][k]) * kSmooth;
      srcGs[s][k] = static_cast<float>((g1 - mSrcGain[s][k]) / n);
      mSrcDelay[s][k] = d1;
      mSrcGain[s][k] = g1;
    }
  float micD0[spatial::kMaxCapsules][kMaxNodes], micDs[spatial::kMaxCapsules][kMaxNodes];
  float micG0[spatial::kMaxCapsules][kMaxNodes], micGs[spatial::kMaxCapsules][kMaxNodes];
  for (int cc = 0; cc < nCap; cc++)
    for (int k = 0; k < nNodes; k++)
    {
      const double d1 = mMicDelay[cc][k] + std::clamp(L.micDelay[cc][k] - mMicDelay[cc][k], -maxStep, maxStep);
      micD0[cc][k] = static_cast<float>(mMicDelay[cc][k]);
      micDs[cc][k] = static_cast<float>((d1 - mMicDelay[cc][k]) / n);
      micG0[cc][k] = static_cast<float>(mMicGain[cc][k]);
      const double g1 = mMicGain[cc][k] + (L.micGain[cc][k] - mMicGain[cc][k]) * kSmooth;
      micGs[cc][k] = static_cast<float>((g1 - mMicGain[cc][k]) / n);
      mMicDelay[cc][k] = d1;
      mMicGain[cc][k] = g1;
    }
  // Head echoes (binaural): delays glide and gains ramp as the paths do.
  const int nTaps = std::max(L.headTaps, mHeadTaps);
  float tapD0[spatial::kMaxCapsules][kMaxNodes][SdnLayout::kMaxHeadTaps], tapDs[spatial::kMaxCapsules][kMaxNodes][SdnLayout::kMaxHeadTaps];
  float tapG0[spatial::kMaxCapsules][kMaxNodes][SdnLayout::kMaxHeadTaps], tapGs[spatial::kMaxCapsules][kMaxNodes][SdnLayout::kMaxHeadTaps];
  bool tapsLive = false;
  for (int cc = 0; cc < (nTaps > 0 ? nCap : 0); cc++)
    for (int k = 0; k < nNodes; k++)
      for (int t = 0; t < nTaps; t++)
      {
        double& dCur = mTapDelay[cc][k][t];
        double& gCur = mTapGain[cc][k][t];
        const double gTarget = t < L.headTaps ? L.tapGain[cc][k][t] : 0.;
        const double d1 = dCur + std::clamp(L.tapDelay[cc][k][t] - dCur, -maxStep, maxStep);
        double g1 = gCur + (gTarget - gCur) * kSmooth;
        if (gTarget == 0. && std::abs(g1) < 1e-5)
          g1 = 0.;
        tapD0[cc][k][t] = static_cast<float>(dCur);
        tapDs[cc][k][t] = static_cast<float>((d1 - dCur) / n);
        tapG0[cc][k][t] = static_cast<float>(gCur);
        tapGs[cc][k][t] = static_cast<float>((g1 - gCur) / n);
        tapsLive = tapsLive || gCur != 0. || g1 != 0.;
        dCur = d1;
        gCur = g1;
      }
  mHeadTaps = tapsLive ? std::max(L.headTaps, mHeadTaps) : L.headTaps;
  const int nTapRead = tapsLive ? nTaps : 0;
  const int nVar = std::clamp(L.variants, 1, kMaxVariants);
  float lowStep[spatial::kMaxCapsules][kMaxVariants], highStep[spatial::kMaxCapsules][kMaxVariants];
  float lowEnd[spatial::kMaxCapsules][kMaxVariants], highEnd[spatial::kMaxCapsules][kMaxVariants];
  const float kf = static_cast<float>(kSmooth);
  for (int cc = 0; cc < nCap; cc++)
    for (int m = 0; m < kMaxVariants; m++)
    {
      lowEnd[cc][m] = mMixLow[cc][m] + (static_cast<float>(L.mixLow[cc][m]) - mMixLow[cc][m]) * kf;
      highEnd[cc][m] = mMixHigh[cc][m] + (static_cast<float>(L.mixHigh[cc][m]) - mMixHigh[cc][m]) * kf;
      lowStep[cc][m] = (lowEnd[cc][m] - mMixLow[cc][m]) / n;
      highStep[cc][m] = (highEnd[cc][m] - mMixHigh[cc][m]) / n;
    }
  // Variants still sounding: the current mix, or one fading out.
  int nRead = nVar;
  for (int cc = 0; cc < nCap; cc++)
    for (int m = nRead; m < kMaxVariants; m++)
      if (std::abs(mMixLow[cc][m]) > 1e-6f || std::abs(mMixHigh[cc][m]) > 1e-6f)
        nRead = m + 1;
  // The crossover glides too (a jump of its coefficient would kink the output).
  mCrossHz = std::exp(std::log(mCrossHz) + (std::log(std::clamp(L.crossoverHz, 20., 0.4 * mFs)) - std::log(mCrossHz)) * kSmooth);
  const float crossEnd = static_cast<float>(1. - std::exp(-2. * kPi * mCrossHz / mFs));
  const float crossStep = (crossEnd - mCrossCoef) / n;
  const bool withFirst = mFirst != 0.f || mFirstTarget != 0.f;
  // Variant buses are written only while a capsule reads them; one that starts being
  // read again is cleared first, so that it never plays stale samples, and its
  // signal fades in (the capsules then read silence, then a smooth start).
  for (int m = mBusVariants; m < nRead; m++)
  {
    for (int k = 0; k < kMaxNodes; k++)
      mBus[static_cast<size_t>(k)][static_cast<size_t>(m + 1)].Clear();
    mBusFade[static_cast<size_t>(m)] = 0.f;
  }
  mBusVariants = nRead;
  const float busFadeStep = static_cast<float>(1. / (0.03 * mFs));
  // The line all-passes keep their length while a line glides (checked once per chunk).
  for (int l = 0; l < nLines; l++)
  {
    const size_t li = static_cast<size_t>(l);
    const int apTarget = LineAllpassLength(mCurrent[li]);
    if (2 * apTarget < mApLength[li] || apTarget > 2 * mApLength[li])
      mApLength[li] = std::min(apTarget, mAp[li].size - 2);
    mApLengthF[li] = static_cast<float>(mApLength[li]);
    mTarget[li] = static_cast<float>(L.delay[li]);
  }
  // Capsules not processed in this chunk: silent, ready to fade in from their targets.
  for (int cc = nCap; cc < spatial::kMaxCapsules; cc++)
  {
    for (int k = 0; k < kMaxNodes; k++)
    {
      mMicGain[cc][k] = 0.;
      mMicDelay[cc][k] = L.micDelay[cc][k];
      for (int t = 0; t < SdnLayout::kMaxHeadTaps; t++)
      {
        mTapGain[cc][k][t] = 0.;
        mTapDelay[cc][k][t] = L.tapDelay[cc][k][t];
      }
    }
    for (int m = 0; m < kMaxVariants; m++)
    {
      mMixLow[cc][m] = static_cast<float>(L.mixLow[cc][m]);
      mMixHigh[cc][m] = static_cast<float>(L.mixHigh[cc][m]);
    }
    mLowState[cc] = mHighState[cc] = 0.f;
  }
  const float firstStep = (mFirstTarget - mFirst) / n;
  const float scatStep = (mScatTarget - mScat) / n;

  constexpr float kMaxGlide = 1.f / 16.f;
  const float apStep = static_cast<float>(kMaxLineAllpassGain / (0.001 * kLineApGlideMs * mFs));
  alignas(32) float y[kMaxLines];
  alignas(32) float readPos[kMaxLines];
  alignas(32) float eta[kMaxLines];
  float pressure[kMaxNodes], injHalf[kMaxNodes];

  for (int i = 0; i < n; i++)
  {
    const float t = static_cast<float>(i + 1);
    mFirst += firstStep;
    mScat += scatStep;
    mLineApGain += std::clamp(mLineApTarget - mLineApGain, -apStep, apStep);
    const float g = mLineApGain;

    // Sources.
    if (nSrc == 2)
    {
      mSource[0].Write(inL[i]);
      mSource[1].Write(inR[i]);
    }
    else
    {
      // The engine feeds a mono source to both inputs at -3 dB: (L + R) / 2 again.
      mSource[0].Write(0.70710678f * (inL[i] + inR[i]));
    }

    // 1. Read every line (modulated, gliding delay, all-pass interpolation), then its all-pass.
    // 1a. Glide, modulation and interpolation coefficient of every line (no memory
    //     access but the arrays of this object: the compiler vectorizes it).
    for (int l = 0; l < nLines; l++)
    {
      mCurrent[l] += std::clamp(mTarget[l] - mCurrent[l], -kMaxGlide, kMaxGlide);
      const float c = mOscCos[l] * mOscRotC[l] - mOscSin[l] * mOscRotS[l];
      const float sn = mOscSin[l] * mOscRotC[l] + mOscCos[l] * mOscRotS[l];
      mOscCos[l] = c;
      mOscSin[l] = sn;
      const float d = std::max(2.f, mCurrent[l] - mApLengthF[l] + mModDepth * sn);
      const float fl = static_cast<float>(static_cast<int>(d - 0.5f));
      const float frac = d - fl;
      readPos[l] = fl;
      eta[l] = (1.f - frac) / (1.f + frac);
    }
    // 1b. Reads: all-pass interpolation, then the line all-pass.
    for (int l = 0; l < nLines; l++)
    {
      const size_t li = static_cast<size_t>(l);
      const int di = static_cast<int>(readPos[l]);
      const float x0 = RingRead(mLine[li], di);
      const float x1 = RingRead(mLine[li], di + 1);
      const float v = eta[l] * (x0 - mApState[li]) + x1;
      mApState[li] = v;
      const float delayed = RingRead(mAp[li], mApLength[li]);
      const float w = v + g * delayed;
      RingWrite(mAp[li], w);
      y[l] = delayed - g * w;
    }

    // 2. Attenuation filters, one section at a time across all lines.
    if (!mLossless)
    {
      for (auto& sec : mEq)
        for (int l = 0; l < nLines; l++)
        {
          const float x = y[l];
          const float yo = sec.b0[l] * x + sec.z1[l];
          sec.z1[l] = sec.b1[l] * x - sec.a1[l] * yo + sec.z2[l];
          sec.z2[l] = sec.b2[l] * x - sec.a2[l] * yo;
          y[l] = yo;
        }
      for (int l = 0; l < nLines; l++)
        y[l] *= mLineGain[static_cast<size_t>(l)];
    }

    // 3. Time-varying scattering: rotate pairs of incoming waves of each node.
    if (mRotActive)
      for (int k = 0; k < nNodes; k++)
      {
        const int start = L.inStart[static_cast<size_t>(k)], count = L.inCount[static_cast<size_t>(k)];
        for (int m = 0; m + 1 < count; m += 2)
        {
          const int a = start + m;
          const size_t p = static_cast<size_t>(a >> 1);
          const float u = y[a], v = y[a + 1];
          y[a] = mRotC[p] * u - mRotS[p] * v;
          y[a + 1] = mRotS[p] * u + mRotC[p] * v;
        }
      }
    if (++mRotCounter >= kMatrixUpdate)
    {
      mRotCounter = 0;
      UpdateRotations();
    }

    // 4. Nodes: pressure of the scattered waves, injection of the sources, output bus.
    for (int m = 0; m < nRead; m++)
      mBusFade[static_cast<size_t>(m)] = std::min(1.f, mBusFade[static_cast<size_t>(m)] + busFadeStep);
    for (int k = 0; k < nNodes; k++)
    {
      const int start = L.inStart[static_cast<size_t>(k)], count = L.inCount[static_cast<size_t>(k)];
      const float norm = count > 0 ? 2.f / static_cast<float>(count) : 0.f;
      const int dk = std::clamp(count, 1, kMaxNodes - 1);
      float p = 0.f;
      for (int m = 0; m < nRead; m++)
      {
        const float* wgt = mWeight[dk][m];
        float sum = 0.f;
        for (int j = 0; j < count; j++)
          sum += wgt[j] * y[start + j];
        sum *= norm;
        if (m == 0)
          p = sum;
        mBus[static_cast<size_t>(k)][static_cast<size_t>(m + 1)].Write(mScat * mBusFade[static_cast<size_t>(m)] * sum);
      }
      float inj = 0.f;
      for (int s = 0; s < nSrc; s++)
      {
        const float gs = srcG0[s][k] + srcGs[s][k] * t;
        if (gs != 0.f)
          inj += gs * mSource[static_cast<size_t>(s)].ReadCubic(srcD0[s][k] + srcDs[s][k] * t + 1.f);
      }
      pressure[k] = p;
      injHalf[k] = 0.5f * inj;
      mBus[static_cast<size_t>(k)][0].Write(mFirst * inj);
    }

    // 5. Outgoing waves: S p_in plus the injected source, into each line.
    for (int l = 0; l < nLines; l++)
    {
      const int j = L.from[static_cast<size_t>(l)];
      const float o = pressure[j] - y[L.reverse[static_cast<size_t>(l)]] + injHalf[j];
      RingWrite(mLine[static_cast<size_t>(l)], o);
    }

    // 6. Capsules: every variant of every node, mixed in two bands, plus the first order.
    mCrossCoef += crossStep;
    for (int cc = 0; cc < nCap; cc++)
    {
      float r[kMaxVariants] = {};
      float first = 0.f;
      for (int k = 0; k < nNodes; k++)
      {
        const float gm = micG0[cc][k] + micGs[cc][k] * t;
        if (gm == 0.f)
          continue;
        const float delay = micD0[cc][k] + micDs[cc][k] * t + 1.f;
        const auto& bus = mBus[static_cast<size_t>(k)];
        for (int m = 0; m < nRead; m++)
          r[m] += gm * bus[static_cast<size_t>(m + 1)].ReadCubic(delay);
        if (withFirst)
          first += gm * bus[0].ReadCubic(delay);
        for (int h = 0; h < nTapRead; h++)
        {
          const float gt = gm * (tapG0[cc][k][h] + tapGs[cc][k][h] * t);
          if (gt == 0.f)
            continue;
          const float dt = delay + tapD0[cc][k][h] + tapDs[cc][k][h] * t;
          for (int m = 0; m < nRead; m++)
            r[m] += gt * bus[static_cast<size_t>(m + 1)].ReadCubic(dt);
          if (withFirst)
            first += gt * bus[0].ReadCubic(dt);
        }
      }
      float xLow = 0.f, xHigh = 0.f;
      for (int m = 0; m < nRead; m++)
      {
        mMixLow[cc][m] += lowStep[cc][m];
        mMixHigh[cc][m] += highStep[cc][m];
        xLow += mMixLow[cc][m] * r[m];
        xHigh += mMixHigh[cc][m] * r[m];
      }
      mLowState[cc] += mCrossCoef * (xLow - mLowState[cc]);
      mHighState[cc] += mCrossCoef * (xHigh - mHighState[cc]);
      out[cc][i] += mLowState[cc] + (xHigh - mHighState[cc]) + first;
    }
  }

  // Keep the oscillators on the unit circle despite rounding.
  mRenormCounter += n;
  if (mRenormCounter > 4096)
  {
    mRenormCounter = 0;
    for (int l = 0; l < kMaxLines; l++)
    {
      const float mag = std::sqrt(mOscCos[static_cast<size_t>(l)] * mOscCos[static_cast<size_t>(l)]
                                  + mOscSin[static_cast<size_t>(l)] * mOscSin[static_cast<size_t>(l)]);
      if (mag > 0.f)
      {
        mOscCos[static_cast<size_t>(l)] /= mag;
        mOscSin[static_cast<size_t>(l)] /= mag;
      }
    }
  }
  mFirst = mFirstTarget;
  mScat = mScatTarget;
  mCrossCoef = crossEnd;
  for (int cc = 0; cc < nCap; cc++)
    for (int m = 0; m < kMaxVariants; m++)
    {
      mMixLow[cc][m] = lowEnd[cc][m];
      mMixHigh[cc][m] = highEnd[cc][m];
    }
}

double Sdn::StoredEnergy() const
{
  double e = 0.;
  for (int l = 0; l < mLayout.lines; l++)
  {
    const size_t li = static_cast<size_t>(l);
    const int ap = mApLength[li];
    const int d = static_cast<int>(std::lround(mCurrent[li])) - ap;
    for (int k = 1; k <= d; k++)
    {
      const double v = RingRead(mLine[li], k);
      e += v * v;
    }
    const double w = 1. - static_cast<double>(mLineApGain) * mLineApGain;
    for (int k = 1; k <= ap; k++)
    {
      const double v = RingRead(mAp[li], k);
      e += w * v * v;
    }
  }
  return e;
}

} // namespace sdnr::dsp
