// Calculating with turns. In doubles, so that the wildest numbers of a file stay far from the largest there is.
#ifndef SEPTIM_ANIMATION_TURNS_H
#define SEPTIM_ANIMATION_TURNS_H

#include "septim/animation/AnimationData.h"

#include <cmath>

namespace septim::animation::detail
{
struct Quat
{
    double w = 1, x = 0, y = 0, z = 0;
};

// The way of a turn: its axis, as long as half its angle.
struct HalfAngle
{
    double x = 0, y = 0, z = 0;
};

inline Quat operator*(const Quat& a, const Quat& b)
{
    return {a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}
inline Quat operator-(const Quat& q) { return {-q.w, -q.x, -q.y, -q.z}; }
inline Quat Back(const Quat& q) { return {q.w, -q.x, -q.y, -q.z}; } // For a turn of length 1.
inline double Dot(const Quat& a, const Quat& b) { return a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z; }
inline Quat Mix(const Quat& a, double shareA, const Quat& b, double shareB)
{
    return {a.w * shareA + b.w * shareB, a.x * shareA + b.x * shareB, a.y * shareA + b.y * shareB,
            a.z * shareA + b.z * shareB};
}

// Four zeros have no direction: then `otherwise`.
inline Quat Normalized(const Quat& q, const Quat& otherwise = {})
{
    const double length = std::sqrt(Dot(q, q));
    if (!(length > 1e-30))
        return otherwise;
    return {q.w / length, q.x / length, q.y / length, q.z / length};
}

// Both for a turn of length 1.
inline HalfAngle Log(const Quat& q)
{
    const double sine = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z);
    const double scale = sine > 1e-12 ? std::atan2(sine, q.w) / sine : 1;
    return {q.x * scale, q.y * scale, q.z * scale};
}
inline Quat Exp(const HalfAngle& v)
{
    const double angle = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    const double scale = angle > 1e-12 ? std::sin(angle) / angle : 1;
    return {std::cos(angle), v.x * scale, v.y * scale, v.z * scale};
}

// The straight way from a to b, at nearly even speed: J. Blow, "Hacking Quaternions", Game Developer, March 2002.
// The present program goes the same way.
inline Quat Way(const Quat& a, const Quat& b, double u)
{
    const double flat = 1 - 0.82279687 * Dot(a, b);
    const double k = 0.58549219 * flat * flat;
    const auto bend = [k](double v) { return v * (k * v * (2 * v - 3) + 1 + k); };
    const double bent = u <= 0.5 ? bend(u) : 1 - bend(1 - u);
    return Normalized(Mix(a, 1 - bent, b, bent), a);
}

inline Turn ToTurn(const Quat& q)
{
    return {static_cast<float>(q.w), static_cast<float>(q.x), static_cast<float>(q.y), static_cast<float>(q.z)};
}
} // namespace septim::animation::detail

#endif
