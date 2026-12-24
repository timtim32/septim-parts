// Turns as four numbers: w is the cosine of half the angle. q and -q are the same turn, but not equal. a * b does first
// b and then a. A positive angle turns as in the books, so the other way than AboutX and the like of Matrix.h.
#ifndef SEPTIM_CORE_TURN_H
#define SEPTIM_CORE_TURN_H

#include "septim/core/Matrix.h"

namespace septim
{
namespace core
{
struct Turn
{
    float w, x, y, z;
};

inline Turn operator+(const Turn& a, const Turn& b) { return {a.w + b.w, a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Turn operator-(const Turn& a, const Turn& b) { return {a.w - b.w, a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Turn operator-(const Turn& q) { return {-q.w, -q.x, -q.y, -q.z}; }
inline Turn operator*(const Turn& q, float s) { return {q.w * s, q.x * s, q.y * s, q.z * s}; }
inline Turn operator*(float s, const Turn& q) { return q * s; }
inline Turn operator*(const Turn& a, const Turn& b)
{
    return {a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}
inline bool operator==(const Turn& a, const Turn& b) { return a.w == b.w && a.x == b.x && a.y == b.y && a.z == b.z; }
inline bool operator!=(const Turn& a, const Turn& b) { return !(a == b); }

inline float Dot(const Turn& a, const Turn& b) { return a.w * b.w + a.x * b.x + a.y * b.y + a.z * b.z; }

// The turn back, of a turn of length 1.
inline Turn Inverse(const Turn& q) { return {q.w, -q.x, -q.y, -q.z}; }

// Length 1. Four zeros stay zeros.
inline Turn Normalized(const Turn& q)
{
    const float squared = Dot(q, q);
    return q * (squared == 0 ? 0.0f : 1 / std::sqrt(squared));
}

// About x, as in the books.
Turn TurnAboutX(float angle) noexcept;

// For a turn of length 1; another length is not repaired.
inline Matrix ToMatrix(const Turn& q)
{
    const float x2 = 2 * q.x, y2 = 2 * q.y, z2 = 2 * q.z;
    const float wx = x2 * q.w, wy = y2 * q.w, wz = z2 * q.w;
    const float xx = x2 * q.x, xy = y2 * q.x, xz = z2 * q.x;
    const float yy = y2 * q.y, yz = z2 * q.y, zz = z2 * q.z;
    return {{{1 - (yy + zz), xy - wz, xz + wy}, {xy + wz, 1 - (xx + zz), yz - wx}, {xz - wy, yz + wx, 1 - (xx + yy)}}};
}

// Of a matrix that only turns. w is positive when it is over one half in size; otherwise the largest of the others is.
Turn FromMatrix(const Matrix& a) noexcept;

// The angle goes from 0 to 2 pi, about an axis of length 1. All zeros when there is hardly any turn.
struct AngleAxis
{
    float angle;
    Point3 axis;
};
AngleAxis ToAngleAxis(const Turn& q) noexcept;

// The axis times half the angle, with 0 for w, and the way back.
Turn Log(const Turn& q) noexcept;
Turn Exp(const Turn& q) noexcept;

// From p at 0 to q at 1 at even speed. It does not choose the short way: first change the sign of one when Dot is
// negative. Two that are exactly opposite are the same turn: then it is p up to the middle and q after it.
Turn Between(float t, const Turn& p, const Turn& q) noexcept;

// The bent way of Shoemake from p to q, with a and b as helpers, and the helper that belongs to a key. [doc] K.
// Shoemake, "Quaternion Calculus and Fast Animation", 1987.
Turn BetweenBent(float t, const Turn& p, const Turn& a, const Turn& b, const Turn& q) noexcept;
Turn Helper(const Turn& before, const Turn& here, const Turn& after) noexcept;

Turn SmallToZero(const Turn& q) noexcept;
} // namespace core
} // namespace septim

#endif
