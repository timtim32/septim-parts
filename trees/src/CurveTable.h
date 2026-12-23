// A curve of a tree file, worked out in 500 places. trees/GROWING.md says how this was found.
#ifndef SEPTIM_TREES_CURVE_TABLE_H
#define SEPTIM_TREES_CURVE_TABLE_H

#include "septim/trees/TreeFile.h"

#include <array>

namespace septim::trees::detail
{
class CurveTable
{
public:
    explicit CurveTable(const Curve& curve);

    // The height of the curve at x, on a straight line between two places. Outside 0 to 1 it is that of the end.
    double Between(double x) const;

    // The height of the curve in the place nearest to x.
    double Nearest(double x) const;

private:
    static constexpr int PLACES = 500;

    std::array<double, PLACES> m_y{};
    double m_end = 0;
};
} // namespace septim::trees::detail

#endif
