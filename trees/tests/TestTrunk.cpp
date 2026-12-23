// The trunk, on made-up files. What the rules rest on is in trees/GROWING.md.
#include "Check.h"
#include "CurveTable.h"
#include "Exact.h"
#include "Random.h"
#include "StemMesh.h"
#include "Trunk.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <sstream>
#include <utility>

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

Mesh MeshOf(const TreeFile& file, const Trunk& trunk)
{
    Mesh mesh;
    const Wind wind(file);
    StemMeshes(file, trunk.size, wind).Add(trunk.stem, mesh);
    return mesh;
}

double FromUpright(const Place& v) { return AngleOf(std::hypot(v.x, v.y), v.z) * DEGREES; }
} // namespace

TEST_CASE("trunk: upright, without anything that varies")
{
    const Trunk t = Grown(Upright(), 7);
    CHECK(Near(t.stem.length, 500, 1e-4));
    CHECK(Near(t.width, 20, 1e-4));
    REQUIRE(t.stem.rings.size() == 11);
    for (std::size_t i = 0; i < t.stem.rings.size(); ++i)
    {
        CHECK(Near(t.stem.rings[i].centre.z, 50.0 * static_cast<double>(i), 1e-4));
        CHECK(Near(std::hypot(t.stem.rings[i].centre.x, t.stem.rings[i].centre.y), 0, 1e-4));
        CHECK(Near(t.stem.rings[i].radius, 10, 1e-5));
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
        std::replace(line.begin(), line.end(), ',', ' ');
        std::istringstream values(line);
        std::uint32_t seed = 0;
        double size = 0, length = 0, width = 0, direction = 0;
        if (!(values >> seed >> size >> length >> width >> direction))
            continue;
        ++rows;
        const Trunk a = Grown(varying, seed), b = Grown(sized, seed);
        const Place& side = a.stem.rings.front().side;
        good += Near((b.stem.length - 400) / 200, size, 2e-6) && Near((a.stem.length - 250) / 500, length, 1e-6) &&
                Near((a.width - 10) / 20, width, 1e-6) &&
                Near((AngleOf(side.y, side.x) + PI) / (2 * PI), direction, 1e-6);
    }
    CHECK_EQ(rows, 200);
    CHECK_EQ(good, 200);
}

TEST_CASE("trunk: rings closer together at the foot")
{
    TreeFile f = Upright();
    f.levels16000[0].ringPower = 2;
    const Trunk t = Grown(f, 7);
    REQUIRE(t.stem.rings.size() == 11);
    CHECK(Near(t.stem.rings[1].centre.z, 5, 1e-4));
    CHECK(Near(t.stem.rings[5].centre.z, 125, 1e-4));
    CHECK(Near(t.stem.rings[10].centre.z, 500, 1e-4));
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
        const Ring r = Grown(f, seed).stem.rings.front();
        CHECK(Near(FromUpright(r.forward), std::fabs(10 * (2 * n[8] - 1)), 1e-5));
        const double around = AngleOf(r.side.y, r.side.x) - PI / 2; // `side` starts on the y axis and stays level.
        const double wanted = 2 * PI * (n[1] - 0.5) + 10 / DEGREES * (2 * n[7] - 1);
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
        CHECK(Near(FromUpright(Grown(f, 3).stem.rings.front().forward), left, 1e-4));
        level.straighten = Flat(0.5f); // Neither up nor down.
        CHECK(Near(FromUpright(Grown(f, 3).stem.rings.front().forward), lean, 1e-4));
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
    for (std::size_t i = 0; i + 1 < t.stem.rings.size(); ++i)
    {
        lean -= strength * lean * (1 - lean / 180);
        CHECK(Near(FromUpright(t.stem.rings[i].forward), lean, 1e-4));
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
    REQUIRE(t.stem.rings.size() == 11);
    const Ring& last = t.stem.rings.back();
    // What our code gave when it fitted all measurements; one random number more or less changes them.
    CHECK_EQ(t.stem.length, 0x1.d4c9a6p+8);
    CHECK_EQ(t.width, 0x1.7062df093be3cp+4);
    CHECK_EQ(last.centre.x, -0x1.7a298ff4a606fp+5);
    CHECK_EQ(last.centre.y, 0x1.3a319987eb5fap+6);
    CHECK_EQ(last.centre.z, 0x1.bf7a39ea483f1p+8);
    CHECK_EQ(last.radius, -0x1.31d0a03e08c4fp-7);
    CHECK_EQ(last.side.x, 0x1.934837d257462p-1);
}

TEST_CASE("trunk: a trunk that cannot be made is refused")
{
    std::string error;
    TreeFile f;
    CHECK(!GrowTrunk(f, 1, error) && !error.empty());
    f = Upright();
    f.general.levels[0].segments = 0;
    CHECK(!GrowTrunk(f, 1, error) && !error.empty());
    // The largest numbers: multiplied, some of these pairs are 0 again in 64 bits.
    for (const std::uint32_t segments : {99999u, 100000u, 65535u, 0x7fffffffu, 0x80000000u, 0xfffffffeu, 0xffffffffu})
        for (const std::uint32_t sides : {1u, 65535u, 0x7fffffffu, 0x80000000u, 0xfffffffeu, 0xffffffffu})
        {
            f.general.levels[0].segments = segments;
            f.general.levels[0].sides = sides;
            CHECK(!GrowTrunk(f, 1, error) && !error.empty());
            std::swap(f.general.levels[0].segments, f.general.levels[0].sides);
            CHECK(!GrowTrunk(f, 1, error) && !error.empty());
        }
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
    CHECK_EQ(Grown(f, 1).stem.rings.size(), std::size_t{11});
}

TEST_CASE("trunk: the mesh of an upright trunk")
{
    TreeFile f = Upright();
    BranchLevel& level = f.general.levels[0];
    level.wind = Flat(0.4f);
    level.windAlong = Line(0, 1);
    level.repeatAcross = 3;
    level.repeatAlong = 8;
    level.repeatAlongWhole = 1;
    level.childrenFrom = 0.25f;
    f.levels15000.resize(1);
    f.levels15000[0].twist = 2;
    const Trunk even = Grown(f, 6), odd = Grown(f, 7);
    CHECK(Near(even.height, 125, 1e-4));
    const Mesh mesh = MeshOf(f, even);
    REQUIRE(mesh.points.size() == 11 * 7);
    REQUIRE(mesh.triangles.size() == 10 * 6 * 6);
    CHECK_EQ(int{mesh.points[0].windGroup}, 2);
    CHECK_EQ(int{MeshOf(f, odd).points[0].windGroup}, 3);
    bool good = true;
    for (std::size_t i = 0; i < mesh.points.size(); ++i)
    {
        const MeshPoint& p = mesh.points[i];
        const double up = static_cast<double>(i / 7) / 10;
        good = good && Near(std::hypot(p.position.x, p.position.y), 10, 1e-3) && Near(p.position.z, 500 * up, 1e-3);
        good = good && Near(p.normal.x * 10, p.position.x, 1e-3) && Near(p.normal.y * 10, p.position.y, 1e-3);
        good = good && Near(p.across, 0.5 * static_cast<double>(i % 7) + 2 * up, 1e-5) && Near(p.along, -8 * up, 1e-5);
        good = good && Near(p.windWeight, 0.4 * up * (up < 1 ? up * 499 / 500 : 1), 1e-5);
        good = good && Near(p.secondTangent.z, -1, 1e-6);
    }
    CHECK(good);
    // The first point of a ring lies toward `side`, and the last one is the same point again.
    const Place& side = even.stem.rings[0].side;
    CHECK(Near(mesh.points[0].position.x, side.x * 10, 1e-3) && Near(mesh.points[0].position.y, side.y * 10, 1e-3));
    CHECK_EQ(mesh.points[0].position.x, mesh.points[6].position.x);
    CHECK(Near(MeshOf(f, odd).points[70].across, -2, 1e-5));
    // Seen from outside, the corners of each triangle go around the same way.
    for (std::size_t i = 0; i < mesh.triangles.size(); i += 3)
    {
        const Vec3 &a = mesh.points[mesh.triangles[i]].position, &b = mesh.points[mesh.triangles[i + 1]].position,
                   &c = mesh.points[mesh.triangles[i + 2]].position, &n = mesh.points[mesh.triangles[i]].normal;
        const double x = (b.y - a.y) * (c.z - a.z) - (b.z - a.z) * (c.y - a.y),
                     y = (b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z);
        good = good && x * n.x + y * n.y > 0;
    }
    CHECK(good);

    level.repeatAlongWhole = 0; // Then over the size of the tree, of which the trunk is half.
    f.levels15000[0].shiftAlong = 1;
    const Mesh other = MeshOf(f, even);
    CHECK(Near(other.points[0].along, 8 * (-0.5 - even.stem.direction), 1e-3));
    CHECK(Near(other.points[0].along - other.points[70].along, 4, 1e-3));
}

TEST_CASE("trunk: a bulge at the foot")
{
    TreeFile f = Upright();
    f.bulgeSeed = 1; // The rand() of the C library then gives 41, 18467, 6334, 26500 and 19169, as is well known.
    Level16000& l = f.levels16000[0];
    l.bulges = 1;
    l.bulgeSpread = 0.5f;
    l.bulgeWidth = 40;
    l.bulgeWidthVariation = 10;
    l.bulgeRoundness = 2;
    l.bulgeHeight = 1;
    l.bulgeHeightVariation = 0.25f;
    l.bulgeLength = 0.3f;
    l.bulgeLengthVariation = 0.1f;
    l.bulgeSlope = 3;
    const auto around = [](double number) { return 2 * number / 32767 - 1; };
    const double angle = 360 * 41.0 / 32767, width = 40 + 10 * around(6334), length = 0.3 + 0.1 * around(26500),
                 height = 1 + 0.25 * around(19169);
    const Mesh mesh = MeshOf(f, Grown(f, 5));
    REQUIRE(mesh.points.size() == 77);
    const auto radius = [&](std::size_t i)
    { return std::hypot(double{mesh.points[i].position.x}, double{mesh.points[i].position.y}); };
    CHECK(Near(radius(0), 10 + 10 * height * std::pow(1 - angle / width, 2), 1e-3));
    CHECK(Near(radius(7), 10 + 10 * height * std::pow(1 - angle / width, 2) * std::pow(1 - 0.1 / length, 3), 1e-3));
    CHECK(Near(radius(1), 10, 1e-3)); // 60 degrees further.
    CHECK(Near(radius(70), 10, 1e-3));
    // The second of two: its first number is 15724, and it stands closer to the first than half a turn.
    l.bulges = 2;
    l.bulgeWidthVariation = l.bulgeHeightVariation = 0;
    const double second = angle + 180 * (15724.0 / 32767 + 0.5 * (1 - 15724.0 / 32767));
    const Vec3 at120 = MeshOf(f, Grown(f, 5)).points[2].position;
    CHECK(Near(std::hypot(double{at120.x}, double{at120.y}), 10 + 10 * std::pow(1 - (second - 120) / 40, 2), 1e-3));
    // Two that lie on top of each other count together.
    l.bulgeSpread = 0;
    l.bulgeWidth = 1e9f;
    const Mesh two = MeshOf(f, Grown(f, 5));
    CHECK(Near(std::hypot(double{two.points[0].position.x}, double{two.points[0].position.y}), 30, 1e-2));
}

TEST_CASE("trunk: a mesh that cannot be made is empty, and strange values do no harm")
{
    TreeFile f = Upright();
    CHECK(MeshOf(f, Trunk{}).points.empty());
    const Trunk trunk = Grown(f, 5);
    f.general.levels[0].sides = 0;
    CHECK(MeshOf(f, trunk).points.empty());
    f = Upright();
    Level16000& l = f.levels16000[0];
    l.bulges = 4000000000u;
    l.bulgeWidth = l.bulgeRoundness = l.bulgeHeight = -std::numeric_limits<float>::max();
    l.bulgeLength = l.bulgeSlope = std::numeric_limits<float>::max();
    l.bulgeWidthVariation = std::numeric_limits<float>::max();
    CHECK_EQ(MeshOf(f, trunk).points.size(), std::size_t{77});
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
