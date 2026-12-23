#include "Branches.h"

#include "Stem.h"

#include <algorithm>
#include <unordered_map>

namespace septim::trees::detail
{
namespace
{
// Each branch starts a row of random numbers of its own. Its seed is this much more than that of the one before it.
constexpr std::uint32_t SEED_STEP = 3;
// A branch is at most this part of its parent's radius where it starts.
constexpr double MOST_OF_PARENT = 0.85;
// The angle between a twig and its branch, in degrees.
constexpr double TWIG_ANGLE = 60;
// Limits against files that ask for too much. The game's files have 5 levels, and their trees 1500 leaves. [own]
constexpr std::size_t MOST_LEVELS = 16;
constexpr std::size_t MOST_LEAVES = 20000;
constexpr std::uint64_t MOST_TWIGS = 1000000;
// How often two leaves are compared. The largest tree of the game needs a fraction of it. A count and not a time, so
// the answer is the same on every computer.
constexpr std::uint64_t MOST_COMPARISONS = 200000000;

// How many branches or twigs grow on one: the number in the file is for one as long as the tree is large.
std::uint64_t CountOf(const BranchLevel& level, double length, double size)
{
    // In floats and in this order, as the original does it. Three times 1 / 3 can be 2 here, and then the tree has one
    // branch less.
    const float each = level.children / static_cast<float>(size);
    const float count = std::floor(static_cast<float>(length) * each);
    if (!(count >= 1))
        return 0;
    return count < 1e9f ? static_cast<std::uint64_t>(count) : 1000000000u;
}

// The same for twigs, which the original rounds in another order.
std::uint64_t TwigsOf(const BranchLevel& level, double length, double size)
{
    const float count = std::floor(static_cast<float>(level.children * (length / size)));
    if (!(count >= 1))
        return 0;
    return count < 1e9f ? static_cast<std::uint64_t>(count) : 1000000000u;
}

// The place `along` between two rings.
struct Between
{
    const Ring& low;
    Place centre;
    double radius;
};

Between Find(const std::vector<Ring>& rings, double along)
{
    const auto above = std::upper_bound(rings.begin() + 1, rings.end() - 1, along,
                                        [](double a, const Ring& ring) { return a < ring.along; });
    const Ring &high = *above, &low = *(above - 1);
    const double gap = high.along - low.along;
    const double part = gap > 0 ? std::clamp((along - low.along) / gap, 0.0, 1.0) : 0;
    return {low, low.centre + (high.centre - low.centre) * part, low.radius + (high.radius - low.radius) * part};
}

double OnParent(const BranchLevel& parent, double between)
{
    return std::clamp(parent.childrenFrom + (double{parent.childrenTo} - parent.childrenFrom) * between, 0.0, 1.0);
}

// Finds quickly whether a leaf stands in the way of another one. Space is divided into cubes as large as the largest
// distance that is asked for.
class LeafSpace
{
public:
    explicit LeafSpace(double largest) : m_cell(std::fmax(largest, 1e-3)) {}

    // Is there a leaf that is closer than `distance` in all three directions?
    bool Taken(const Place& p, double distance)
    {
        const Cube c = CubeOf(p);
        for (std::int64_t x = c.x - 1; x <= c.x + 1; ++x)
            for (std::int64_t y = c.y - 1; y <= c.y + 1; ++y)
                for (std::int64_t z = c.z - 1; z <= c.z + 1; ++z)
                {
                    const auto found = m_leaves.find(Key({x, y, z}));
                    if (found == m_leaves.end())
                        continue;
                    m_comparisons += found->second.size();
                    for (const Place& q : found->second)
                        if (std::fabs(p.x - q.x) < distance && std::fabs(p.y - q.y) < distance &&
                            std::fabs(p.z - q.z) < distance)
                            return true;
                }
        return false;
    }
    void Add(const Place& p) { m_leaves[Key(CubeOf(p))].push_back(p); }
    void Clear() { m_leaves.clear(); }
    std::uint64_t Comparisons() const { return m_comparisons; }

private:
    struct Cube
    {
        std::int64_t x, y, z;
    };
    Cube CubeOf(const Place& p) const { return {Side(p.x), Side(p.y), Side(p.z)}; }
    std::int64_t Side(double v) const { return static_cast<std::int64_t>(std::floor(v / m_cell)); }
    // Two cubes with the same key only cost time.
    static std::uint64_t Key(const Cube& c)
    {
        return static_cast<std::uint64_t>(c.x) * 73856093u ^ static_cast<std::uint64_t>(c.y) * 19349663u ^
               static_cast<std::uint64_t>(c.z) * 83492791u;
    }

    double m_cell;
    std::uint64_t m_comparisons = 0;
    std::unordered_map<std::uint64_t, std::vector<Place>> m_leaves;
};

class Growing
{
public:
    Growing(const TreeFile& file, double size, const Wind& wind)
        : m_file(file), m_size(size), m_wind(wind), m_twigs(file.general.levels.back().length),
          m_space(LargestDistance())
    {
        const std::vector<LeafKind>& kinds = file.leaves.kinds;
        for (std::uint32_t i = 0; i < kinds.size() && i < 32767; ++i)
            (kinds[i].blossom != 0 ? m_blossoms : m_plain).push_back(i);
    }

    bool Start(const Trunk& trunk, std::string& error)
    {
        const std::size_t levels = m_file.general.levels.size();
        m_curves.reserve(levels);
        for (std::size_t i = 1; i + 1 < levels; ++i)
        {
            if (!GoodLevel(m_file, i, error))
                return false;
            m_curves.emplace_back(m_file.general.levels[i]);
        }
        return OnStem(trunk.stem, Stem::NONE, error);
    }

    Growth growth;

private:
    // The card's width is for a tree of the size in the file, without the variation.
    double Distance(const LeafKind& kind) const
    {
        return double{m_file.leaves.spacing} * std::fmax(kind.relativeSize.x, kind.relativeSize.y) *
               m_file.general.size * 10;
    }
    double LargestDistance() const
    {
        double most = 0;
        for (const LeafKind& kind : m_file.leaves.kinds)
            most = std::fmax(most, Distance(kind));
        return most;
    }

    // Grows all branches of one trunk or branch, each with what grows on it.
    bool OnStem(const Stem& parent, std::uint32_t number, std::string& error)
    {
        const std::size_t level = parent.level + std::size_t{1};
        if (level > m_curves.size())
            return true;
        const BranchLevel& own = m_file.general.levels[level];
        const std::uint64_t count = CountOf(m_file.general.levels[level - 1], parent.length, m_size);
        const std::uint64_t each = PointsOf(own); // Not 0: GoodLevel was asked.
        if (count > (MOST_POINTS - m_points) / each)
        {
            error = "branch level " + std::to_string(level) + " asks for too many points";
            return false;
        }
        m_points += count * each;
        for (std::uint32_t i = 0; i < count; ++i)
        {
            if (level == 1 && m_file.leaves.spacingWithin == 1)
                m_space.Clear(); // Only the leaves on one branch of the trunk keep their distance.
            // The seeds of neighbours overlap, so two branches can have the same one. The original does that too.
            Random random(parent.seed + SEED_STEP * (i + 1));
            Stem branch = One(parent, number, parent.seed + SEED_STEP * (i + 1), random, i == 0);
            if (!GoodRings(branch.rings))
            {
                error = "a branch of level " + std::to_string(level) + " is too large";
                return false;
            }
            const auto self = static_cast<std::uint32_t>(growth.branches.size());
            growth.branches.push_back(Stem{}); // Keeps its place in the order.
            const bool good =
                level == m_curves.size() ? Leaves(branch, self, random, error) : OnStem(branch, self, error);
            if (!good)
                return false;
            growth.branches[self] = std::move(branch);
        }
        return true;
    }

    Stem One(const Stem& parent, std::uint32_t parentNumber, std::uint32_t seed, Random& random, bool first) const
    {
        const std::size_t level = parent.level + std::size_t{1};
        const LevelCurves& own = m_curves[level - 1];
        Stem branch;
        branch.parent = parentNumber;
        branch.level = static_cast<std::uint32_t>(level);
        branch.seed = seed;
        // The first one always stands near the end.
        const double number = random.Next();
        const double between = first ? 0.85 + 0.1 * number : number;
        branch.onParent = OnParent(m_file.general.levels[level - 1], between);
        branch.inside = parent.inside * (1 - between);
        branch.darkAtFoot = level == 1 ? 1 - between * between : parent.darkAtFoot * (1 - between);

        // Curves are read by the place between the first and the last one that is possible, not by the place on the
        // parent.
        const StemStart start = DrawStart(own, random, [&](const Curve& curve, const CurveTable& table)
                                          { return Value(curve, table, between); });
        branch.length = static_cast<float>(m_size) * static_cast<float>(start.length);
        branch.direction = 360 * start.direction;
        branch.wind = start.wind;
        const bool ownWind = m_file.section11000.windLevel == level;
        branch.windBefore = ownWind ? 0 : m_wind.At(parent, branch.onParent);
        branch.windGroup = ownWind ? static_cast<std::uint8_t>(seed % 4) : parent.windGroup;

        // It starts between two rings of its parent, and leans away from the direction of the lower one.
        const Between foot = Find(parent.rings, branch.onParent);
        Heading heading{foot.low.forward, foot.low.front, foot.low.side};
        heading.Turn(heading.forward, 2 * PI * start.direction);
        heading.Turn(heading.front, -start.bendFront);
        heading.Turn(heading.side, start.startAngle * DEGREE + start.bendSide);
        const double ringPower = level < m_file.levels16000.size() ? double{m_file.levels16000[level].ringPower} : 1;
        branch.rings = GrowRings(own, ringPower, random, foot.centre, heading, branch.length,
                                 std::min(m_size * start.radius, MOST_OF_PARENT * foot.radius), start.strength);
        return branch;
    }

    // Blossoms only grow on branches far enough along their parent, and there with a certain chance.
    std::uint32_t CardOf(std::uint32_t pick, const Stem& branch) const
    {
        const bool blossom = !m_blossoms.empty() && branch.onParent >= m_file.leaves.blossomsFrom &&
                             pick % 1000 < m_file.leaves.blossomChance * 1000;
        const std::vector<std::uint32_t>& from = blossom || m_plain.empty() ? m_blossoms : m_plain;
        const std::uint32_t card = pick % (2 * static_cast<std::uint32_t>(from.size()));
        return 2 * from[card / 2] + card % 2;
    }

    // A leaf sits at the end of a twig that is not drawn. The row of the branch goes on: four numbers for a twig, and
    // two more when its leaf finds room.
    bool Leaves(const Stem& branch, std::uint32_t number, Random& random, std::string& error)
    {
        const std::vector<LeafKind>& kinds = m_file.leaves.kinds;
        if (kinds.empty())
            return true;
        const BranchLevel& own = m_file.general.levels[branch.level];
        const std::uint64_t count = TwigsOf(own, branch.length, m_size);
        m_twigCount += count;
        if (m_twigCount > MOST_TWIGS)
        {
            error = "the tree asks for too many leaves";
            return false;
        }
        for (std::uint64_t i = 0; i < count; ++i)
        {
            const double between = random.Next();
            const double longer = random.NextAround();
            const double direction = random.Next() - 0.5;
            // In floats, as the original: another rounding here gives another picture.
            const float pick = static_cast<float>(random.Next()) * 1e6f;

            LeafPlace leaf;
            leaf.branch = number;
            leaf.onBranch = OnParent(own, between);
            leaf.inside = branch.inside * (1 - between);
            leaf.card = CardOf(static_cast<std::uint32_t>(pick), branch);
            const Between foot = Find(branch.rings, leaf.onBranch);
            Heading heading{foot.low.forward, foot.low.front, foot.low.side};
            heading.Turn(heading.forward, 2 * PI * direction);
            heading.Turn(heading.side, TWIG_ANGLE * DEGREE);
            const Curve& twig = m_file.general.levels.back().length;
            const double length = m_size * (Value(twig, m_twigs, between) + twig.variation * longer);
            leaf.centre = foot.centre + heading.forward * length;
            if (!(std::fabs(leaf.centre.x) + std::fabs(leaf.centre.y) + std::fabs(leaf.centre.z) < 1e9))
            {
                error = "a leaf is too far away";
                return false;
            }
            const bool taken = m_space.Taken(leaf.centre, Distance(kinds[leaf.card / 2]));
            if (m_space.Comparisons() > MOST_COMPARISONS)
            {
                error = "the leaves stand too close together";
                return false;
            }
            if (taken)
                continue;
            leaf.first = random.Next();
            leaf.second = random.Next();
            if (growth.leaves.size() == MOST_LEAVES)
            {
                error = "the tree has more than " + std::to_string(MOST_LEAVES) + " leaves";
                return false;
            }
            m_space.Add(leaf.centre);
            growth.leaves.push_back(leaf);
        }
        return true;
    }

    const TreeFile& m_file;
    const double m_size;
    const Wind& m_wind;
    const CurveTable m_twigs;          // The last level of a file: the length of the twigs under the leaves.
    std::vector<LevelCurves> m_curves; // Of level 1 and further.
    LeafSpace m_space;
    std::vector<std::uint32_t> m_plain, m_blossoms; // Numbers of leaf kinds.
    std::uint64_t m_points = 0, m_twigCount = 0;
};
} // namespace

std::optional<Growth> GrowBranches(const TreeFile& file, const Trunk& trunk, const Wind& wind, std::string& error)
{
    // The first level of a file is the trunk, and the last one is for the twigs.
    const std::size_t levels = file.general.levels.size();
    if (levels < 3 || trunk.stem.rings.size() < 2)
        return Growth{};
    if (levels > MOST_LEVELS)
    {
        error = "the tree has " + std::to_string(levels) + " branch levels";
        return std::nullopt;
    }
    Growing growing(file, trunk.size, wind);
    if (!growing.Start(trunk, error))
        return std::nullopt;
    return std::move(growing.growth);
}

Wind::Wind(const TreeFile& file) : m_file(file)
{
    m_along.reserve(file.general.levels.size());
    for (const BranchLevel& level : file.general.levels)
        m_along.emplace_back(level.windAlong);
}

double Wind::At(const Stem& stem, double along) const
{
    const std::uint32_t from = m_file.section11000.windLevel;
    if (stem.level < from)
        return 0;
    if (stem.level > from && !(m_file.ending && m_file.ending->branchesMove != 0))
        return stem.windBefore;
    double own = stem.wind * Value(m_file.general.levels[stem.level].windAlong, m_along[stem.level], along);
    if (stem.level == from)
        own *= along;
    return stem.windBefore + own * (1 - stem.windBefore);
}
} // namespace septim::trees::detail
