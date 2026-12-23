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
    // Steps of Newton, which come close very fast, and halving where such a step would leave the part that is left.
    double low = 0, high = 1;
    double t = to.x > from.x ? (x - from.x) / (double{to.x} - from.x) : 0.5;
    for (int i = 0; i < 60; ++i)
    {
        const double off = Bezier(from.x, x1, x2, to.x, t) - x;
        (off < 0 ? low : high) = t;
        const double s = 1 - t;
        const double slope = 3 * (s * s * (x1 - from.x) + 2 * s * t * (x2 - x1) + t * t * (to.x - x2));
        double next = t - off / slope;
        if (!(next > low && next < high))
            next = (low + high) / 2;
        const double step = std::fabs(next - t);
        t = next;
        if (step < 1e-15)
            break;
    }
    const double y1 = double{from.y} + double{from.directionY} * from.weight;
    const double y2 = double{to.y} - double{to.directionY} * to.weight;
    return Bezier(from.y, y1, y2, to.y, t);
}
} // namespace

CurveTable::CurveTable(const Curve& curve)
    : m_points(curve.points), m_end(curve.points.empty() ? 0 : curve.points.back().y)
{
}

double CurveTable::At(std::size_t place) const
{
    if (m_known[place])
        return m_y[place];
    const std::vector<CurvePoint>& p = m_points;
    const double x = static_cast<double>(place) / PLACES;
    double y = m_end;
    if (!p.empty() && x <= p.front().x)
        y = p.front().y;
    else
    {
        std::size_t next = 1;
        while (next < p.size() && p[next].x < x)
            ++next;
        if (next < p.size())
            y = Piece(p[next - 1], p[next], x);
    }
    m_known[place] = true;
    m_y[place] = y;
    return y;
}

double CurveTable::Between(double x) const
{
    if (!(x > 0))
        return At(0);
    if (x >= 1)
        return m_end;
    // Place i holds the height at i / 500, but is found with 499: that is how the measured trees have it.
    const double place = x * (PLACES - 1);
    // An x right below 1 can round up to the last place, which has no next one.
    const std::size_t i = std::min<std::size_t>(static_cast<std::size_t>(place), PLACES - 2);
    const double low = At(i);
    return low + (At(i + 1) - low) * (place - static_cast<double>(i));
}

double CurveTable::Nearest(double x) const
{
    if (!(x > 0))
        return At(0);
    if (x >= 1)
        return m_end;
    return At(static_cast<std::size_t>(std::floor(x * (PLACES - 1) + 0.5)));
}
} // namespace septim::trees::detail
