// Tests of the random numbers, the curves and the trunk. The trees are made up here; the table of measured random
// numbers is trees/measured/random-by-seed.csv.
#include "Check.h"
#include "CurveTable.h"
#include "Exact.h"
#include "Random.h"
#include "septim/trees/Trunk.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include <random>
#include <sstream>

using namespace septim::trees;
using namespace septim::trees::detail;

namespace
{
Curve Line(float low, float high, float variation, float from, float to)
{
    const float length = std::sqrt(1 + (to - from) * (to - from));
    const float x = 1 / length, y = (to - from) / length;
    return {low, high, variation, {{0, from, x, y, 0.1f}, {1, to, x, y, 0.1f}}};
}

// A trunk of 1000 long and 100 wide at the foot, in 10 parts, that gets thinner evenly and does not bend.
TreeFile Pole()
{
    TreeFile file;
    file.general.size = 200;
    BranchLevel& b = file.general.levels.emplace_back();
    b.length = Line(0.5f, 0.5f, 0, 1, 1);
    b.radius = Line(0.025f, 0.025f, 0, 1, 1);
    b.radiusAlong = Line(0, 1, 0, 1, 0);
    b.bend = Line(0, 1, 0, 0, 1);
    b.startAngle = Line(-90, -90, 0, 1, 1);
    b.straighten = Line(0, 1, 0, 0.5f, 1);
    b.raw6001 = Line(1, 1, 0, 1, 1);
    b.sides = 8;
    b.segments = 10;
    return file;
}

TreeFile Crooked()
{
    TreeFile file = Pole();
    file.general.sizeVariation = 20;
    BranchLevel& b = file.general.levels[0];
    b.length.variation = 0.1f;
    b.radius.variation = 0.005f;
    b.radiusAlong.variation = 0.01f;
    b.bend.variation = 20;
    b.startAngle.variation = 8;
    b.segments = 24;
    return file;
}

std::optional<Trunk> Grow(const TreeFile& file, std::uint32_t seed)
{
    std::string error;
    std::optional<Trunk> trunk = GrowTrunk(file, seed, error);
    CHECK_EQ(trunk.has_value(), error.empty());
    return trunk;
}

bool Near(double a, double b, double most) { return std::fabs(a - b) <= most; }
double Dot(const Place& a, const Place& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// One number for all bits of a trunk (FNV-1a).
std::uint64_t Bits(const Trunk& trunk)
{
    std::uint64_t hash = 14695981039346656037u;
    const auto add = [&hash](double v)
    {
        std::uint64_t bits = 0;
        std::memcpy(&bits, &v, 8);
        for (int i = 0; i < 8; ++i, bits >>= 8)
            hash = (hash ^ (bits & 255)) * 1099511628211u;
    };
    add(trunk.length);
    add(trunk.width);
    for (const TrunkRing& r : trunk.rings)
        for (const double v : {r.centre.x, r.centre.y, r.centre.z, r.along.x, r.along.y, r.along.z, r.front.x,
                               r.front.y, r.front.z, r.side.x, r.side.y, r.side.z, r.radius})
            add(v);
    return hash;
}
} // namespace

TEST_CASE("grow exact: sine, cosine and angle are as good as the standard library")
{
    double worst = 0;
    for (int i = -20000; i <= 20000; ++i)
    {
        const double angle = i * 0.00137;
        const SinCos s = SinCosOf(angle);
        worst = std::max({worst, std::fabs(s.sin - std::sin(angle)), std::fabs(s.cos - std::cos(angle)),
                          std::fabs(AngleOf(s.sin, s.cos) - std::atan2(s.sin, s.cos))});
    }
    CHECK(worst < 2e-15);
    CHECK_EQ(AngleOf(0, 0), 0.0);
    CHECK_EQ(AngleOf(0, -1), PI);
    CHECK_EQ(AngleOf(2, 0), PI / 2);
    CHECK_EQ(SinCosOf(std::numeric_limits<double>::quiet_NaN()).cos, 1.0);
    CHECK_EQ(SinCosOf(1e300).sin, 0.0);
}

TEST_CASE("grow random: the measured numbers of 200 seeds")
{
    std::ifstream in(SEPTIM_TREES_MEASURED "/random-by-seed.csv");
    std::string line;
    REQUIRE(std::getline(in, line));
    int seeds = 0;
    while (std::getline(in, line))
    {
        std::replace(line.begin(), line.end(), ',', ' ');
        std::istringstream row(line);
        std::uint32_t seed = 0;
        double size = 0, length = 0, radius = 0, direction = 0;
        REQUIRE(static_cast<bool>(row >> seed >> size >> length >> radius >> direction));
        Random random(seed);
        double draws[5];
        for (double& d : draws)
            d = random.Next();
        CHECK(Near(draws[0], size, 1.5e-6));
        CHECK(Near(draws[0], length, 1.5e-6));
        CHECK(Near(draws[4], radius, 1.5e-6));
        // The first point of the foot lies a quarter turn before the direction, and is measured from -180 degrees on.
        const double turn = draws[1] - 0.25 + 0.5;
        CHECK(Near(turn - std::floor(turn), direction, 1.5e-6));
        ++seeds;
    }
    CHECK_EQ(seeds, 200);
}

TEST_CASE("grow random: any seed gives numbers between 0 and 1 that go on changing")
{
    for (const std::uint32_t seed : {0u, 1u, 2u, 2147483646u, 2147483647u, 2147483648u, 4294967295u})
    {
        Random random(seed);
        double least = 1, most = 0;
        for (int i = 0; i < 5000; ++i)
        {
            const double v = random.Next();
            least = std::min(least, v);
            most = std::max(most, v);
        }
        CHECK(least > 0 && least < 0.01 && most > 0.99 && most < 1);
    }
}

TEST_CASE("grow curve: read between two places, and in the nearest one")
{
    const CurveTable line(Line(0, 1, 0, 0, 1));
    CHECK(Near(line.Between(0), 0, 1e-7));
    CHECK(Near(line.Between(0.5), 0.499, 1e-7));
    CHECK(Near(line.Between(1.0 / 12), 0.998 / 12, 1e-7));
    CHECK_EQ(line.Between(1), 1.0);
    CHECK(Near(line.Nearest(1.0 / 12), 42 / 500.0, 1e-7));
    CHECK(Near(line.Nearest(0.5), 250 / 500.0, 1e-7));
    for (const double x : {-1.0, 0.0, std::nextafter(1.0, 0.0), 1.0, 7.0, std::numeric_limits<double>::quiet_NaN()})
        CHECK(line.Between(x) >= -1e-7 && line.Between(x) <= 1 && line.Nearest(x) >= -1e-7 && line.Nearest(x) <= 1);
}

TEST_CASE("grow curve: goes through its points, with handles as long as their weight")
{
    const Curve curve{0, 1, 0, {{0, 1, 1, 0, 0.3f}, {0.5f, 0.2f, 1, 0, 0.1f}, {1, 0.6f, 0, 1, 0.2f}}};
    const CurveTable table(curve);
    CHECK(Near(table.Between(0), 1, 1e-7));
    CHECK(Near(table.Between(0.5 / 0.998), 0.2, 1e-6));
    CHECK_EQ(table.Between(1), double{0.6f});
    // Halfway the first piece, at its parameter 1/2: x = (0 + 3 * 0.3 + 3 * 0.4 + 0.5) / 8, y = (4 * 1 + 4 * 0.2) / 8.
    CHECK(Near(table.Between(0.325 / 0.998), 0.6, 1e-5));
    CHECK_EQ(CurveTable(Curve{}).Between(0.5), 0.0);
}

TEST_CASE("grow trunk: a pole")
{
    const std::optional<Trunk> t = Grow(Pole(), 7);
    REQUIRE(t && t->rings.size() == 11);
    CHECK(Near(t->length, 1000, 1e-9));
    CHECK(Near(t->width, 100, 1e-5));
    for (std::size_t i = 0; i < 11; ++i)
    {
        const TrunkRing& r = t->rings[i];
        CHECK(Near(r.centre.x, 0, 1e-9) && Near(r.centre.y, 0, 1e-9));
        CHECK(Near(r.centre.z, 100.0 * static_cast<double>(i), 1e-9));
        CHECK(Near(r.radius, i == 10 ? 0 : 50 * (1 - 0.0998 * static_cast<double>(i)), 1e-4));
    }
}

TEST_CASE("grow trunk: a seed changes what may vary, within its limits")
{
    double least = 1e9, most = 0, lean = 0;
    for (std::uint32_t seed = 2; seed < 300; ++seed)
    {
        const std::optional<Trunk> t = Grow(Crooked(), seed);
        REQUIRE(t && t->rings.size() == 25);
        least = std::min(least, t->length);
        most = std::max(most, t->length);
        lean = std::max(lean,
                        AngleOf(std::hypot(t->rings[0].along.x, t->rings[0].along.y), t->rings[0].along.z) / PI * 180);
        for (const TrunkRing& r : t->rings)
        {
            CHECK(Near(Dot(r.along, r.along), 1, 1e-12) && Near(Dot(r.front, r.front), 1, 1e-12));
            CHECK(Near(Dot(r.along, r.front), 0, 1e-12) && Near(Dot(r.along, r.side), 0, 1e-12));
        }
    }
    // Size 180 to 220 and length 0.4 to 0.6 use the same random number, so the ends are 720 and 1320.
    CHECK(least >= 720 && least < 730 && most > 1310 && most <= 1320.001);
    CHECK(lean > 7.9 && lean <= 8.001);
}

TEST_CASE("grow trunk: turns up again after a start aslant, and falls over when the curve is low")
{
    TreeFile file = Pole();
    file.general.levels[0].startAngle = Line(-60, -60, 0, 1, 1);
    const std::optional<Trunk> up = Grow(file, 5);
    REQUIRE(up);
    CHECK(Near(up->rings[0].along.z, std::cos(30 * PI / 180), 1e-9));
    CHECK(up->rings[5].along.z > 0.999);
    file.general.levels[0].straighten = Line(0, 1, 0, 0.4f, 0.4f);
    const std::optional<Trunk> down = Grow(file, 5);
    REQUIRE(down);
    CHECK(down->rings[9].along.z < -0.9);
}

TEST_CASE("grow trunk: the same bits on every computer")
{
    // Made on a Mac with an M processor. Another number here means that trees differ from one computer to another.
    const std::optional<Trunk> a = Grow(Crooked(), 301409), b = Grow(Crooked(), 301409);
    REQUIRE(a && b);
    CHECK_EQ(Bits(*a), Bits(*b));
    CHECK_EQ(Bits(*a), std::uint64_t{6989539347700269911u});
}

TEST_CASE("grow trunk: a file that asks for too much gives an error")
{
    std::string error;
    CHECK(!GrowTrunk(TreeFile{}, 2, error));
    CHECK(!error.empty());
    TreeFile file = Pole();
    file.general.levels[0].segments = 0;
    CHECK(!GrowTrunk(file, 2, error));
    file.general.levels[0].segments = 4294967295u;
    file.general.levels[0].sides = 4294967295u;
    CHECK(!GrowTrunk(file, 2, error));
    CHECK(error.find("4294967295") != std::string::npos);
    file = Pole();
    file.general.size = std::numeric_limits<float>::max();
    CHECK(!GrowTrunk(file, 2, error));
    CHECK_EQ(error, std::string("the trunk is too large"));
}

TEST_CASE("grow trunk: any numbers in the file give a trunk or an error")
{
    std::mt19937 random(6);
    const float values[] = {0, -0.f, 1, -1, 0.5f, 1e-30f, 1e30f, -1e30f, 3.4e38f, 90, 1e6f};
    const auto pick = [&]() { return values[random() % std::size(values)]; };
    int good = 0;
    for (int i = 0; i < 5000; ++i)
    {
        TreeFile file = Crooked();
        BranchLevel& b = file.general.levels[0];
        Curve* const curves[] = {&b.length, &b.radius, &b.radiusAlong, &b.bend, &b.startAngle, &b.straighten};
        for (int change = 0; change < 3; ++change)
        {
            Curve& c = *curves[random() % 6];
            CurvePoint& p = c.points[random() % 2];
            float* const places[] = {&c.low,
                                     &c.high,
                                     &c.variation,
                                     &p.x,
                                     &p.y,
                                     &p.directionX,
                                     &p.directionY,
                                     &p.weight,
                                     &file.general.size,
                                     &file.general.sizeVariation};
            *places[random() % 10] = pick();
        }
        const std::optional<Trunk> t = Grow(file, static_cast<std::uint32_t>(random()));
        if (!t)
            continue;
        ++good;
        for (const TrunkRing& r : t->rings)
            CHECK(std::isfinite(r.centre.x + r.centre.y + r.centre.z + r.radius));
    }
    CHECK(good > 1000 && good < 5000);
}
