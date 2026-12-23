// Whole trees, on made-up files: leaves, levels of detail, light and wind. What the rules rest on is in
// trees/GROWING.md.
#include "Branches.h"
#include "Check.h"
#include "Exact.h"
#include "Fields.h"
#include "Random.h"
#include "septim/trees/Tree.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>

using namespace septim::trees;
using namespace septim::trees::detail;

namespace
{
bool Near(double a, double b, double most) { return std::fabs(a - b) <= most; }

Curve Flat(float value, float variation = 0)
{
    return {value, value, variation, {{0, 1, 1, 0, 0.1f}, {1, 1, 1, 0, 0.1f}}};
}
Curve Line(float from, float to, float variation = 0)
{
    return {from, to, variation, {{0, 0, 0.70710678f, 0.70710678f, 0}, {1, 1, 0.70710678f, 0.70710678f, 0}}};
}

BranchLevel Level(float length, float radius, float startAngle, std::uint32_t segments, float children)
{
    BranchLevel l;
    l.bend = Line(0, 1, 10);
    l.straightenStrength = Flat(0.3f);
    l.wind = Flat(0.4f);
    l.windAlong = Line(0, 1);
    l.length = Flat(length);
    l.radius = Flat(radius);
    l.radiusAlong = Line(1, 0);
    l.startAngle = Flat(startAngle);
    l.straighten = Flat(0.6f);
    l.sides = 5;
    l.segments = segments;
    l.children = children;
    l.childrenTo = 1;
    l.repeatAcross = l.repeatAlong = 1;
    return l;
}

LeafKind Kind(float width, float height)
{
    LeafKind k;
    k.colour = {1, 1, 1};
    k.middle = {0.25f, 0.4f, 0};
    k.relativeSize = {width, height, 0};
    return k;
}

// 1000 units large, with a trunk of 500, 15 branches, and 5 smaller ones with leaves on each of those.
TreeFile Made()
{
    TreeFile f;
    f.general.size = 100;
    f.general.levels = {Level(0.5f, 0.02f, -90, 10, 30), Level(0.2f, 0.01f, 60, 4, 25),
                        Level(0.08f, 0.004f, 45, 3, 150), Level(0.03f, 0, 90, 1, 0)};
    f.general.levels[0].childrenFrom = 0.3f;
    f.levels15000.resize(4);
    f.levels16000.resize(4);
    for (Level16000& l : f.levels16000)
        l.ringPower = 1;
    f.leaves.kinds = {Kind(0.1f, 0.05f), Kind(0.06f, 0.08f)};
    f.leaves.spacing = 0.3f;
    f.leaves.spacingWithin = 2;
    f.leaves.darkened = 1;
    f.leaves.dimming = 0.6f;
    f.section9000.branchLevels = 2;
    f.section9000.leafLevels = 3;
    f.section9000.fineBranches = 0.6f;
    f.section9000.coarseBranches = 0.1f;
    f.section9000.leafGrowth = 0.25f;
    f.section9000.fade = 0.05f;
    f.ending = Ending{0.5f, 0.75f, 0};
    return f;
}

Tree Grown(const TreeFile& file, std::uint32_t seed, const GrowSettings& settings = {})
{
    std::string error;
    const std::optional<Tree> tree = GrowTree(file, seed, settings, error);
    CHECK_EQ(error, std::string());
    return tree.value_or(Tree{});
}

// Goes over all numbers of a file in the order of the format, and changes one of them.
class Changer
{
public:
    Changer(int which, int how) : m_which(which), m_how(how) {}

    template <class M> void Value(std::uint32_t, const char*, M& member) { Change(member); }
    void Marker(std::uint32_t) {}
    template <class S> void Section(std::uint32_t, std::uint32_t, const char*, S& s) { Fields(*this, s); }
    template <class S> void Optional(std::uint32_t, std::uint32_t, const char*, std::optional<S>& s) { Tail(s); }
    template <class S> void OptionalTail(const char*, std::optional<S>& s) { Tail(s); }
    template <class S> void List(std::uint32_t, std::uint32_t, std::uint32_t, const char*, std::vector<S>& list)
    {
        for (S& s : list)
            Fields(*this, s);
    }
    template <class S> void PerLevel(std::uint32_t, const char*, std::vector<S>& list, std::size_t)
    {
        for (S& s : list)
            Fields(*this, s);
    }
    template <class M> void Maybe(std::uint32_t, const char*, std::optional<M>&) {}
    template <class S, class K> void Values(std::uint32_t, const char*, std::vector<S>& list, std::vector<K>&, K)
    {
        for (S& s : list)
            Change(s);
    }

    int Seen() const { return m_seen; }

private:
    template <class S> void Tail(std::optional<S>& s)
    {
        if (s)
            Fields(*this, *s);
    }
    void Change(std::string&) {}
    void Change(Box& b)
    {
        Change(b.position);
        Change(b.size);
    }
    void Change(std::uint8_t& v)
    {
        if (m_seen++ == m_which)
            v = m_how % 2 ? 255 : 0;
    }
    void Change(std::uint32_t& v)
    {
        constexpr std::uint32_t MOST = 0xffffffffu;
        constexpr std::uint32_t values[] = {0, MOST, MOST / 2, MOST / 2 + 1, 65535, 100000};
        if (m_seen++ == m_which)
            v = values[m_how];
    }
    void Change(float& v)
    {
        constexpr float MOST = std::numeric_limits<float>::max();
        constexpr float values[] = {0, MOST, -MOST, std::numeric_limits<float>::denorm_min(), 4294967296.f, -1};
        if (m_seen++ == m_which)
            v = values[m_how];
    }
    void Change(Vec3& v)
    {
        Change(v.x);
        Change(v.y);
        Change(v.z);
    }
    void Change(Curve& c)
    {
        Change(c.low);
        Change(c.high);
        Change(c.variation);
        for (CurvePoint& p : c.points)
            for (float* v : {&p.x, &p.y, &p.directionX, &p.directionY, &p.weight})
                Change(*v);
    }
    void Change(TextureCorners& t)
    {
        for (float& v : t.uv)
            Change(v);
    }
    void Change(std::vector<TextureCorners>& list)
    {
        for (TextureCorners& t : list)
            Change(t);
    }
    void Change(Surface& s)
    {
        for (float& v : s.values)
            Change(v);
    }
    void Change(Ball& b)
    {
        Change(b.centre);
        Change(b.radius);
    }
    void Change(Cylinder& c)
    {
        Change(c.position);
        Change(c.radius);
        Change(c.height);
    }

    int m_which, m_how, m_seen = 0;
};

// Is all that a tree is drawn from a number of a reasonable size?
bool Sound(const Tree& t)
{
    bool good = t.leaves.size() <= 20000;
    const auto small = [&](const Vec3& v, float most)
    { good = good && std::fabs(v.x) <= most && std::fabs(v.y) <= most && std::fabs(v.z) <= most; };
    for (const Mesh& m : t.branchLevels)
    {
        good = good && m.points.size() <= 100000;
        for (const MeshPoint& p : m.points)
        {
            small(p.position, 3e9f);
            small(p.normal, 1.01f);
            good = good && p.shade >= 0 && p.shade <= 1;
        }
    }
    for (const Leaf& l : t.leaves)
    {
        small(l.centre, 1e9f);
        small(l.normal, 1.01f);
        good = good && l.card < t.cards.size() && l.shade >= 0 && l.shade <= 1;
    }
    return good;
}

Growth Skeleton(const TreeFile& file, std::uint32_t seed)
{
    std::string error;
    return GrowBranches(file, *GrowTrunk(file, seed, error), Wind(file), error).value_or(Growth{});
}
} // namespace

TEST_CASE("tree: what comes out")
{
    const Tree t = Grown(Made(), 5);
    REQUIRE(t.branchLevels.size() == 2 && t.leafLevels.size() == 3 && t.cards.size() == 4);
    CHECK(t.leaves.size() > 100);
    CHECK_EQ(t.leafLevels[0].count, t.leaves.size());
    CHECK(Near(t.trunkHeight, 150, 1e-3) && Near(t.trunkWidth, 40, 1e-3));
    CHECK(t.height >= t.most.z && t.height < t.most.z + 60 && t.height > 450);
    CHECK(t.widthX > t.most.x - t.least.x && t.widthY > t.most.y - t.least.y);
    CHECK_EQ(t.rock, 0.5f);
    CHECK_EQ(t.rustle, 0.75f);
    for (const Mesh& m : t.branchLevels) // Every point is a corner of something, and no corner is outside the list.
    {
        std::vector<int> used(m.points.size());
        for (const std::uint32_t i : m.triangles)
            if (CHECK(i < used.size()))
                used[i] = 1;
        CHECK_EQ(std::count(used.begin(), used.end(), 1), static_cast<std::ptrdiff_t>(used.size()));
    }
    TreeFile f = Made();
    f.collision = CollisionShapes{{{{1, 2, 3}, 4, 5}}, {{{6, 7, 8}, 9}}, {{{1, 2, 3}, {4, 5, 6}}}, {}};
    const Tree with = Grown(f, 5);
    REQUIRE(with.crown.cylinders.size() == 1 && with.crown.balls.size() == 1);
    CHECK_EQ(with.crown.cylinders[0].height, 50.f);
    CHECK_EQ(with.crown.balls[0].centre.z, 80.f);
}

TEST_CASE("tree: twigs draw on in the row of their branch, and leaves keep their distance")
{
    const TreeFile f = Made();
    const Growth g = Skeleton(f, 5);
    REQUIRE(!g.leaves.empty());
    bool apart = true;
    for (std::size_t i = 0; i < g.leaves.size(); ++i)
    {
        // The longer side of the new leaf's own card, 0.3 times.
        const double distance = g.leaves[i].card / 2 == 0 ? 30 : 24;
        for (std::size_t j = 0; j < i; ++j)
        {
            const Place d = g.leaves[i].centre - g.leaves[j].centre;
            apart = apart && std::fmax(std::fmax(std::fabs(d.x), std::fabs(d.y)), std::fabs(d.z)) > distance - 1e-3;
        }
    }
    CHECK(apart);

    // The first leaf of all: nothing is in its way. A branch of 3 pieces has drawn 28 numbers before it.
    const LeafPlace& leaf = g.leaves.front();
    const Stem& branch = g.branches[leaf.branch];
    CHECK_EQ(branch.level, 2u);
    Random random(branch.seed);
    for (int i = 0; i < 28; ++i)
        random.Next();
    CHECK(Near(leaf.onBranch, random.Next(), 1e-9));
    random.Next();
    random.Next();
    const float pick = static_cast<float>(random.Next()) * 1e6f;
    CHECK_EQ(leaf.card, static_cast<std::uint32_t>(pick) % 4);
    // Its twig is 30 long and stands at 60 degrees to the branch.
    std::size_t low = 0;
    while (low + 2 < branch.rings.size() && branch.rings[low + 1].along <= leaf.onBranch)
        ++low;
    const Ring &a = branch.rings[low], &b = branch.rings[low + 1];
    const Place foot = a.centre + (b.centre - a.centre) * ((leaf.onBranch - a.along) / (b.along - a.along));
    const Place twig = leaf.centre - foot;
    CHECK(Near(std::sqrt(Dot(twig, twig)), 30, 1e-3));
    CHECK(Near(Dot(twig, a.forward), 15, 1e-3));
}

TEST_CASE("tree: spacing within one branch, blossoms and twigs that vary")
{
    TreeFile f = Made();
    const std::size_t whole = Skeleton(f, 5).leaves.size();
    f.leaves.spacingWithin = 1;
    CHECK(Skeleton(f, 5).leaves.size() > whole);

    f = Made();
    f.leaves.kinds[1].blossom = 1;
    f.leaves.blossomsFrom = 0.5f;
    f.leaves.blossomChance = 1;
    int blossoms = 0, wrong = 0;
    const Growth g = Skeleton(f, 5);
    for (const LeafPlace& l : g.leaves)
    {
        const bool far = g.branches[l.branch].onParent >= 0.5;
        blossoms += l.card / 2 == 1;
        wrong += (l.card / 2 == 1) != far;
    }
    CHECK(blossoms > 10);
    CHECK_EQ(wrong, 0);
    f.leaves.kinds[0].blossom = 1; // Nothing but blossoms: then they grow everywhere.
    CHECK(!Skeleton(f, 5).leaves.empty());

    f = Made();
    f.general.levels[3].length.variation = 0.01f;
    const Place a = Skeleton(f, 5).leaves.front().centre, b = Skeleton(Made(), 5).leaves.front().centre;
    CHECK(std::fabs(a.x - b.x) + std::fabs(a.y - b.y) + std::fabs(a.z - b.z) > 0.01);
}

TEST_CASE("tree: cards, plain and mirrored")
{
    TreeFile f = Made();
    f.texturePlaces.leaves.resize(1);
    f.texturePlaces.leaves[0].uv = {1, 0.75f, 0.5f, 0.75f, 0.5f, 0.25f, 1, 0.25f};
    const Tree t = Grown(f, 5);
    REQUIRE(t.cards.size() == 4);
    const LeafCard &plain = t.cards[0], &mirrored = t.cards[1];
    CHECK(Near(plain.left, -75, 1e-3) && Near(plain.right, 25, 1e-3));
    CHECK(Near(plain.bottom, -20, 1e-3) && Near(plain.top, 30, 1e-3));
    CHECK(Near(mirrored.left, -25, 1e-3) && Near(mirrored.right, 75, 1e-3));
    CHECK_EQ(mirrored.kind, 0u);
    // Right top: in the file 0.75 from below, so 0.25 from the top.
    CHECK(Near(plain.picture.uv[0], 0.5, 1e-6) && Near(plain.picture.uv[1], 0.25, 1e-6));
    CHECK(Near(mirrored.picture.uv[0], 1, 1e-6) && Near(mirrored.picture.uv[1], 0.25, 1e-6));
    // The middle is a quarter of the way from the left of the picture and 0.4 from below. It stands on the twig, at 0.
    for (const LeafCard& card : {plain, mirrored})
    {
        const std::array<float, 8>& uv = card.picture.uv; // Right top, left top, left bottom, right bottom.
        const float across = -card.left / (card.right - card.left), up = -card.bottom / (card.top - card.bottom);
        CHECK(Near(uv[2] + (uv[0] - uv[2]) * across, 0.5 + 0.25 * 0.5, 1e-6));
        CHECK(Near(uv[5] + (uv[3] - uv[5]) * up, 0.75 - 0.4 * 0.5, 1e-6));
    }
    CHECK(Near(plain.picture.uv[5], 0.75, 1e-6));
    CHECK_EQ(t.cards[2].picture.uv[1], 0.f); // The file has no place for the second kind: the whole picture.
}

TEST_CASE("tree: a coarser level is a part of the same leaves, spread over the whole crown")
{
    const Tree t = Grown(Made(), 5);
    REQUIRE(t.leafLevels.size() == 3);
    for (std::size_t i = 1; i < 3; ++i)
    {
        const double part = double{t.leafLevels[i].count * 1.0} / t.leafLevels[i - 1].count;
        CHECK(part > 0.55 && part < 0.7);
        CHECK(Near(t.leafLevels[i].cardScale, 1 + 0.25 * static_cast<double>(i), 1e-6));
        // In each quarter of the crown about as many are left.
        int before[4] = {}, after[4] = {};
        for (std::size_t k = 0; k < t.leaves.size(); ++k)
        {
            const int quarter = (t.leaves[k].centre.x > 0) + 2 * (t.leaves[k].centre.y > 0);
            before[quarter] += k < t.leafLevels[i - 1].count;
            after[quarter] += k < t.leafLevels[i].count;
        }
        for (int q = 0; q < 4; ++q)
            CHECK(after[q] > 0.4 * before[q] && after[q] < 0.85 * before[q]);
    }
    // The coarse branches are a part of the fine ones as well.
    CHECK(t.branchLevels[1].points.size() < t.branchLevels[0].points.size());
    CHECK(!t.branchLevels[1].points.empty());
    TreeFile f = Made();
    f.section9000.fineBranches = 1;
    const Tree all = Grown(f, 5);
    CHECK_EQ(all.branchLevels[0].points.size(), std::size_t{11 * 6 + 15 * 5 * 6 + 15 * 5 * 4 * 6});
    f.section9000.coarseBranches = 0;
    CHECK(Grown(f, 5).branchLevels[1].points.empty());
}

TEST_CASE("tree: what to show at each distance")
{
    const Tree t = Grown(Made(), 5); // 2 levels of branches, 3 of leaves, fading over 0.05 to both sides.
    Showing s = LevelsAt(t, 1);
    CHECK(s.branchLevel == 0 && s.leafLevel == 0 && s.leaves == 1 && s.nextLeaves == 0 && s.picture == 0);
    CHECK_EQ(LevelsAt(t, 0.51f).branchLevel, 0u);
    CHECK_EQ(LevelsAt(t, 0.49f).branchLevel, 1u);
    s = LevelsAt(t, 0.75f); // Halfway from the first leaves to the second.
    CHECK(s.leafLevel == 0 && s.nextLeafLevel == 1 && Near(s.leaves, 1, 1e-3) && Near(s.nextLeaves, 1, 1e-3));
    s = LevelsAt(t, 0.6f);
    CHECK(s.picture == 0 && Near(s.leaves + s.nextLeaves, 1, 1e-3));
    s = LevelsAt(t, 0);
    CHECK(s.picture == 1 && s.leaves == 0 && s.branches == 0 && s.branchLevel == 1);
    CHECK(LevelsAt(t, std::numeric_limits<float>::quiet_NaN()).picture == 1);
    CHECK(LevelsAt(Tree{}, 0.5f).branchLevel == 0);
    // Nothing jumps, and the crown is never thin in between.
    bool smooth = true;
    float before[3] = {1, 0, 0};
    float pictureBefore = 0;
    for (int i = 1000; i >= 0; --i)
    {
        s = LevelsAt(t, static_cast<float>(i) / 1000);
        float now[3] = {};
        now[s.leafLevel] = s.leaves;
        if (s.nextLeafLevel != s.leafLevel)
            now[s.nextLeafLevel] = s.nextLeaves;
        for (int k = 0; k < 3; ++k)
            smooth = smooth && std::fabs(now[k] - before[k]) < 0.03f;
        smooth = smooth && std::fabs(s.picture - pictureBefore) < 0.03f;
        smooth = smooth && std::fmax(std::fmax(now[0], now[1]), std::fmax(now[2], s.picture)) > 0.99f;
        std::copy(now, now + 3, before);
        pictureBefore = s.picture;
    }
    CHECK(smooth);
}

TEST_CASE("tree: the wind runs on from the trunk into branches and leaves")
{
    for (const std::uint8_t move : {std::uint8_t{0}, std::uint8_t{1}})
        for (const std::uint32_t from : {0u, 1u})
        {
            TreeFile f = Made();
            f.ending->branchesMove = move;
            f.section11000.windLevel = from;
            std::string error;
            const std::optional<Trunk> trunk = GrowTrunk(f, 6, error);
            const Wind wind(f);
            const Growth g = GrowBranches(f, *trunk, wind, error).value_or(Growth{});
            REQUIRE(!g.branches.empty());
            bool good = true;
            double most = 0;
            for (const Stem& b : g.branches)
            {
                const Stem& parent = b.parent == Stem::NONE ? trunk->stem : g.branches[b.parent];
                good = good && Near(wind.At(b, 0), wind.At(parent, b.onParent), 1e-9);
                good = good && (b.level == from ? b.windGroup == b.seed % 4 : b.windGroup == parent.windGroup);
                most = std::fmax(most, wind.At(b, 1));
                if (move == 0 && b.level > from)
                    good = good && wind.At(b, 1) == wind.At(b, 0);
            }
            CHECK(good);
            CHECK(most > 0.1 && most <= 1);
            CHECK_EQ(wind.At(trunk->stem, 1) > 0, from == 0);
            const Tree t = Grown(f, 6);
            for (const Leaf& l : t.leaves)
                good = good && l.windWeight >= 0 && l.windWeight <= 1 && l.windGroup < 4;
            CHECK(good);
        }
}

TEST_CASE("tree: a leaf is darker the more of the way out is left, and lit from where a branch starts")
{
    TreeFile f = Made();
    f.general.levels[1].childrenFrom = 0.2f;
    f.general.levels[1].childrenTo = 0.8f;
    std::string error;
    const std::optional<Trunk> trunk = GrowTrunk(f, 5, error);
    REQUIRE(trunk);
    const Growth g = Skeleton(f, 5);
    // What is left between the first and the last place where something can grow.
    const auto left = [&f](std::size_t level, double along)
    {
        const BranchLevel& l = f.general.levels[level];
        return 1 - (along - l.childrenFrom) / (double{l.childrenTo} - l.childrenFrom);
    };
    for (const std::uint32_t up : {0u, 1u, 2u, 1000000u})
    {
        f.leaves.lightFrom = up;
        const Tree t = Grown(f, 5, {0.5f, 0.8f});
        REQUIRE(t.leaves.size() == g.leaves.size());
        int found = 0;
        bool good = true;
        for (const LeafPlace& l : g.leaves)
        {
            const Stem& own = g.branches[l.branch];
            REQUIRE(own.parent != Stem::NONE);
            const Stem& parent = g.branches[own.parent];
            const double inside = left(2, l.onBranch) * left(1, own.onParent) * left(0, parent.onParent);
            const double shade = 1 - 0.8 * (1 - (1 - inside) * (1 - inside) * (1 - inside));
            const Place from = (up == 0 ? own : up == 1 ? parent : trunk->stem).rings.front().centre;
            const Place away = l.centre - from;
            const double length = std::sqrt(Dot(away, away));
            for (const Leaf& leaf : t.leaves)
            {
                if (leaf.centre.x != static_cast<float>(l.centre.x) || leaf.centre.z != static_cast<float>(l.centre.z))
                    continue;
                ++found;
                good = good && Near(leaf.shade, shade, 1e-5) && Near(leaf.normal.x, away.x / length, 1e-5) &&
                       Near(leaf.normal.y, away.y / length, 1e-5) && Near(leaf.normal.z, away.z / length, 1e-5);
                break;
            }
        }
        CHECK(good);
        CHECK_EQ(static_cast<std::size_t>(found), g.leaves.size());
    }
}

TEST_CASE("tree: light with any dimming, and a little different for each leaf")
{
    const auto shades = [](const Tree& t)
    {
        std::vector<float> list;
        for (const Leaf& l : t.leaves)
            list.push_back(l.shade);
        std::sort(list.begin(), list.end());
        return list;
    };
    // Depth: some leaves much darker than most, and the tips in full light.
    const std::vector<float> made = shades(Grown(Made(), 5, {0.5f, 0.8f}));
    REQUIRE(made.size() > 100);
    CHECK(made[made.size() / 10] < 0.75f);
    CHECK(made[made.size() / 2] > 0.8f);
    CHECK(made.back() > 0.99f);

    CHECK(shades(Grown(Made(), 5, {0, 0})).front() == 1.f);
    TreeFile f = Made();
    f.leaves.darkened = 0;
    CHECK(shades(Grown(f, 5, {0.5f, 0.8f})).front() == 1.f);
    CHECK(shades(Grown(Made(), 5, {-1, 1})).front() < 0.2f);
    CHECK(shades(Grown(Made(), 5, {-1, 2})).front() >= 0.4f); // No dimming that can be: that of the file.

    f = Made();
    f.leaves.kinds[0].lightVariation = f.leaves.kinds[1].lightVariation = 0.3f;
    const Tree varied = Grown(f, 5, {0.5f, 0.8f}), plain = Grown(Made(), 5, {0.5f, 0.8f});
    REQUIRE(varied.leaves.size() == plain.leaves.size());
    bool good = true;
    int lighter = 0, darker = 0;
    for (std::size_t i = 0; i < plain.leaves.size(); ++i)
    {
        const Leaf &a = plain.leaves[i], &b = varied.leaves[i];
        good = good && b.shade <= 1 && b.shade >= a.shade * 0.699f && b.shade <= a.shade * 1.301f;
        good = good && Near(std::hypot(std::hypot(b.normal.x, b.normal.y), b.normal.z), 1, 1e-5);
        // At most 0.3 to each of two sides.
        good = good && a.normal.x * b.normal.x + a.normal.y * b.normal.y + a.normal.z * b.normal.z > 0.91f;
        lighter += b.shade > a.shade;
        darker += b.shade < a.shade;
    }
    CHECK(good);
    CHECK(lighter > 20 && darker > 20);
}

TEST_CASE("tree: the bare trunk is in full light above its lowest ring, and the bark is darkest where the crown begins")
{
    TreeFile f = Made();
    f.general.levels[0].childrenTo = 0.9f;
    f.general.levels[1].childrenFrom = 0.2f;
    f.general.levels[1].childrenTo = 0.8f;
    f.section9000.fineBranches = 1; // All branches are drawn.
    std::string error;
    const std::optional<Trunk> trunk = GrowTrunk(f, 5, error);
    REQUIRE(trunk);
    const Growth g = Skeleton(f, 5);
    std::vector<const Stem*> stems{&trunk->stem};
    for (const Stem& s : g.branches)
        stems.push_back(&s);
    const auto up = [&f](std::size_t level, double along)
    {
        const BranchLevel& l = f.general.levels[level];
        return (along - l.childrenFrom) / (double{l.childrenTo} - l.childrenFrom);
    };
    const Mesh mesh = Grown(f, 5, {0.6f, 0.8f}).branchLevels[0];
    std::array<int, 3> seen{};
    bool good = true;
    for (const Stem* stem : stems)
    {
        double start = 0;
        if (stem->level > 0)
        {
            const Stem* on = stem->level == 1 ? stem : &g.branches[stem->parent];
            start = 1 - std::pow(up(0, on->onParent), 2);
            if (on != stem)
                start *= 1 - up(1, stem->onParent);
        }
        // Where this one is in the mesh: a row of points around each ring.
        const std::size_t across = 6;
        std::size_t first = 0;
        const auto isAt = [&](std::size_t point, const Ring& r)
        {
            Place sum;
            for (std::size_t k = 0; k < across - 1; ++k)
            {
                const Vec3& p = mesh.points[point + k].position;
                sum = sum + Place{p.x, p.y, p.z};
            }
            const Place away = sum * 0.2 - r.centre;
            return Dot(away, away) < 1e-4;
        };
        while (first + stem->rings.size() * across <= mesh.points.size() &&
               !(isAt(first, stem->rings.front()) && isAt(first + across, stem->rings[1])))
            first += across;
        REQUIRE(first + stem->rings.size() * across <= mesh.points.size());
        ++seen[stem->level];
        for (std::size_t i = 0; i < stem->rings.size(); ++i)
        {
            const double along = stem->rings[i].along;
            double dark = start * (1 - along);
            if (stem->level == 0)
                dark = i == 0 ? 1 : along < 0.3f ? 0 : 1 - std::pow(std::fmin(up(0, along), 1), 2);
            for (std::size_t k = 0; k < across; ++k)
                good = good && Near(mesh.points[first + i * across + k].shade, 1 - 0.6 * dark, 1e-5);
        }
    }
    CHECK(good);
    CHECK(seen[0] == 1 && seen[1] > 10 && seen[2] > 50);

    // In a bush, which branches from the ground on, the foot is the darkest place.
    f.general.levels[0].childrenFrom = 0;
    const Tree bush = Grown(f, 5, {0.6f, 0.8f});
    for (const MeshPoint& p : bush.branchLevels[0].points)
        if (std::fabs(p.position.z) < 1e-3f && std::hypot(p.position.x, p.position.y) < 30)
            CHECK(Near(p.shade, 0.4, 1e-5));

    // Without a dimming nothing is dark. A crown that ends below where it begins is none.
    f.general.levels[0].childrenFrom = 0.9f;
    f.general.levels[0].childrenTo = 0.2f;
    for (const float dimming : {-1.f, 0.f, 1.f})
    {
        const Tree t = Grown(f, 5, {dimming, 0.8f});
        for (const MeshPoint& p : t.branchLevels[0].points)
            good = good && p.shade >= 0 && p.shade <= 1 && (dimming > 0 || p.shade == 1);
    }
    CHECK(good);
}

TEST_CASE("tree: the same bits everywhere")
{
    TreeFile f = Made();
    f.general.sizeVariation = 10;
    for (BranchLevel& l : f.general.levels)
    {
        l.length.variation = 0.01f;
        l.startAngle.variation = 6;
    }
    f.leaves.kinds[0].lightVariation = 0.3f;
    // A sum over all bits of all numbers. What our code gave when it fitted all measurements.
    const auto sum = [](const Tree& t)
    {
        std::uint64_t h = 1469598103934665603u;
        const auto add = [&](float v)
        {
            // Exact, and the same for 0 and -0.
            h = (h ^ static_cast<std::uint64_t>(static_cast<std::int64_t>(std::ldexp(double{v}, 24)))) * 1099511628211u;
        };
        for (const Mesh& m : t.branchLevels)
            for (const MeshPoint& p : m.points)
                for (const float v :
                     {p.position.x, p.position.y, p.position.z, p.normal.x, p.shade, p.windWeight, p.along})
                    add(v);
        for (const Leaf& l : t.leaves)
            for (const float v : {l.centre.x, l.centre.y, l.centre.z, l.normal.x, l.normal.z, l.shade, l.windWeight})
                add(v);
        add(static_cast<float>(t.leaves.size()));
        return h;
    };
    CHECK_EQ(sum(Grown(f, 4242)), 18017907802228264021ull);
    CHECK_EQ(sum(Grown(f, 4242)), sum(Grown(f, 4242)));
}

TEST_CASE("extremes: every number of a file with its most extreme values")
{
    // A trunk, one level of branches with leaves, and the twigs: that is all the code there is, in less time.
    TreeFile whole = Made();
    whole.general.levels.erase(whole.general.levels.begin() + 1);
    whole.general.levels[0].children = 8;
    whole.levels15000.pop_back();
    whole.levels16000.pop_back();
    whole.collision = CollisionShapes{{{{1, 2, 3}, 4, 5}}, {{{6, 7, 8}, 9}}, {{{1, 2, 3}, {4, 5, 6}}}, {}};
    whole.texturePlaces.leaves.resize(2);
    whole.levels16000[0].bulges = 3;
    Changer count(-1, 0);
    Fields(count, whole);
    CHECK(count.Seen() > 500);
    int trees = 0, unsound = 0, silent = 0;
    for (int which = 0; which < count.Seen(); ++which)
        for (int how = 0; how < 6; ++how)
        {
            TreeFile f = whole;
            Changer change(which, how);
            Fields(change, f);
            std::string error;
            const std::optional<Tree> t = GrowTree(f, 7, {0.5f, 0.5f}, error);
            silent += t.has_value() != error.empty();
            trees += t.has_value();
            if (t && !Sound(*t))
            {
                ++unsound;
                std::printf("number %d, value %d\n", which, how);
            }
        }
    CHECK_EQ(silent, 0);
    CHECK_EQ(unsound, 0);
    CHECK(trees > 2500);
}

TEST_CASE("tree: leaves that crowd together do not take for ever")
{
    TreeFile f = Made();
    f.leaves.kinds[0].relativeSize = {1000, 1000, 0}; // The large one makes the search coarse for the small one.
    f.leaves.kinds[1].relativeSize = {0.004f, 0.004f, 0};
    f.leaves.spacing = 1;
    f.general.levels[2].children = 1e5f;
    std::string error;
    CHECK(!GrowTree(f, 1, {}, error) && !error.empty());
}

TEST_CASE("tree: strange values give a tree or an error, never more")
{
    const float values[] = {0, -1, 1e-30f, 1e6f, -1e6f, 1e30f, -1e30f, 0.5f, 3};
    const std::uint32_t counts[] = {0, 1, 2, 100, 100000, 4000000000u};
    Random random(99);
    const auto pick = [&](const auto& from)
    { return from[static_cast<std::size_t>(random.Next() * static_cast<double>(std::size(from)))]; };
    int trees = 0, errors = 0;
    for (int i = 0; i < 400; ++i)
    {
        TreeFile f = Made();
        for (int n = 0; n < 1 + i % 3; ++n)
        {
            BranchLevel& l = f.general.levels[static_cast<std::size_t>(random.Next() * 4)];
            Section9000& d = f.section9000;
            LeafKind& k = f.leaves.kinds[static_cast<std::size_t>(random.Next() * 2)];
            Curve* curves[] = {&l.bend,       &l.length, &l.radius,    &l.radiusAlong,       &l.startAngle,
                               &l.straighten, &l.wind,   &l.windAlong, &l.straightenStrength};
            Curve& c = *pick(curves);
            float* numbers[] = {&c.low,
                                &c.high,
                                &c.variation,
                                &c.points[0].x,
                                &c.points[1].y,
                                &c.points[0].weight,
                                &l.children,
                                &l.childrenFrom,
                                &l.childrenTo,
                                &l.repeatAlong,
                                &f.general.size,
                                &f.general.sizeVariation,
                                &f.leaves.spacing,
                                &k.relativeSize.x,
                                &k.relativeSize.y,
                                &k.lightVariation,
                                &d.fineBranches,
                                &d.coarseBranches,
                                &d.fade,
                                &d.leafGrowth,
                                &d.fewerLeaves,
                                &f.levels16000[0].ringPower,
                                &f.leaves.blossomsFrom};
            std::uint32_t* whole[] = {&l.sides,
                                      &l.segments,
                                      &d.branchLevels,
                                      &d.leafLevels,
                                      &f.levels16000[0].bulges,
                                      &f.section11000.windLevel,
                                      &f.leaves.spacingWithin};
            if (random.Next() < 0.75)
                *pick(numbers) = pick(values);
            else
                *pick(whole) = pick(counts);
        }
        std::string error;
        const std::optional<Tree> t = GrowTree(f, static_cast<std::uint32_t>(i), {}, error);
        CHECK_EQ(t.has_value(), error.empty());
        (t ? trees : errors)++;
        if (t)
            LevelsAt(*t, 0.3f);
    }
    CHECK(trees > 100 && errors > 20);
    std::string error;
    CHECK(!GrowTree(TreeFile{}, 1, {}, error));
}
