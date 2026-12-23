// A curve of a tree file, worked out in 500 places. trees/GROWING.md says how this was found.
//
// A place is worked out when it is asked for the first time, because most of them never are. So one table is for one
// thread: each tree that grows has its own.
#ifndef SEPTIM_TREES_CURVE_TABLE_H
#define SEPTIM_TREES_CURVE_TABLE_H

#include "septim/trees/TreeFile.h"

#include <array>
#include <bitset>
#include <cstddef>
#include <vector>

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

    double At(std::size_t place) const;

    std::vector<CurvePoint> m_points;
    double m_end = 0;
    mutable std::array<double, PLACES> m_y; // Only those that are known have a value.
    mutable std::bitset<PLACES> m_known;
};
} // namespace septim::trees::detail

#endif
