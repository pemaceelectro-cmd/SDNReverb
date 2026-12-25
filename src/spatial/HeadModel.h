// SDNReverb - Head extras of the binaural model: shoulder/torso echo and pinna echoes.
//
// Shared by the early reflections (direct sound and first-order images) and the
// scattering delay network (one set of echoes per node and per ear).
//
// Pinna: the multi-echo model of Batteau (1967) as parametrized by Brown and Duda
// (1998), table I, events 2 to 6 (event 1 is the direct sound). Delay of event n,
// in samples at 44.1 kHz:
//     tau_n = A_n cos(theta / 2) sin(D_n (90 - phi)) + B_n
// theta: azimuth folded to [-90, 90] degrees (front and back alike), phi: elevation.
//
// Torso: a reflection from a horizontal shoulder plane below the ears, heard for
// sources above the horizon. Path difference 2 h sin(phi); h scales with the head
// (0.17 m for the default 8.75 cm radius). It feeds the low-passed part of the ear.
#pragma once

#include "acoustics/Vec3.h"
#include "spatial/MicArray.h"

#include <algorithm>
#include <cmath>

namespace sdnr::spatial {

struct PinnaEvent { double rho, A, B, D; };
constexpr int kPinnaEchoes = 5;
constexpr PinnaEvent kPinna[kPinnaEchoes] = {
  { 0.5, 1., 2., 1. }, { -1., 5., 4., 0.5 }, { 0.5, 5., 7., 0.5 }, { -0.25, 5., 11., 0.5 }, { 0.25, 5., 13., 0.5 },
};
constexpr double kPinnaRate = 44100.;
constexpr double kShoulderDropPerRadius = 0.17 / 0.0875;
constexpr double kShoulderReflection = 0.35;

/** Extra path (m) and relative gain of the torso echo and of each pinna echo, for one arrival direction. */
struct HeadEchoes
{
  double torsoPath = 0., torsoGain = 0.;
  double pinnaPath[kPinnaEchoes] {};
  double pinnaGain[kPinnaEchoes] {};
};

/**
 * Echoes for a sound arriving from unit direction `dir` at a head facing yawDeg.
 * c: speed of sound. Gains are relative to the ear's direct pickup; the torso
 * gain is for the low part of the ear only.
 */
inline HeadEchoes ComputeHeadEchoes(const acoustics::Vec3& dir, double yawDeg, const ArraySettings& mics, double c)
{
  constexpr double kDeg = 180. / 3.14159265358979323846;
  HeadEchoes e;
  const acoustics::Vec3 front = acoustics::HeadingVector(yawDeg);
  const acoustics::Vec3 right = acoustics::HeadingVector(yawDeg + 90.);
  const double radius = std::clamp(mics.headRadiusM, 0.05, 0.15);
  const double shoulder = kShoulderDropPerRadius * radius;
  const double pinnaScale = std::clamp(mics.pinnaSize, 0.5, 2.) * c / kPinnaRate; // samples at 44.1 kHz -> metres
  const double pinnaAmount = mics.pinna ? std::clamp(mics.pinnaAmount, 0., 1.) : 0.;
  const double phi = std::asin(std::clamp(dir.z, -1., 1.)) * kDeg;
  double theta = std::atan2(dir.Dot(right), dir.Dot(front)) * kDeg;
  if (theta > 90.) theta = 180. - theta;
  if (theta < -90.) theta = -180. - theta;
  const double up = std::max(0., std::sin(phi / kDeg));
  e.torsoPath = 2. * shoulder * up;
  e.torsoGain = (mics.torsoEcho ? kShoulderReflection : 0.) * up;
  for (int n = 0; n < kPinnaEchoes; n++)
  {
    const PinnaEvent& p = kPinna[n];
    const double tau = p.A * std::cos(0.5 * theta / kDeg) * std::sin(p.D * (90. - phi) / kDeg) + p.B;
    e.pinnaPath[n] = std::max(0., tau) * pinnaScale;
    e.pinnaGain[n] = p.rho * pinnaAmount;
  }
  return e;
}

} // namespace sdnr::spatial
