#pragma once
#include <array>
namespace sdn {
using Point = std::array<double,3>;
struct Spec {
    const char* name;
    int count, quality, stages, cardioid;
    double spin, wander, diffusion, wet, output, early, late, direct;
    double rt, angle, width;
    Point size, position[3]; // Relative L, R and listener coordinates
    double ms[4], absorption[6][8], scale[8], ratios[8];
};
inline constexpr int roomCount=24;
extern const Spec presets[roomCount];
struct Path { double delay, gain; };
struct Edge {
    int from, to, reverse;
    double delay, modulation, b[8][3];
};
struct Room {
    int count, degree, stages, period, inputs, outputs;
    double spin, wander, diffusion, wet, output, early, late, direct;
    int lengths[8][4];
    Path send[2][12], receive[8][12], dry[8][2];
    double poles[7][2];
    Edge edges[132];
};
Room design(const Spec& p, double fs, int inputs=2, int outputs=2);
void geometry(Room& r, const Spec& p, double fs);
Point junction(Point size,int i);
}
