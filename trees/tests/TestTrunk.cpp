// The trunk, on made-up files. What the rules rest on is in trees/GROWING.md.
#include "Check.h"
#include "CurveTable.h"
#include "Exact.h"
#include "Random.h"
#include "septim/trees/Trunk.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <limits>

using namespace septim::trees;
using namespace septim::trees::detail;

namespace
{
constexpr double DEGREES = 180 / PI;

bool Near(double a, double b, double most) { return std::fabs(a - b) <= most; }

// The same value everywhere along the curve, at a height of 1, or a straight line from one to the other.
Curve Flat(float value, float variation = 0)
{
    return {value, value, variation, {{0, 1, 1, 0, 0.1f}, {1, 1, 1, 0, 0.1f}}};
}
Curve Line(float from, float to, float variation = 0)
{
    return {from, to, variation, {{0, 0, 0.70710678f, 0.70710678f, 0}, {1, 1, 0.70710678f, 0.70710678f, 0}}};
}

// An upright trunk of 10 * 100 * 0.5 = 500 units, 20 wide at the foot, in 10 rings and a top. Nothing varies.
TreeFile Upright()
{
    TreeFile f;
    f.general.size = 100;
    BranchLevel level;
    level.bend = Flat(1);
    level.straightenStrength = Flat(0);
    level.length = Flat(0.5f);
    level.radius = Flat(0.01f);
    level.radiusAlong = Flat(1);
    level.startAngle = Flat(-90);
    level.straighten = Flat(0.5f);
    level.sides = 6;
    level.segments = 10;
    f.general.levels.push_back(level);
    f.levels16000.resize(1);
    f.levels16000[0].ringPower = 1;
    return f;
}

Trunk Grown(const TreeFile& file, std::uint32_t seed)
{
    std::string error;
    const std::optional<Trunk> trunk = GrowTrunk(file, seed, error);
    CHECK_EQ(error, std::string());
    return trunk.value_or(Trunk{});
}

double FromUpright(const Place& v) { return AngleOf(std::hypot(v.x, v.y), v.z) * DEGREES; }
} // namespace

TEST_CASE("trunk: upright, without anything that varies")
{
    const Trunk t = Grown(Upright(), 7);
    CHECK(Near(t.length, 500, 1e-4));
    CHECK(Near(t.width, 20, 1e-4));
    REQUIRE(t.rings.size() == 11);
    for (std::size_t i = 0; i < t.rings.size(); ++i)
    {
        CHECK(Near(t.rings[i].centre.z, 50.0 * static_cast<double>(i), 1e-4));
        CHECK(Near(std::hypot(t.rings[i].centre.x, t.rings[i].centre.y), 0, 1e-4));
        CHECK(Near(t.rings[i].radius, 10, 1e-5));
    }
}

TEST_CASE("trunk: 200 seeds give the measured numbers")
{
    std::ifstream in(SEPTIM_RANDOM_BY_SEED);
    std::string line;
    REQUIRE(std::getline(in, line)); // The names of the columns.
    TreeFile varying = Upright(), sized = Upright();
    varying.general.levels[0].length.variation = 0.25f;
    varying.general.levels[0].radius.variation = 0.005f;
    sized.general.sizeVariation = 20;
    int rows = 0, good = 0;
    while (std::getline(in, line))
    {
        unsigned seed = 0;
        double size = 0, length = 0, width = 0, direction = 0;
        if (std::sscanf(line.c_str(), "%u,%lf,%lf,%lf,%lf", &seed, &size, &length, &width, &direction) != 5)
            continue;
        ++rows;
        const Trunk a = Grown(varying, seed), b = Grown(sized, seed);
        const Place& side = a.rings.front().side;
        good += Near((b.length - 400) / 200, size, 2e-6) && Near((a.length - 250) / 500, length, 1e-6) &&
                Near((a.width - 10) / 20, width, 1e-6) &&
                Near((AngleOf(-side.y, -side.x) + PI) / (2 * PI), direction, 1e-6);
    }
    CHECK_EQ(rows, 200);
    CHECK_EQ(good, 200);
}

TEST_CASE("trunk: rings closer together at the foot")
{
    TreeFile f = Upright();
    f.levels16000[0].ringPower = 2;
    const Trunk t = Grown(f, 7);
    REQUIRE(t.rings.size() == 11);
    CHECK(Near(t.rings[1].centre.z, 5, 1e-4));
    CHECK(Near(t.rings[5].centre.z, 125, 1e-4));
    CHECK(Near(t.rings[10].centre.z, 500, 1e-4));
}

TEST_CASE("trunk: the bend at the foot changes the two angles it starts with")
{
    TreeFile f = Upright();
    f.general.levels[0].bend = Flat(1, 10);
    f.general.levels[0].segments = 1;
    for (std::uint32_t seed = 2; seed < 30; ++seed)
    {
        Random random(seed);
        double n[9];
        for (double& number : n)
            number = random.Next();
        const TrunkRing r = Grown(f, seed).rings.front();
        CHECK(Near(FromUpright(r.along), std::fabs(10 * (2 * n[8] - 1)), 1e-5));
        const double around = AngleOf(r.side.y, r.side.x) - PI / 2; // `side` starts on the y axis and stays level.
        const double wanted = 2 * PI * n[1] + 10 / DEGREES * (2 * n[7] - 1);
        CHECK(Near(std::cos(around - wanted), 1, 1e-10));
    }
}

TEST_CASE("trunk: turning up, and less when it hangs")
{
    // One piece that starts at `lean` degrees from upright. Strength 0.5 and a curve of 1 make it turn by the angle to
    // the nearest upright times 1 less the whole angle over 180.
    for (const double lean : {5.0, 60.0, 89.0, 91.0, 120.0, 175.0})
    {
        TreeFile f = Upright();
        BranchLevel& level = f.general.levels[0];
        level.segments = 1;
        level.startAngle = Flat(static_cast<float>(lean - 90));
        level.straighten = Flat(1);
        level.straightenStrength = Flat(0.5f);
        const double left = lean - std::fmin(lean, 180 - lean) * (1 - lean / 180);
        CHECK(Near(FromUpright(Grown(f, 3).rings.front().along), left, 1e-4));
        level.straighten = Flat(0.5f); // Neither up nor down.
        CHECK(Near(FromUpright(Grown(f, 3).rings.front().along), lean, 1e-4));
    }
}

TEST_CASE("trunk: the strength varies once for the whole trunk")
{
    TreeFile f = Upright();
    BranchLevel& level = f.general.levels[0];
    level.startAngle = Flat(-60);
    level.straighten = Flat(0.75f);
    level.straightenStrength = Flat(0.3f, 0.2f);
    Random random(11);
    for (int i = 0; i < 3; ++i)
        random.Next();
    const double strength = 0.3 + 0.2 * random.NextAround();
    const Trunk t = Grown(f, 11);
    double lean = 30;
    for (std::size_t i = 0; i + 1 < t.rings.size(); ++i)
    {
        lean -= strength * lean * (1 - lean / 180);
        CHECK(Near(FromUpright(t.rings[i].along), lean, 1e-4));
    }
}

TEST_CASE("trunk: the same bits everywhere, with everything varying")
{
    TreeFile f = Upright();
    f.general.sizeVariation = 10;
    BranchLevel& level = f.general.levels[0];
    level.bend = Line(0, 1, 25);
    level.straightenStrength = Flat(0.8f, 0.3f);
    level.length.variation = 0.1f;
    level.radius.variation = 0.002f;
    level.radiusAlong = {0, 1, 0.01f, {{0, 1, 0.6f, -0.8f, 0.2f}, {0.4f, 0.5f, 0.8f, -0.6f, 0.1f}, {1, 0, 1, 0, 0.3f}}};
    level.startAngle.variation = 8;
    level.straighten = Line(0.4f, 0.9f);
    f.levels16000[0].ringPower = 1.6f;
    const Trunk t = Grown(f, 4242);
    REQUIRE(t.rings.size() == 11);
    const TrunkRing& last = t.rings.back();
    // What our code gave when it fitted all measurements; one random number more or less changes them.
    CHECK_EQ(t.length, 0x1.d4c9a59cfe1dp+8);
    CHECK_EQ(t.width, 0x1.7062df0dc5293p+4);
    CHECK_EQ(last.centre.x, -0x1.7a298fa4c7f83p+5);
    CHECK_EQ(last.centre.y, 0x1.3a3199458fe62p+6);
    CHECK_EQ(last.centre.z, 0x1.bf7a398bc689cp+8);
    CHECK_EQ(last.radius, -0x1.31d0a041cccbcp-7);
    CHECK_EQ(last.side.x, -0x1.9e9e112784063p-1);
}

TEST_CASE("trunk: a trunk that cannot be made is refused")
{
    std::string error;
    TreeFile f;
    CHECK(!GrowTrunk(f, 1, error) && !error.empty());
    f = Upright();
    f.general.levels[0].segments = 0;
    CHECK(!GrowTrunk(f, 1, error) && !error.empty());
    f.general.levels[0].segments = 4000000000u;
    CHECK(!GrowTrunk(f, 1, error) && !error.empty());
    f = Upright();
    f.general.size = std::numeric_limits<float>::infinity();
    CHECK(!GrowTrunk(f, 1, error) && !error.empty());
    for (const float power : {-1.f, 1000.f, std::numeric_limits<float>::quiet_NaN()})
    {
        f = Upright();
        f.levels16000[0].ringPower = power;
        CHECK(!GrowTrunk(f, 1, error) && !error.empty());
    }
    f = Upright();
    f.levels16000.clear(); // Then the rings are evenly spaced.
    CHECK_EQ(Grown(f, 1).rings.size(), std::size_t{11});
}

TEST_CASE("trunk: a curve between its points")
{
    const CurveTable line(Line(0, 1));
    // 500 places that hold the height at i / 500 but are found with 499, so a straight line is not quite one.
    CHECK(Near(line.Between(0.01), 0.01 * 499 / 500, 1e-9));
    CHECK(Near(line.Between(0.5), 0.5 * 499 / 500, 1e-9));
    CHECK_EQ(line.Between(1), 1.0);
    CHECK_EQ(line.Between(-1), 0.0);
    CHECK(Near(line.Nearest(0.0011), 1.0 / 500, 1e-9));
    CHECK_EQ(CurveTable(Curve{}).Between(0.5), 0.0);
}

TEST_CASE("trunk: our own sine, power and angle")
{
    bool good = true;
    for (int i = -500; i <= 500; ++i)
    {
        const double x = i * 0.037;
        const SinCos s = SinCosOf(x);
        good = good && Near(s.sin, std::sin(x), 1e-14) && Near(s.cos, std::cos(x), 1e-14);
        good = good && Near(AngleOf(s.sin * 3, s.cos * 3), std::atan2(std::sin(x), std::cos(x)), 1e-14);
    }
    for (int i = 0; i <= 100; ++i)
        for (const double y : {0.0, 0.3, 1.0, 1.65, 2.0, 7.5, 100.0})
            good = good && Near(Power(i / 100.0, y), std::pow(i / 100.0, y), 1e-14);
    CHECK(good);
}
