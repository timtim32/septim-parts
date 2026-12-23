#include "septim/trees/Trunk.h"

#include "CurveTable.h"
#include "Exact.h"
#include "Random.h"

#include <cmath>
#include <new>

namespace septim::trees
{
namespace
{
using namespace detail;

// The game multiplies the size of a file by this. [code]
constexpr double SIZE_FACTOR = 10;
// More points than this in one level of detail are refused. [own], from BEHAVIOUR.md
constexpr std::uint64_t MOST_POINTS = 100000;
constexpr double DEGREE = PI / 180;

double Dot(const Place& a, const Place& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

Place Cross(const Place& a, const Place& b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

Place Turned(const Place& v, const Place& axis, const SinCos& by)
{
    const Place c = Cross(axis, v);
    const double d = Dot(axis, v) * (1 - by.cos);
    return {v.x * by.cos + c.x * by.sin + axis.x * d, v.y * by.cos + c.y * by.sin + axis.y * d,
            v.z * by.cos + c.z * by.sin + axis.z * d};
}

// The direction in which the trunk grows, with the two that go with it.
struct Heading
{
    Place along{0, 0, 1}, front{1, 0, 0}, side{0, 1, 0};

    void Turn(const Place& axis, double angle)
    {
        const SinCos by = SinCosOf(angle);
        along = Turned(along, axis, by);
        front = Turned(front, axis, by);
        side = Turned(side, axis, by);
    }

    // Toward upright, or away from it when `strength` is below 0. It can go past upright, and then swings back.
    void Straighten(double strength)
    {
        const Place axis{along.y, -along.x, 0}; // At right angles to `along` and to the z axis.
        const double sine = std::sqrt(axis.x * axis.x + axis.y * axis.y);
        if (!(sine > 1e-12))
            return;
        const double angle = AngleOf(sine, along.z);
        Turn({axis.x / sine, axis.y / sine, 0}, strength * angle * (1 - angle / PI));
    }
};

std::optional<Trunk> Grow(const TreeFile& file, std::uint32_t seed, std::string& error)
{
    if (file.general.levels.empty())
    {
        error = "the tree has no trunk";
        return std::nullopt;
    }
    const BranchLevel& level = file.general.levels.front();
    const std::uint64_t segments = level.segments;
    // Each by itself first: together they could run past 64 bits.
    const bool tooMany = segments >= MOST_POINTS || level.sides >= MOST_POINTS ||
                         (segments + 1) * (std::uint64_t{level.sides} + 1) > MOST_POINTS;
    if (segments == 0 || tooMany)
    {
        error =
            "the trunk asks for " + std::to_string(level.segments) + " by " + std::to_string(level.sides) + " points";
        return std::nullopt;
    }

    // The size and the trunk each start with the seed, so the first number of both is the same one.
    const double size =
        SIZE_FACTOR * (double{file.general.size} + file.general.sizeVariation * Random(seed).NextAround());
    Random random(seed);
    // A trunk takes the `high` of a curve that is read by the place on the parent, as it has none.
    const double length = size * (double{level.length.high} + level.length.variation * random.NextAround());
    const double direction = 2 * PI * random.Next();
    const double startAngle = double{level.startAngle.high} + level.startAngle.variation * random.NextAround();
    random.Next();
    const double radius = size * (double{level.radius.high} + level.radius.variation * random.NextAround());
    for (int i = 5; i < 9; ++i)
        random.Next();

    const CurveTable radiusAlong(level.radiusAlong), bend(level.bend), straighten(level.straighten);
    const auto radiusAt = [&](double t)
    {
        const double part = double{level.radiusAlong.low} +
                            (double{level.radiusAlong.high} - level.radiusAlong.low) * radiusAlong.Between(t);
        return radius * (part + level.radiusAlong.variation * random.NextAround());
    };

    Heading heading;
    heading.Turn({0, 0, 1}, direction);
    heading.Turn(heading.side, -(startAngle + 90) * DEGREE);

    Trunk trunk;
    trunk.length = length;
    trunk.width = 2 * radius;
    trunk.rings.reserve(static_cast<std::size_t>(segments) + 1);
    Place centre;
    double ringRadius = radiusAt(0);
    const double step = length / static_cast<double>(segments);
    for (std::uint64_t i = 0; i < segments; ++i)
    {
        const double t = static_cast<double>(i) / static_cast<double>(segments);
        const double up = double{level.straighten.low} +
                          (double{level.straighten.high} - level.straighten.low) * straighten.Between(t);
        heading.Straighten(2 * (2 * up - 1));
        const double most = level.bend.variation * bend.Nearest(t) * DEGREE;
        const double first = most * random.NextAround(), second = most * random.NextAround();
        heading.Turn(heading.front, first);
        heading.Turn(heading.side, -second);

        trunk.rings.push_back({centre, heading.along, heading.front, heading.side, ringRadius});
        centre = {centre.x + heading.along.x * step, centre.y + heading.along.y * step,
                  centre.z + heading.along.z * step};
        ringRadius = radiusAt(static_cast<double>(i + 1) / static_cast<double>(segments));
        random.Next();
        random.Next();
    }
    trunk.rings.push_back({centre, heading.along, heading.front, heading.side, ringRadius});

    const double sum = std::fabs(length) + std::fabs(radius) + std::fabs(centre.x) + std::fabs(centre.y) +
                       std::fabs(centre.z) + std::fabs(ringRadius);
    if (!(sum < 1e9))
    {
        error = "the trunk is too large";
        return std::nullopt;
    }
    return trunk;
}
} // namespace

std::optional<Trunk> GrowTrunk(const TreeFile& file, std::uint32_t seed, std::string& error) noexcept
{
    error.clear();
    try
    {
        return Grow(file, seed, error);
    }
    catch (const std::bad_alloc&)
    {
        error = "out of memory"; // Short enough to need none itself.
        return std::nullopt;
    }
}
} // namespace septim::trees
