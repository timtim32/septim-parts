#include "septim/trees/Trunk.h"

#include "Stem.h"

#include <new>

namespace septim::trees
{
namespace
{
using namespace detail;

// The game multiplies the size of a file by this. [code]
constexpr double SIZE_FACTOR = 10;

std::optional<Trunk> Grow(const TreeFile& file, std::uint32_t seed, std::string& error)
{
    if (file.general.levels.empty())
    {
        error = "the tree has no trunk";
        return std::nullopt;
    }
    if (!GoodLevel(file, 0, error))
        return std::nullopt;
    const LevelCurves curves(file.general.levels.front());

    // The size and the trunk each start with the seed, so the first number of both is the same one.
    Trunk trunk;
    trunk.seed = seed;
    trunk.size = SIZE_FACTOR * (double{file.general.size} + file.general.sizeVariation * Random(seed).NextAround());
    Random random(seed);
    // A trunk takes the `high` of a curve that a branch reads by its place on its parent, as it has none.
    const StemStart start =
        DrawStart(curves, random, [](const Curve& curve, const CurveTable&) { return double{curve.high}; });
    trunk.length = trunk.size * start.length;
    trunk.height = trunk.length * curves.level.childrenFrom;
    trunk.direction = 360 * start.direction;
    trunk.wind = start.wind;

    // It starts lying down and is then set up, so one of the two bends at the foot changes the direction.
    Heading heading;
    heading.Turn({0, 0, 1}, 2 * PI * start.direction + start.bendFront);
    heading.Turn(heading.side, (start.startAngle + 90) * DEGREE + start.bendSide);
    const double ringPower = file.levels16000.empty() ? 1 : double{file.levels16000.front().ringPower};
    trunk.rings = GrowRings(curves, ringPower, random, {}, heading, trunk.length, trunk.size * start.radius,
                            start.strength);
    trunk.width = 2 * trunk.rings.front().radius;
    if (!GoodRings(trunk.rings) || !(std::fabs(trunk.length) + std::fabs(trunk.height) < 1e9))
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
