// The first level of branches, on made-up files. What the rules rest on is in trees/GROWING.md.
#include "Branches.h"
#include "Check.h"
#include "Exact.h"
#include "Random.h"

#include <cmath>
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

BranchLevel Level(float length, float radius, float startAngle, std::uint32_t segments)
{
    BranchLevel l;
    l.bend = Flat(1);
    l.straightenStrength = Flat(0);
    l.wind = Flat(0.5f);
    l.length = Flat(length);
    l.radius = Flat(radius);
    l.radiusAlong = Flat(1);
    l.startAngle = Flat(startAngle);
    l.straighten = Flat(0.5f);
    l.sides = 4;
    l.segments = segments;
    l.childrenTo = 1;
    return l;
}

// An upright trunk of 500 units, 20 wide, in a tree of size 1000, with 10 straight branches of 100 units.
TreeFile Made()
{
    TreeFile f;
    f.general.size = 100;
    f.general.levels = {Level(0.5f, 0.01f, -90, 10), Level(0.1f, 0.002f, 60, 4), Level(0, 0, 90, 1)};
    f.general.levels[0].children = 20;
    f.general.levels[0].childrenFrom = 0.2f;
    f.general.levels[0].childrenTo = 0.8f;
    f.levels16000.resize(3);
    for (Level16000& l : f.levels16000)
        l.ringPower = 1;
    return f;
}

std::vector<Stem> Grown(const TreeFile& file, std::uint32_t seed)
{
    std::string error;
    const std::optional<Trunk> trunk = GrowTrunk(file, seed, error);
    CHECK(trunk.has_value());
    if (!trunk)
        return {};
    const std::optional<Growth> growth = GrowBranches(file, *trunk, Wind(file), error);
    CHECK_EQ(error, std::string());
    return growth ? growth->branches : std::vector<Stem>{};
}

double AngleBetween(const Place& a, const Place& b)
{
    const double x = a.y * b.z - a.z * b.y, y = a.z * b.x - a.x * b.z, z = a.x * b.y - a.y * b.x;
    return AngleOf(std::sqrt(x * x + y * y + z * z), a.x * b.x + a.y * b.y + a.z * b.z) * 180 / PI;
}
} // namespace

TEST_CASE("branches: how many there are")
{
    TreeFile f = Made();
    CHECK_EQ(Grown(f, 5).size(), std::size_t{10}); // 20 for a trunk as long as the tree is large; this one is half.
    f.general.levels[0].children = 100;
    f.general.levels[0].length = Flat(0.7f); // As a float a little less than 0.7, and still 70.
    CHECK_EQ(Grown(f, 5).size(), std::size_t{70});
    f.general.levels[0].children = 1.4f;
    CHECK(Grown(f, 5).empty());
    f.general.levels[0].children = -5;
    CHECK(Grown(f, 5).empty());
    f = Made();
    f.general.levels.pop_back(); // The last level is no level of branches.
    CHECK(Grown(f, 5).empty());
}

TEST_CASE("branches: each has a seed of its own, which gives its place first")
{
    const std::vector<Stem> branches = Grown(Made(), 1000);
    REQUIRE(branches.size() == 10);
    for (std::uint32_t i = 0; i < 10; ++i)
    {
        const Stem& b = branches[i];
        CHECK_EQ(b.seed, 1003 + 3 * i);
        const double number = Random(b.seed).Next();
        const double between = i == 0 ? 0.85 + 0.1 * number : number;
        CHECK(Near(b.onParent, 0.2 + 0.6 * between, 1e-6));
        CHECK(Near(b.rings.front().centre.z, 500 * b.onParent, 1e-3));
        CHECK(Near(b.length, 100, 1e-4));
        CHECK(Near(b.rings.front().radius, 2, 1e-5));
        CHECK_EQ(b.rings.size(), std::size_t{5});
    }
}

TEST_CASE("branches: curves are read by the place between the first and the last possible one")
{
    TreeFile f = Made();
    f.general.levels[1].length = Line(0, 1);
    for (const Stem& b : Grown(f, 77))
        CHECK(Near(b.length, 1000 * (b.onParent - 0.2) / 0.6, 2.1)); // A line in a table is off by 1 in 500.
}

TEST_CASE("branches: they lean away from the trunk, in the direction of the third number")
{
    TreeFile f = Made();
    const BranchLevel upright = f.general.levels[0];
    for (const float lean : {-90.f, -60.f}) // The trunk upright, and leaning by 30 degrees.
    {
        f.general.levels[0] = upright;
        f.general.levels[0].startAngle = Flat(lean);
        std::string error;
        const std::optional<Trunk> trunk = GrowTrunk(f, 9, error);
        REQUIRE(trunk);
        const Ring& ring = trunk->stem.rings.front();
        for (const Stem& b : Grown(f, 9))
        {
            const Place& d = b.rings.front().forward;
            CHECK(Near(AngleBetween(d, ring.forward), 60, 1e-4));
            Random random(b.seed);
            random.Next();
            random.Next();
            const double angle = AngleOf(d.x * ring.side.x + d.y * ring.side.y + d.z * ring.side.z,
                                         d.x * ring.front.x + d.y * ring.front.y + d.z * ring.front.z);
            CHECK(Near(std::cos(angle - 2 * PI * (random.Next() - 0.5)), 1, 1e-10));
        }
    }
}

TEST_CASE("branches: never thicker than 0.85 of the trunk where they start")
{
    TreeFile f = Made();
    f.general.levels[0].radiusAlong = Line(1, 0);
    f.general.levels[1].radius = Flat(0.02f);
    f.general.levels[1].radiusAlong = Flat(0.5f);
    for (const Stem& b : Grown(f, 21))
        CHECK(Near(b.rings.front().radius, 0.5 * 0.85 * 10 * (1 - b.onParent), 0.02));
}

TEST_CASE("branches: the same bits everywhere, with everything varying")
{
    TreeFile f = Made();
    f.general.sizeVariation = 10;
    f.levels16000[0].ringPower = 1.6f;
    f.levels16000[1].ringPower = 1.2f;
    for (BranchLevel& l : f.general.levels)
    {
        l.bend = Line(0.3f, 1, 25);
        l.bend.points[0].y = 0.3f;
        l.straightenStrength = Flat(0.8f, 0.3f);
        l.straighten = Line(0.4f, 0.9f);
        l.length.variation = 0.02f;
        l.startAngle.variation = 8;
        l.radiusAlong = Line(1, 0, 0.01f);
    }
    const std::vector<Stem> branches = Grown(f, 4242);
    REQUIRE(branches.size() == 9);
    const Place &first = branches[0].rings.back().centre, &last = branches[8].rings.back().centre;
    // What our code gave when it fitted all measurements; one random number more or less changes them.
    CHECK_EQ(first.x, -0x1.8f702fedbfa9cp+5);
    CHECK_EQ(first.y, 0x1.39ccbb1e7b9d4p+3);
    CHECK_EQ(first.z, 0x1.88a79a1039249p+8);
    CHECK_EQ(last.x, -0x1.080dfaa84c1cap+6);
    CHECK_EQ(last.y, 0x1.19b8471ee8218p+3);
    CHECK_EQ(last.z, 0x1.898121f75d4ccp+8);
    CHECK_EQ(branches[8].wind, 0x1p-1);
}

TEST_CASE("branches: what cannot be made is refused")
{
    std::string error;
    TreeFile f = Made();
    const std::optional<Trunk> trunk = GrowTrunk(f, 1, error);
    REQUIRE(trunk);
    CHECK(GrowBranches(f, Trunk{}, Wind(f), error)->branches.empty());
    f.general.levels[0].children = 1e30f;
    CHECK(!GrowBranches(f, *trunk, Wind(f), error) && !error.empty());
    f = Made();
    f.general.levels[1].segments = 0;
    CHECK(!GrowBranches(f, *trunk, Wind(f), error) && !error.empty());
    // The largest numbers: multiplied, some of these pairs are 0 again in 64 bits.
    for (const std::uint32_t segments : {100000u, 0x7fffffffu, 0x80000000u, 0xffffffffu})
        for (const std::uint32_t sides : {1u, 100000u, 0x7fffffffu, 0x80000000u, 0xffffffffu})
        {
            f.general.levels[1].segments = segments;
            f.general.levels[1].sides = sides;
            CHECK(!GrowBranches(f, *trunk, Wind(f), error) && !error.empty());
        }
    f = Made();
    f.levels16000[1].ringPower = std::numeric_limits<float>::quiet_NaN();
    CHECK(!GrowBranches(f, *trunk, Wind(f), error) && !error.empty());
    f = Made();
    f.general.levels[1].length = Flat(std::numeric_limits<float>::max());
    CHECK(!GrowBranches(f, *trunk, Wind(f), error) && !error.empty());
    f = Made();
    f.general.levels[0].childrenFrom = -1e30f; // They stay on the trunk.
    const std::optional<Growth> kept = GrowBranches(f, *trunk, Wind(f), error);
    REQUIRE(kept);
    for (const Stem& b : kept->branches)
        CHECK(b.onParent >= 0 && b.onParent <= 1);
}
