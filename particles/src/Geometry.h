// Nodes and directions, for inside the library.
#ifndef SEPTIM_PARTICLES_GEOMETRY_H
#define SEPTIM_PARTICLES_GEOMETRY_H

#include "septim/particles/Description.h"

#include <cmath>

namespace septim::particles::detail
{
inline Vec3 operator+(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(const Vec3& a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
// 1 long, or 0 when it has no length to begin with.
inline Vec3 Unit(const Vec3& v)
{
    const float length = std::sqrt(Dot(v, v));
    return length > 0 ? v * (1 / length) : Vec3();
}

inline Vec3 Turned(const Place& p, const Vec3& v)
{
    const float* m = p.turned;
    return {m[0] * v.x + m[1] * v.y + m[2] * v.z, m[3] * v.x + m[4] * v.y + m[5] * v.z,
            m[6] * v.x + m[7] * v.y + m[8] * v.z};
}

// The other way, of a direction.
inline Vec3 TurnedBack(const Place& p, const Vec3& v)
{
    const float* m = p.turned;
    return {m[0] * v.x + m[3] * v.y + m[6] * v.z, m[1] * v.x + m[4] * v.y + m[7] * v.z,
            m[2] * v.x + m[5] * v.y + m[8] * v.z};
}

inline void PutAt(const Place& p, const double (&from)[3], double (&to)[3])
{
    for (int i = 0; i < 3; ++i)
        to[i] = p.at[i] +
                p.scale * (p.turned[3 * i] * from[0] + p.turned[3 * i + 1] * from[1] + p.turned[3 * i + 2] * from[2]);
}

// A place inside another one.
inline Place Within(const Place& outer, const Place& inner)
{
    Place r;
    PutAt(outer, inner.at, r.at);
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 3; ++k)
            r.turned[3 * i + k] = outer.turned[3 * i] * inner.turned[k] +
                                  outer.turned[3 * i + 1] * inner.turned[3 + k] +
                                  outer.turned[3 * i + 2] * inner.turned[6 + k];
    r.scale = outer.scale * inner.scale;
    return r;
}

// `place` as it is seen from `from`: Within(from, result) is `place` again. A node of no size counts as very small.
inline Place SeenFrom(const Place& from, const Place& place)
{
    const float scale = std::fabs(from.scale) > 1e-6f ? from.scale : 1e-6f;
    Place back;
    for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 3; ++k)
            back.turned[3 * i + k] = from.turned[3 * k + i];
    back.scale = 1 / scale;
    Place moved = place;
    for (int i = 0; i < 3; ++i)
        moved.at[i] -= from.at[i];
    return Within(back, moved);
}
} // namespace septim::particles::detail

#endif
