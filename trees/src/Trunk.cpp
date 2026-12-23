#include "Trunk.h"

#include "Stem.h"

namespace septim::trees::detail
{
// The game multiplies the size of a file by this. [code]
constexpr double SIZE_FACTOR = 10;

std::optional<Trunk> GrowTrunk(const TreeFile& file, std::uint32_t seed, std::string& error)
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
    Stem& stem = trunk.stem;
    stem.seed = seed;
    stem.windGroup = static_cast<std::uint8_t>(seed % 4);
    // The size and all lengths are rounded to floats, as in the original: the number of branches hangs on it.
    trunk.size = static_cast<float>(
        SIZE_FACTOR * (double{file.general.size} + file.general.sizeVariation * Random(seed).NextAround()));
    Random random(seed);
    // A trunk takes the `high` of a curve that a branch reads by its place on its parent, as it has none.
    const StemStart start =
        DrawStart(curves, random, [](const Curve& curve, const CurveTable&) { return double{curve.high}; });
    stem.length = static_cast<float>(trunk.size) * static_cast<float>(start.length);
    trunk.height = stem.length * curves.level.childrenFrom;
    stem.direction = 360 * start.direction;
    stem.wind = start.wind;

    // It starts lying down and is then set up, so one of the two bends at the foot changes the direction.
    Heading heading;
    heading.Turn({0, 0, 1}, 2 * PI * start.direction + start.bendFront);
    heading.Turn(heading.side, (start.startAngle + 90) * DEGREE + start.bendSide);
    const double ringPower = file.levels16000.empty() ? 1 : double{file.levels16000.front().ringPower};
    stem.rings = GrowRings(curves, ringPower, random, {}, heading, stem.length, trunk.size * start.radius,
                            start.strength);
    trunk.width = 2 * stem.rings.front().radius;
    if (!GoodRings(stem.rings) || !(std::fabs(stem.length) + std::fabs(trunk.height) < 1e9))
    {
        error = "the trunk is too large";
        return std::nullopt;
    }
    return trunk;
}
} // namespace septim::trees::detail
