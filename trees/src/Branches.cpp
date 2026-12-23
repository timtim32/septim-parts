#include "septim/trees/Branches.h"

#include "Stem.h"

#include <algorithm>
#include <new>

namespace septim::trees
{
namespace
{
using namespace detail;

// Each branch starts a row of random numbers of its own. Its seed is this much more than that of the one before it.
constexpr std::uint32_t SEED_STEP = 3;
// A branch is at most this part of its parent's radius where it starts.
constexpr double MOST_OF_PARENT = 0.85;

// How many branches a parent has: the number in the file is for one as long as the tree is large.
std::uint64_t CountOf(const BranchLevel& level, double length, double size)
{
    // Rounded to a float first: 100 times 0.7 must give 70, and in a file that is just below 0.7.
    const double count = std::floor(static_cast<double>(static_cast<float>(level.children * (length / size))));
    if (!(count >= 1))
        return 0;
    return count < 1e9 ? static_cast<std::uint64_t>(count) : 1000000000u;
}

Branch GrowOne(const Trunk& parent, const BranchLevel& parentLevel, const LevelCurves& curves, double ringPower,
               std::uint32_t seed, bool first)
{
    Random random(seed);
    Branch branch;
    branch.seed = seed;
    // The first one always stands near the end.
    const double number = random.Next();
    const double between = first ? 0.85 + 0.1 * number : number;
    branch.onParent = std::clamp(
        parentLevel.childrenFrom + (double{parentLevel.childrenTo} - parentLevel.childrenFrom) * between, 0.0, 1.0);

    // Curves are read by the place between the first and the last one that is possible, not by the place on the parent.
    const StemStart start = DrawStart(
        curves, random, [&](const Curve& curve, const CurveTable& table) { return Value(curve, table, between); });
    branch.length = parent.size * start.length;
    branch.wind = start.wind;

    // It starts between two rings of its parent, and leans away from the direction of the lower one.
    const std::vector<Ring>& rings = parent.rings;
    const auto above = std::upper_bound(rings.begin() + 1, rings.end() - 1, branch.onParent,
                                        [](double along, const Ring& ring) { return along < ring.along; });
    const Ring &high = *above, &low = *(above - 1);
    const double gap = high.along - low.along;
    const double part = gap > 0 ? std::clamp((branch.onParent - low.along) / gap, 0.0, 1.0) : 0;
    const Place foot = low.centre + (high.centre - low.centre) * part;
    const double parentRadius = low.radius + (high.radius - low.radius) * part;

    Heading heading{low.forward, low.front, low.side};
    heading.Turn(heading.forward, 2 * PI * start.direction);
    heading.Turn(heading.front, -start.bendFront);
    heading.Turn(heading.side, start.startAngle * DEGREE + start.bendSide);
    branch.rings = GrowRings(curves, ringPower, random, foot, heading, branch.length,
                             std::min(parent.size * start.radius, MOST_OF_PARENT * parentRadius), start.strength);
    return branch;
}

std::optional<std::vector<Branch>> Grow(const TreeFile& file, const Trunk& trunk, std::string& error)
{
    std::vector<Branch> branches;
    // The last level of a file is no level of branches.
    if (file.general.levels.size() < 3 || trunk.rings.size() < 2)
        return branches;
    if (!GoodLevel(file, 1, error))
        return std::nullopt;
    const BranchLevel &parentLevel = file.general.levels[0], &level = file.general.levels[1];
    const std::uint64_t count = CountOf(parentLevel, trunk.length, trunk.size);
    const std::uint64_t points = (std::uint64_t{level.segments} + 1) * (std::uint64_t{level.sides} + 1);
    if (count * points > MOST_POINTS)
    {
        error = "the trunk asks for " + std::to_string(count) + " branches of " + std::to_string(points) + " points";
        return std::nullopt;
    }

    const LevelCurves curves(level);
    const double ringPower = file.levels16000.size() > 1 ? double{file.levels16000[1].ringPower} : 1;
    branches.reserve(static_cast<std::size_t>(count));
    for (std::uint32_t i = 0; i < count; ++i)
    {
        branches.push_back(
            GrowOne(trunk, parentLevel, curves, ringPower, trunk.seed + SEED_STEP * (i + 1), i == 0));
        if (!GoodRings(branches.back().rings))
        {
            error = "branch " + std::to_string(i) + " is too large";
            return std::nullopt;
        }
    }
    return branches;
}
} // namespace

std::optional<std::vector<Branch>> GrowBranches(const TreeFile& file, const Trunk& trunk, std::string& error) noexcept
{
    error.clear();
    try
    {
        return Grow(file, trunk, error);
    }
    catch (const std::bad_alloc&)
    {
        error = "out of memory"; // Short enough to need none itself.
        return std::nullopt;
    }
}
} // namespace septim::trees
