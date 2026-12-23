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
// The game's files have 5 at most. [own]
constexpr std::size_t MOST_LEVELS = 16;

// How many branches a parent has: the number in the file is for one as long as the tree is large.
std::uint64_t CountOf(const BranchLevel& level, double length, double size)
{
    // Rounded to a float first: 100 times 0.7 must give 70, and in a file that is just below 0.7.
    const double count = std::floor(static_cast<double>(static_cast<float>(level.children * (length / size))));
    if (!(count >= 1))
        return 0;
    return count < 1e9 ? static_cast<std::uint64_t>(count) : 1000000000u;
}

// What a branch needs of the trunk or branch it grows on.
struct Parent
{
    const std::vector<Ring>& rings;
    double length;
    std::uint32_t seed;
    std::uint32_t number; // Branch::TRUNK, or its place in the list.
};

struct Growing
{
    const TreeFile& file;
    double size;
    std::vector<LevelCurves> curves; // Of level 1 and further.
    std::vector<Branch> branches;
    std::uint64_t points = 0;

    double RingPower(std::size_t level) const
    {
        return level < file.levels16000.size() ? double{file.levels16000[level].ringPower} : 1;
    }

    Branch One(const Parent& parent, std::size_t level, std::uint32_t seed, bool first) const;
    bool OnParent(const Parent& parent, std::size_t level, std::string& error);
};

Branch Growing::One(const Parent& parent, std::size_t level, std::uint32_t seed, bool first) const
{
    const BranchLevel& parentLevel = file.general.levels[level - 1];
    const LevelCurves& own = curves[level - 1];
    Random random(seed);
    Branch branch;
    branch.parent = parent.number;
    branch.level = static_cast<std::uint32_t>(level);
    branch.seed = seed;
    // The first one always stands near the end.
    const double number = random.Next();
    const double between = first ? 0.85 + 0.1 * number : number;
    branch.onParent = std::clamp(
        parentLevel.childrenFrom + (double{parentLevel.childrenTo} - parentLevel.childrenFrom) * between, 0.0, 1.0);

    // Curves are read by the place between the first and the last one that is possible, not by the place on the parent.
    const StemStart start = DrawStart(
        own, random, [&](const Curve& curve, const CurveTable& table) { return Value(curve, table, between); });
    branch.length = size * start.length;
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
    branch.rings = GrowRings(own, RingPower(level), random, foot, heading, branch.length,
                             std::min(size * start.radius, MOST_OF_PARENT * parentRadius), start.strength);
    return branch;
}

bool Growing::OnParent(const Parent& parent, std::size_t level, std::string& error)
{
    if (level > curves.size())
        return true;
    const BranchLevel& own = file.general.levels[level];
    const std::uint64_t count = CountOf(file.general.levels[level - 1], parent.length, size);
    const std::uint64_t each = (std::uint64_t{own.segments} + 1) * (std::uint64_t{own.sides} + 1);
    if (count > (MOST_POINTS - points) / each)
    {
        error = "branch level " + std::to_string(level) + " asks for too many points";
        return false;
    }
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const auto number = static_cast<std::uint32_t>(branches.size());
        // The seeds of neighbours overlap, so two branches can have the same one. That is how the original does it.
        branches.push_back(One(parent, level, parent.seed + SEED_STEP * (i + 1), i == 0));
        points += each;
        // The list may move while it grows, so the rings are kept aside for the children.
        std::vector<Ring> rings = std::move(branches.back().rings);
        if (!GoodRings(rings))
        {
            error = "branch " + std::to_string(number) + " is too large";
            return false;
        }
        const Parent self{rings, branches[number].length, branches[number].seed, number};
        if (points > MOST_POINTS || !OnParent(self, level + 1, error))
            return false;
        branches[number].rings = std::move(rings);
    }
    return true;
}

std::optional<std::vector<Branch>> Grow(const TreeFile& file, const Trunk& trunk, std::string& error)
{
    // The first level of a file is the trunk, and the last one is no level of branches.
    const std::size_t levels = file.general.levels.size();
    if (levels < 3 || trunk.rings.size() < 2)
        return std::vector<Branch>{};
    if (levels > MOST_LEVELS)
    {
        error = "the tree has " + std::to_string(levels) + " branch levels";
        return std::nullopt;
    }
    Growing growing{file, trunk.size, {}, {}};
    growing.curves.reserve(levels - 2);
    for (std::size_t i = 1; i + 1 < levels; ++i)
    {
        if (!GoodLevel(file, i, error))
            return std::nullopt;
        growing.curves.emplace_back(file.general.levels[i]);
    }
    if (!growing.OnParent({trunk.rings, trunk.length, trunk.seed, Branch::TRUNK}, 1, error))
        return std::nullopt;
    return std::move(growing.branches);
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
