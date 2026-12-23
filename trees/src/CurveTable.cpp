#include "CurveTable.h"

#include <algorithm>
#include <cmath>

namespace septim::trees::detail
{
namespace
{
double Bezier(double a, double b, double c, double d, double t)
{
    const double s = 1 - t;
    return s * s * s * a + 3 * s * s * t * b + 3 * s * t * t * c + t * t * t * d;
}

// The height at x of the piece between two points. The handles have the direction and the length (weight) of the file.
double Piece(const CurvePoint& from, const CurvePoint& to, double x)
{
    const double x1 = double{from.x} + double{from.directionX} * from.weight;
    const double x2 = double{to.x} - double{to.directionX} * to.weight;
    double low = 0, high = 1;
    for (int i = 0; i < 50; ++i)
    {
        const double middle = (low + high) / 2;
        if (Bezier(from.x, x1, x2, to.x, middle) < x)
            low = middle;
        else
            high = middle;
    }
    const double y1 = double{from.y} + double{from.directionY} * from.weight;
    const double y2 = double{to.y} - double{to.directionY} * to.weight;
    return Bezier(from.y, y1, y2, to.y, high);
}
} // namespace

CurveTable::CurveTable(const Curve& curve)
{
    const std::vector<CurvePoint>& p = curve.points;
    if (p.empty())
        return;
    m_end = p.back().y;
    std::size_t next = 1;
    for (int i = 0; i < PLACES; ++i)
    {
        const double x = static_cast<double>(i) / PLACES;
        while (next < p.size() && p[next].x < x)
            ++next;
        if (x <= p.front().x)
            m_y[static_cast<std::size_t>(i)] = p.front().y;
        else
            m_y[static_cast<std::size_t>(i)] = next < p.size() ? Piece(p[next - 1], p[next], x) : m_end;
    }
}

double CurveTable::Between(double x) const
{
    if (!(x > 0))
        return m_y.front();
    if (x >= 1)
        return m_end;
    // Place i holds the height at i / 500, but is found with 499: that is how the measured trees have it.
    const double place = x * (PLACES - 1);
    // An x right below 1 can round up to the last place, which has no next one.
    const std::size_t i = std::min<std::size_t>(static_cast<std::size_t>(place), PLACES - 2);
    return m_y[i] + (m_y[i + 1] - m_y[i]) * (place - static_cast<double>(i));
}

double CurveTable::Nearest(double x) const
{
    if (!(x > 0))
        return m_y.front();
    if (x >= 1)
        return m_end;
    return m_y[static_cast<std::size_t>(std::floor(x * (PLACES - 1) + 0.5))];
}
} // namespace septim::trees::detail
