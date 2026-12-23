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
        // Past level it is the angle to straight down that counts, so a trunk that hangs is hardly turned.
        const double angle = AngleOf(sine, along.z), toAxis = AngleOf(sine, std::fabs(along.z));
        Turn({axis.x / sine, axis.y / sine, 0}, strength * toAxis * (1 - angle / PI));
    }
};

double Value(const Curve& curve, double height) { return curve.low + (double{curve.high} - curve.low) * height; }

std::optional<Trunk> Grow(const TreeFile& file, std::uint32_t seed, std::string& error)
{
    if (file.general.levels.empty())
    {
        error = "the tree has no trunk";
        return std::nullopt;
    }
    const BranchLevel& level = file.general.levels.front();
    const std::uint64_t segments = level.segments;
    if (segments == 0 || (segments + 1) * (std::uint64_t{level.sides} + 1) > MOST_POINTS)
    {
        error =
            "the trunk asks for " + std::to_string(level.segments) + " by " + std::to_string(level.sides) + " points";
        return std::nullopt;
    }

    const double power = file.levels16000.empty() ? 1 : double{file.levels16000.front().ringPower};
    if (!(power >= 0 && power <= 100))
    {
        error = "the trunk asks for rings at a power of " + std::to_string(power);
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
    const double strength =
        double{level.straightenStrength.high} + level.straightenStrength.variation * random.NextAround();
    const double radius = size * (double{level.radius.high} + level.radius.variation * random.NextAround());
    random.Next();
    random.Next();

    const CurveTable radiusAlong(level.radiusAlong), bend(level.bend), straighten(level.straighten);
    // The most that the trunk bends at random at a place, in radians.
    const auto mostBend = [&](double t) { return level.bend.variation * bend.Nearest(t) * DEGREE; };
    // At the foot the bend changes the two angles it starts with.
    const double turn = mostBend(0) * random.NextAround();
    const double lean = mostBend(0) * random.NextAround();
    const auto radiusAt = [&](double t)
    {
        const double part = double{level.radiusAlong.low} +
                            (double{level.radiusAlong.high} - level.radiusAlong.low) * radiusAlong.Between(t);
        return radius * (part + level.radiusAlong.variation * random.NextAround());
    };

    Heading heading;
    heading.Turn({0, 0, 1}, direction + turn);
    heading.Turn(heading.side, -((startAngle + 90) * DEGREE + lean));

    Trunk trunk;
    trunk.length = length;
    trunk.rings.reserve(static_cast<std::size_t>(segments) + 1);
    Place centre;
    double ringRadius = radiusAt(0);
    trunk.width = 2 * ringRadius;
    const auto placeOf = [&](std::uint64_t ring)
    { return Power(static_cast<double>(ring) / static_cast<double>(segments), power); };
    double t = 0;
    for (std::uint64_t i = 0; i < segments; ++i)
    {
        const double up = Value(level.straighten, straighten.Between(t));
        heading.Straighten(strength * 2 * (2 * up - 1));
        const double first = random.NextAround(), second = random.NextAround();
        if (i > 0) // Two numbers are drawn for the first ring as well, and do nothing.
        {
            const double most = mostBend(t);
            heading.Turn(heading.front, most * first);
            heading.Turn(heading.side, -most * second);
        }

        trunk.rings.push_back({centre, heading.along, heading.front, heading.side, ringRadius});
        const double next = placeOf(i + 1);
        const double step = length * (next - t);
        centre = {centre.x + heading.along.x * step, centre.y + heading.along.y * step,
                  centre.z + heading.along.z * step};
        t = next;
        ringRadius = radiusAt(t);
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
