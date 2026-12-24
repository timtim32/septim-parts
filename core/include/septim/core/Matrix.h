// Matrices of three by three, row after row. A matrix turns a point as a column, and A * B does first B and then A.
//
// Mind the direction: a positive angle turns the other way than in most books, as everywhere in the game. About z it
// takes x to -y.
#ifndef SEPTIM_CORE_MATRIX_H
#define SEPTIM_CORE_MATRIX_H

#include "septim/core/Points.h"

#include <cstddef>

namespace septim
{
namespace core
{
struct Matrix
{
    float m[3][3];

    Point3 Row(int r) const { return {m[r][0], m[r][1], m[r][2]}; }
    Point3 Column(int c) const { return {m[0][c], m[1][c], m[2][c]}; }
    void SetRow(int r, const Point3& p)
    {
        m[r][0] = p.x;
        m[r][1] = p.y;
        m[r][2] = p.z;
    }
    void SetColumn(int c, const Point3& p)
    {
        m[0][c] = p.x;
        m[1][c] = p.y;
        m[2][c] = p.z;
    }
};

inline Matrix FromColumns(const Point3& a, const Point3& b, const Point3& c)
{
    return {{{a.x, b.x, c.x}, {a.y, b.y, c.y}, {a.z, b.z, c.z}}};
}
inline Matrix Identity() { return {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}; }

inline bool operator==(const Matrix& a, const Matrix& b)
{
    return a.Row(0) == b.Row(0) && a.Row(1) == b.Row(1) && a.Row(2) == b.Row(2);
}
inline bool operator!=(const Matrix& a, const Matrix& b) { return !(a == b); }

inline Matrix operator+(const Matrix& a, const Matrix& b)
{
    Matrix r;
    for (int i = 0; i < 3; ++i)
        r.SetRow(i, a.Row(i) + b.Row(i));
    return r;
}
inline Matrix operator-(const Matrix& a, const Matrix& b)
{
    Matrix r;
    for (int i = 0; i < 3; ++i)
        r.SetRow(i, a.Row(i) - b.Row(i));
    return r;
}
inline Matrix operator*(const Matrix& a, float s)
{
    Matrix r;
    for (int i = 0; i < 3; ++i)
        r.SetRow(i, a.Row(i) * s);
    return r;
}

inline Point3 operator*(const Matrix& a, const Point3& p)
{
    return {a.m[0][0] * p.x + a.m[0][1] * p.y + a.m[0][2] * p.z, a.m[1][0] * p.x + a.m[1][1] * p.y + a.m[1][2] * p.z,
            a.m[2][0] * p.x + a.m[2][1] * p.y + a.m[2][2] * p.z};
}
inline Matrix operator*(const Matrix& a, const Matrix& b)
{
    Matrix r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
    return r;
}

inline Matrix Transpose(const Matrix& a) { return FromColumns(a.Row(0), a.Row(1), a.Row(2)); }

// The transpose of a, times b.
inline Matrix TurnedBack(const Matrix& a, const Matrix& b)
{
    Matrix r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            r.m[i][j] = a.m[0][i] * b.m[0][j] + a.m[1][i] * b.m[1][j] + a.m[2][i] * b.m[2][j];
    return r;
}
// The transpose of a, times p: p as a row before the matrix.
inline Point3 TurnedBack(const Matrix& a, const Point3& p)
{
    return {p.x * a.m[0][0] + p.y * a.m[1][0] + p.z * a.m[2][0], p.x * a.m[0][1] + p.y * a.m[1][1] + p.z * a.m[2][1],
            p.x * a.m[0][2] + p.y * a.m[1][2] + p.z * a.m[2][2]};
}

inline Matrix AboutX(float angle)
{
    const SineCosine a = SinCos(angle);
    return {{{1, 0, 0}, {0, a.cosine, a.sine}, {0, -a.sine, a.cosine}}};
}
inline Matrix AboutY(float angle)
{
    const SineCosine a = SinCos(angle);
    return {{{a.cosine, 0, -a.sine}, {0, 1, 0}, {a.sine, 0, a.cosine}}};
}
inline Matrix AboutZ(float angle)
{
    const SineCosine a = SinCos(angle);
    return {{{a.cosine, a.sine, 0}, {-a.sine, a.cosine, 0}, {0, 0, 1}}};
}

// The product in the order of the name: FromAnglesZXY is about z, times about x, times about y. The angles are always
// given as x, y, z.
Matrix FromAnglesXYZ(float x, float y, float z) noexcept;
Matrix FromAnglesXZY(float x, float y, float z) noexcept;
Matrix FromAnglesZXY(float x, float y, float z) noexcept;
Matrix FromAnglesZYX(float x, float y, float z) noexcept;

// The way back, for a matrix that only turns. The middle angle of the name lies from -pi/2 to pi/2 and the others from
// -pi to pi. When the middle one is at its end there are many answers: then `isOnlyOne` is false and the last angle of
// the name is 0.
struct Angles
{
    float x, y, z;
    bool isOnlyOne;
};
Angles ToAnglesXYZ(const Matrix& a) noexcept;
Angles ToAnglesZXY(const Matrix& a) noexcept;

// False, and nine zeros, when the determinant is within 0.000001 of zero. `to` may be `a` itself.
bool Invert(const Matrix& a, Matrix& to) noexcept;

// Number by number.
Matrix SmallToZero(const Matrix& a) noexcept;

// a * p + move for each, and the transpose of a times p for each. `to` may be `from` itself.
void PlacePoints(const Matrix& a, const Point3& move, const Point3* from, Point3* to, std::size_t count) noexcept;
void TurnBackDirections(const Matrix& a, const Point3* from, Point3* to, std::size_t count) noexcept;

// A turn by an angle about an axis of length 1, in the direction of the other matrices here. ToMatrix of a Turn goes
// the other way.
inline Matrix FromAngleAxis(float angle, const Point3& axis)
{
    const SineCosine a = SinCos(angle);
    const float rest = 1 - a.cosine;
    const float x = axis.x * rest, y = axis.y * rest, z = axis.z * rest;
    const float sx = axis.x * a.sine, sy = axis.y * a.sine, sz = axis.z * a.sine;
    const float xy = x * axis.y, xz = x * axis.z, yz = y * axis.z;
    return {{{x * axis.x + a.cosine, xy + sz, xz - sy},
             {xy - sz, y * axis.y + a.cosine, yz + sx},
             {xz + sy, yz - sx, z * axis.z + a.cosine}}};
}

// The axes of a symmetric matrix, of length 1 and right-handed, and how large the matrix is along each. In no order.
struct Axes
{
    float sizes[3];
    Point3 axes[3];
};
Axes PrincipalAxes(const Matrix& a) noexcept;
} // namespace core
} // namespace septim

#endif
