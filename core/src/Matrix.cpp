#include "septim/core/Matrix.h"

#include <utility>

namespace septim
{
namespace core
{
namespace
{
constexpr float SMALLEST_DETERMINANT = 1e-6f;
} // namespace

Matrix FromAnglesXYZ(float x, float y, float z) noexcept { return AboutX(x) * (AboutY(y) * AboutZ(z)); }
Matrix FromAnglesXZY(float x, float y, float z) noexcept { return AboutX(x) * (AboutZ(z) * AboutY(y)); }
Matrix FromAnglesZXY(float x, float y, float z) noexcept { return AboutZ(z) * (AboutX(x) * AboutY(y)); }
Matrix FromAnglesZYX(float x, float y, float z) noexcept { return AboutZ(z) * (AboutY(y) * AboutX(x)); }

// Multiplied out, about x times about y times about z is
//     cy cz              cy sz              -sy
//     sx sy cz - cx sz   sx sy sz + cx cz   sx cy
//     cx sy cz + sx sz   cx sy sz - sx cz   cx cy
Angles ToAnglesXYZ(const Matrix& a) noexcept
{
    const auto& m = a.m;
    const float sine = -m[0][2];
    if (!(std::fabs(sine) < 1))
        return {std::atan2(-m[2][1], m[1][1]), sine > 0 ? HALF_PI : -HALF_PI, 0, false};
    // Near the end of its way the sine hardly changes, and the cosine does.
    const float cosine = std::hypot(m[0][0], m[0][1]);
    return {std::atan2(m[1][2], m[2][2]), std::atan2(sine, cosine), std::atan2(m[0][1], m[0][0]), true};
}

// Multiplied out, about z times about x times about y is
//     cz cy + sz sx sy    sz cx   -cz sy + sz sx cy
//     -sz cy + cz sx sy   cz cx   sz sy + cz sx cy
//     cx sy               -sx     cx cy
Angles ToAnglesZXY(const Matrix& a) noexcept
{
    const auto& m = a.m;
    const float sine = -m[2][1];
    if (!(std::fabs(sine) < 1))
        return {sine > 0 ? HALF_PI : -HALF_PI, 0, std::atan2(-m[1][0], m[0][0]), false};
    const float cosine = std::hypot(m[2][0], m[2][2]);
    return {std::atan2(sine, cosine), std::atan2(m[2][0], m[2][2]), std::atan2(m[0][1], m[1][1]), true};
}

bool Invert(const Matrix& a, Matrix& to) noexcept
{
    const auto& m = a.m;
    // The rows of the matrix of cofactors, turned over.
    const Matrix c = {{{m[1][1] * m[2][2] - m[1][2] * m[2][1], m[0][2] * m[2][1] - m[0][1] * m[2][2],
                        m[0][1] * m[1][2] - m[0][2] * m[1][1]},
                       {m[1][2] * m[2][0] - m[1][0] * m[2][2], m[0][0] * m[2][2] - m[0][2] * m[2][0],
                        m[0][2] * m[1][0] - m[0][0] * m[1][2]},
                       {m[1][0] * m[2][1] - m[1][1] * m[2][0], m[0][1] * m[2][0] - m[0][0] * m[2][1],
                        m[0][0] * m[1][1] - m[0][1] * m[1][0]}}};
    const float determinant = m[0][0] * c.m[0][0] + m[0][1] * c.m[1][0] + m[0][2] * c.m[2][0];
    if (std::fabs(determinant) <= SMALLEST_DETERMINANT)
    {
        to = {{{0, 0, 0}, {0, 0, 0}, {0, 0, 0}}};
        return false;
    }
    to = c * (1 / determinant);
    return true;
}

Matrix SmallToZero(const Matrix& a) noexcept
{
    Matrix r = a;
    for (auto& row : r.m)
        for (float& v : row)
            v = SmallToZero(v);
    return r;
}

void PlacePoints(const Matrix& a, const Point3& move, const Point3* from, Point3* to, std::size_t count) noexcept
{
    const auto& m = a.m;
    for (std::size_t i = 0; i < count; ++i)
    {
        const Point3 p = from[i];
        to[i] = {move.x + m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z,
                 move.y + m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z,
                 move.z + m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z};
    }
}

void TurnBackDirections(const Matrix& a, const Point3* from, Point3* to, std::size_t count) noexcept
{
    for (std::size_t i = 0; i < count; ++i)
        to[i] = TurnedBack(a, from[i]);
}

Matrix FromAngleAxis(float angle, const Point3& axis) noexcept
{
    const double s = std::sin(double{angle}), c = std::cos(double{angle}), rest = 1 - c;
    const double x = axis.x, y = axis.y, z = axis.z;
    const auto f = [](double v) { return static_cast<float>(v); };
    return {{{f(x * x * rest + c), f(x * y * rest + z * s), f(x * z * rest - y * s)},
             {f(x * y * rest - z * s), f(y * y * rest + c), f(y * z * rest + x * s)},
             {f(x * z * rest + y * s), f(y * z * rest - x * s), f(z * z * rest + c)}}};
}

// The method of Jacobi: turn the largest number beside the diagonal away, again and again.
Axes PrincipalAxes(const Matrix& a) noexcept
{
    double m[3][3], v[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            m[i][j] = a.m[i < j ? i : j][i < j ? j : i];
    for (int step = 0; step < 60; ++step)
    {
        int p = 0, q = 1;
        if (std::fabs(m[0][2]) > std::fabs(m[p][q]))
            q = 2;
        if (std::fabs(m[1][2]) > std::fabs(m[p][q]))
        {
            p = 1;
            q = 2;
        }
        const double off = m[p][q], diagonal = std::fabs(m[0][0]) + std::fabs(m[1][1]) + std::fabs(m[2][2]);
        if (!(std::fabs(off) > 1e-16 * diagonal))
            break;
        const double half = (m[q][q] - m[p][p]) / (2 * off);
        const double t = (half < 0 ? -1 : 1) / (std::fabs(half) + std::sqrt(half * half + 1));
        const double c = 1 / std::sqrt(t * t + 1), s = t * c;
        for (int k = 0; k < 3; ++k)
        {
            const double kp = m[k][p], kq = m[k][q];
            m[k][p] = c * kp - s * kq;
            m[k][q] = s * kp + c * kq;
        }
        for (int k = 0; k < 3; ++k)
        {
            const double pk = m[p][k], qk = m[q][k];
            m[p][k] = c * pk - s * qk;
            m[q][k] = s * pk + c * qk;
            const double vp = v[k][p], vq = v[k][q];
            v[k][p] = c * vp - s * vq;
            v[k][q] = s * vp + c * vq;
        }
        m[p][q] = m[q][p] = 0;
    }
    // Every step is a turn, so the axes stay right-handed.
    Axes r;
    for (int i = 0; i < 3; ++i)
    {
        r.sizes[i] = static_cast<float>(m[i][i]);
        r.axes[i] = {static_cast<float>(v[0][i]), static_cast<float>(v[1][i]), static_cast<float>(v[2][i])};
    }
    return r;
}
} // namespace core
} // namespace septim
