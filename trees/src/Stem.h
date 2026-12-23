// What the trunk and the branches have in common: how one of them grows from its foot, ring by ring. The order in which
// random numbers are drawn here decides the tree (trees/GROWING.md).
#ifndef SEPTIM_TREES_STEM_H
#define SEPTIM_TREES_STEM_H

#include "CurveTable.h"
#include "Exact.h"
#include "Random.h"
#include "Rings.h"
#include "septim/trees/TreeFile.h"

#include <cmath>
#include <string>
#include <vector>

namespace septim::trees::detail
{
constexpr double DEGREE = PI / 180;
// More points than this in one level of detail are refused. [own], from BEHAVIOUR.md
constexpr std::uint64_t MOST_POINTS = 100000;

// The direction in which it grows, with the two that go with it.
struct Heading
{
    Place forward{0, 0, 1}, front{1, 0, 0}, side{0, 1, 0};

    void Turn(const Place& axis, double angle);
    // Toward upright, or away from it when `strength` is below 0. It can go past upright, and then swings back.
    void Straighten(double strength);
};

// The curves of one level, worked out once for all its branches.
struct LevelCurves
{
    explicit LevelCurves(const BranchLevel& level);

    const BranchLevel& level;
    CurveTable bend, strength, wind, length, radius, radiusAlong, startAngle, straighten;

    // The most that it bends at random at a place, in radians.
    double MostBend(double along) const { return level.bend.variation * bend.Nearest(along) * DEGREE; }
};

inline double Value(const Curve& curve, const CurveTable& table, double x)
{
    return curve.low + (double{curve.high} - curve.low) * table.Between(x);
}

// The numbers that are drawn once for a trunk or branch.
struct StemStart
{
    double length = 0;     // As a part of the tree's size, like the radius.
    double direction = 0;  // From -0.5 to 0.5; a whole turn is 1.
    double startAngle = 0; // In degrees.
    double strength = 0;   // Of straightening.
    double radius = 0;
    double wind = 0;
    double bendFront = 0, bendSide = 0; // At the foot, in radians.
};

// `value` gives the value of a curve for this trunk or branch, without its variation.
template <class ValueOf> StemStart DrawStart(const LevelCurves& c, Random& random, const ValueOf& value)
{
    const auto varied = [&](const Curve& curve, const CurveTable& table)
    { return value(curve, table) + curve.variation * random.NextAround(); };
    const BranchLevel& l = c.level;
    StemStart s;
    s.length = varied(l.length, c.length);
    s.direction = random.Next() - 0.5;
    s.startAngle = varied(l.startAngle, c.startAngle);
    s.strength = varied(l.straightenStrength, c.strength);
    s.radius = varied(l.radius, c.radius);
    s.wind = varied(l.wind, c.wind);
    random.Next(); // Its use is not known.
    s.bendFront = c.MostBend(0) * random.NextAround();
    s.bendSide = c.MostBend(0) * random.NextAround();
    return s;
}

// Grows from `foot` on. `heading` has the bend at the foot already.
std::vector<Ring> GrowRings(const LevelCurves& curves, double ringPower, Random& random, const Place& foot,
                            Heading heading, double length, double radius, double strength);

// The number of points of one trunk or branch of this level, and 0 when it is more than MOST_POINTS.
inline std::uint64_t PointsOf(const BranchLevel& level)
{
    // Each number on its own first: the largest two multiplied are 0 again, also in 64 bits.
    if (level.segments >= MOST_POINTS || level.sides >= MOST_POINTS)
        return 0;
    const std::uint64_t points = (std::uint64_t{level.segments} + 1) * (std::uint64_t{level.sides} + 1);
    return points <= MOST_POINTS ? points : 0;
}

// Is this a number of rings and points, and a power, that can be made? Otherwise `error` says why not.
bool GoodLevel(const TreeFile& file, std::size_t level, std::string& error);

// Are all numbers of these rings of a reasonable size?
bool GoodRings(const std::vector<Ring>& rings);
} // namespace septim::trees::detail

#endif
