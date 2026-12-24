// Points and directions of two and three numbers. A new one holds anything: they are made in very large arrays.
#ifndef SEPTIM_CORE_POINTS_H
#define SEPTIM_CORE_POINTS_H

#include "septim/core/Numbers.h"

namespace septim
{
namespace core
{
// What is this short has no direction.
constexpr float SHORTEST = 1e-6f;

struct Point2
{
    float x, y;
};

inline Point2 operator+(const Point2& a, const Point2& b) { return {a.x + b.x, a.y + b.y}; }
inline Point2 operator-(const Point2& a, const Point2& b) { return {a.x - b.x, a.y - b.y}; }
inline Point2 operator-(const Point2& p) { return {-p.x, -p.y}; }
inline Point2 operator*(const Point2& p, float s) { return {p.x * s, p.y * s}; }
inline Point2 operator*(float s, const Point2& p) { return p * s; }
inline Point2 operator/(const Point2& p, float s) { return {p.x / s, p.y / s}; }
inline bool operator==(const Point2& a, const Point2& b) { return a.x == b.x && a.y == b.y; }
inline bool operator!=(const Point2& a, const Point2& b) { return !(a == b); }

inline float Dot(const Point2& a, const Point2& b) { return a.x * b.x + a.y * b.y; }
inline float LengthSquared(const Point2& p) { return Dot(p, p); }
inline float Length(const Point2& p) { return std::sqrt(LengthSquared(p)); }

// Makes the length 1 and gives the old one. What is too short, or is no number, becomes zeros and gives 0.
inline float Normalize(Point2& p)
{
    const float length = Length(p);
    if (!(length > SHORTEST))
    {
        p = {0, 0};
        return 0;
    }
    p = p * (1 / length);
    return length;
}

struct Point3
{
    float x, y, z;
};

inline Point3 operator+(const Point3& a, const Point3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Point3 operator-(const Point3& a, const Point3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Point3 operator-(const Point3& p) { return {-p.x, -p.y, -p.z}; }
inline Point3 operator*(const Point3& p, float s) { return {p.x * s, p.y * s, p.z * s}; }
inline Point3 operator*(float s, const Point3& p) { return p * s; }
inline Point3 operator/(const Point3& p, float s)
{
    const float part = 1 / s;
    return {p.x * part, p.y * part, p.z * part};
}
inline Point3& operator+=(Point3& a, const Point3& b) { return a = a + b; }
inline Point3& operator-=(Point3& a, const Point3& b) { return a = a - b; }
inline Point3& operator*=(Point3& p, float s) { return p = p * s; }
inline Point3& operator/=(Point3& p, float s) { return p = p / s; }
inline bool operator==(const Point3& a, const Point3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
inline bool operator!=(const Point3& a, const Point3& b) { return !(a == b); }

inline float Dot(const Point3& a, const Point3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Point3 Cross(const Point3& a, const Point3& b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float LengthSquared(const Point3& p) { return Dot(p, p); }
inline float Length(const Point3& p) { return std::sqrt(LengthSquared(p)); }
inline float LengthXY(const Point3& p) { return std::sqrt(p.x * p.x + p.y * p.y); }

// As for two numbers.
inline float Normalize(Point3& p)
{
    const float length = Length(p);
    if (!(length > SHORTEST))
    {
        p = {0, 0, 0};
        return 0;
    }
    p = p / length;
    return length;
}

// Length 1 however short it is; only zeros stay zeros.
Point3 DirectionOfAny(const Point3& p) noexcept;
inline Point3 Direction(const Point3& p)
{
    // Between these the square of a float is as exact as any other.
    const float squared = LengthSquared(p);
    return squared > 1e-30f && squared < 1e30f ? p * (1 / std::sqrt(squared)) : DirectionOfAny(p);
}

// A direction of length 1 that is square to both, or zeros when they are parallel or have no length.
Point3 CrossDirection(const Point3& a, const Point3& b) noexcept;

// Some direction of length 1 that is square to this one. Zeros for zeros.
Point3 Perpendicular(const Point3& p) noexcept;
} // namespace core
} // namespace septim

#endif
