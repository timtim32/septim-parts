#include "Check.h"
#include "Made.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <vector>

using namespace made;

namespace
{
bool Near(double a, double b, double within) { return std::fabs(a - b) <= within; }

double Length(const Vec3& v)
{
    return std::sqrt(static_cast<double>(v.x) * v.x + static_cast<double>(v.y) * v.y + static_cast<double>(v.z) * v.z);
}

// The rule comes before moving.
SystemDescription With(const RuleKind& kind, float strength = 0, Vec3 node = {})
{
    SystemDescription s = Plain();
    Rule r{kind, {}};
    r.start.strength = strength;
    r.start.place.at[0] = node.x;
    r.start.place.at[1] = node.y;
    r.start.place.at[2] = node.z;
    s.rules.insert(s.rules.begin() + 1, r);
    return s;
}

// The oldest particle after some time.
std::optional<Particle> After(const SystemDescription& s, double seconds, int rate = 60)
{
    auto copy = CopyOf({s});
    if (!copy)
        return std::nullopt;
    Run(*copy, seconds, rate);
    if (copy->Living(0) == 0)
        return std::nullopt;
    return copy->Look(0, 0);
}

// A thousand particles that do not move, from any source.
std::vector<Particle> Born(Shape shape)
{
    SystemDescription s = Plain();
    s.room = 2000;
    s.births.aSecond = {{0, 900}};
    s.births.end = 10;
    s.births.birthSwitch.clear();
    s.source.numbers.life = 20;
    s.source.numbers.speed = 5;
    s.source.shape = std::move(shape);
    std::vector<Particle> all;
    auto copy = CopyOf({s});
    if (!copy)
        return all;
    copy->Now(0).rules[1].on = false;
    Run(*copy, 2, 10);
    // Then a moment on, to see where they fly.
    copy->Now(0).rules[1].on = true;
    copy->Step(For(1e-6));
    for (std::size_t i = 0; i < copy->Living(0); ++i)
        all.push_back(copy->Look(0, i));
    return all;
}

template <typename Value> double MeanOf(const std::vector<Particle>& all, Value value)
{
    double sum = 0;
    for (const Particle& p : all)
        sum += value(p);
    return sum / static_cast<double>(all.size());
}

MeshPart TwoTriangles()
{
    MeshPart part;
    part.points = {{0, 0, 0}, {10, 0, 0}, {0, 10, 0}, {100, 0, 0}, {140, 0, 0}, {100, 0, 40}};
    part.normals = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 1, 0}, {0, 1, 0}, {0, 1, 0}};
    part.triangles = {0, 1, 2, 3, 4, 5};
    return part;
}
} // namespace

TEST_CASE("sources: a ball is denser in the middle and toward its poles")
{
    const std::vector<Particle> all = Born(Ball{100});
    REQUIRE(all.size() > 1500);
    const auto far = [](const Particle& p) { return std::hypot(p.place[0], p.place[1], p.place[2]); };
    CHECK(Near(MeanOf(all, far), 50, 3));
    CHECK(std::all_of(all.begin(), all.end(), [&](const Particle& p) { return far(p) <= 100.001; }));
    // Even over the angle, so the height over the distance is as wide as a cosine: 1 / sqrt(2).
    const double wide = std::sqrt(MeanOf(all, [&](const Particle& p) { return std::pow(p.place[2] / far(p), 2); }));
    CHECK(Near(wide, 0.707, 0.02));
    CHECK(Near(MeanOf(all, [](const Particle& p) { return p.velocity.z; }), 5, 1e-3));
}

TEST_CASE("sources: on a mesh every triangle has the same chance, and its normal gives the direction")
{
    for (const BornOn on : {BornOn::Faces, BornOn::MiddleOfFaces, BornOn::Edges, BornOn::MiddleOfEdges, BornOn::Points})
    {
        Mesh mesh;
        mesh.parts = {TwoTriangles()};
        mesh.bornOn = on;
        const std::vector<Particle> all = Born(mesh);
        REQUIRE(all.size() > 1500);
        std::size_t small = 0;
        for (const Particle& p : all)
        {
            const bool first = p.place[0] < 50;
            small += first ? 1U : 0U;
            CHECK(Near(first ? p.velocity.z : p.velocity.y, 5, 1e-3));
            // The place as seen from the corner of its triangle, 0 to 1 along both sides.
            const double a = first ? p.place[0] / 10 : (p.place[0] - 100) / 40;
            const double b = first ? p.place[1] / 10 : p.place[2] / 40;
            const double apart = first ? p.place[2] : p.place[1];
            CHECK(Near(apart, 0, 1e-3) && a > -1e-3 && b > -1e-3 && a + b < 1.001);
            const double edge = std::min({a, b, 1 - a - b});
            const bool half = Near(a, 0.5, 1e-3) || Near(b, 0.5, 1e-3);
            const bool corner = Near(a + b, 0, 1e-3) || Near(a, 1, 1e-3) || Near(b, 1, 1e-3);
            if (on == BornOn::MiddleOfFaces)
                CHECK(Near(a, 1.0 / 3, 1e-3) && Near(b, 1.0 / 3, 1e-3));
            if (on == BornOn::Edges || on == BornOn::MiddleOfEdges)
                CHECK(Near(edge, 0, 1e-3));
            if (on == BornOn::MiddleOfEdges)
                CHECK(half);
            if (on == BornOn::Points)
                CHECK(corner);
        }
        CHECK(Near(static_cast<double>(small) / static_cast<double>(all.size()), 0.5, 0.04));
        // On a face half of the way toward the second corner in the middle, not a third. Measured.
        if (on == BornOn::Faces)
            CHECK(Near(MeanOf(all, [](const Particle& p)
                              { return p.place[0] < 50 ? p.place[0] / 10 : (p.place[0] - 100) / 40; }),
                       0.5, 0.03));
    }
}

TEST_CASE("sources: a triangle without a surface stands for the next real one")
{
    Mesh mesh;
    mesh.parts = {TwoTriangles()};
    // Of six chances the second triangle has four: its own, the two before it, and none of those after the first.
    mesh.parts[0].triangles = {0, 1, 2, 2, 1, 2, 2, 2, 3, 3, 3, 3, 3, 4, 5, 5, 4, 5};
    const std::vector<Particle> all = Born(mesh);
    REQUIRE(all.size() > 1500);
    const double small = MeanOf(all, [](const Particle& p) { return p.place[0] < 50 ? 1.0 : 0.0; });
    CHECK(Near(small, 2.0 / 6, 0.04)); // Its own, and the last one goes around to it.
}

TEST_CASE("sources: a mesh may be moved, and may give other directions")
{
    Mesh mesh;
    mesh.parts = {TwoTriangles()};
    mesh.parts[0].place.at[2] = 7;
    mesh.parts[0].place.scale = 2;
    mesh.direction = MeshDirection::Axis;
    mesh.axis = {0, 3, 0};
    mesh.bornOn = BornOn::MiddleOfFaces;
    std::vector<Particle> all = Born(mesh);
    REQUIRE(!all.empty());
    for (const Particle& p : all)
        CHECK(Near(p.velocity.y, 5, 1e-3) && (p.place[0] > 50 || Near(p.place[0], 20.0 / 3, 1e-3)) && p.place[2] > 6.9);
    mesh.direction = MeshDirection::ByChance;
    all = Born(mesh);
    CHECK(Near(MeanOf(all, [](const Particle& p) { return p.velocity.x; }), 0, 0.25));
    CHECK(Near(MeanOf(all, [](const Particle& p) { return p.velocity.z; }), 0, 0.25));
    CHECK(Near(MeanOf(all, [](const Particle& p) { return Length(p.velocity); }), 5, 1e-3));
    // Without normals the triangles stand for themselves.
    mesh.direction = MeshDirection::Normals;
    mesh.parts[0].normals.clear();
    for (const Particle& p : Born(mesh))
        CHECK(Near(p.place[0] < 50 ? p.velocity.z : -p.velocity.y, 5, 1e-3));
}

TEST_CASE("sources: on lines, which move along with their nodes")
{
    const Lines lines{{{{0, 0, 0}, {100, 0, 0}}, {{0, 0, 0}, {0, 100, 0}}}};
    const std::vector<Particle> all = Born(lines);
    REQUIRE(all.size() > 1500);
    for (const Particle& p : all)
        CHECK(Near(p.place[0] * p.place[1], 0, 1e-3) && p.place[0] < 100.001 && p.velocity.z > 4.99f);
    CHECK(Near(MeanOf(all, [](const Particle& p) { return p.place[0]; }), 25, 2));

    SystemDescription s = Plain();
    s.source.shape = lines;
    auto copy = CopyOf({s});
    REQUIRE(copy);
    copy->Step(For(0));
    for (Line& l : copy->Now(0).lines)
        l = {{0, 0, 500}, {0, 0, 500}};
    copy->Step(For(0.5));
    REQUIRE(copy->Living(0) >= 9);
    const Particle last = copy->Look(0, copy->Living(0) - 1); // Born near the end, so near where the lines went.
    CHECK(last.place[2] > 440);
    // The turn of the source does not turn the direction here, that of the system does.
    const float side[9] = {1, 0, 0, 0, 0, -1, 0, 1, 0}; // What was up points to -y.
    std::copy(side, side + 9, s.source.place.turned);
    CHECK(Near(After(s, 0.5)->velocity.z, 100, 1e-3));
    std::copy(side, side + 9, s.place.turned);
    CHECK(Near(After(s, 0.5)->velocity.y, -100, 1e-3));
}

TEST_CASE("sources: a mesh or lines with nothing in them give no particles, and a broken mesh an error")
{
    CHECK(Born(Mesh()).empty());
    CHECK(Born(Lines()).empty());
    Mesh mesh;
    mesh.parts = {MeshPart(), TwoTriangles()};
    CHECK(!Born(mesh).empty());
    const auto bad = [&](auto change)
    {
        SystemDescription s = Plain();
        Mesh m = mesh;
        change(m.parts[1]);
        s.source.shape = m;
        return !CopyOf({s});
    };
    CHECK(bad([](MeshPart& p) { p.triangles[2] = 6; }));
    CHECK(bad([](MeshPart& p) { p.triangles[0] = std::numeric_limits<std::uint32_t>::max(); }));
    CHECK(bad([](MeshPart& p) { p.normals.pop_back(); }));
    CHECK(bad([](MeshPart& p) { p.points[1].y = std::numeric_limits<float>::infinity(); }));
    CHECK(!bad([](MeshPart& p) { p.triangles.pop_back(); })); // Half a triangle is left out.
    CHECK(!bad([](MeshPart& p) { p.triangles = {0, 0, 0}; }));
}

TEST_CASE("rules: a drag takes the speed along its axis, the same at every frame rate")
{
    for (const int rate : {30, 60, 144})
    {
        // Measured: 100 becomes 5.4 in 0.95 s, 30 units further.
        const auto p = After(With(Drag{{0, 0, 1}, 0.1f, 1e30f, 1e30f}), 1, rate);
        REQUIRE(p);
        CHECK(Near(p->velocity.z, 5.37, 0.05));
        CHECK(Near(p->place[2], 29.97, 0.3));
        const auto across = After(With(Drag{{1, 0, 0}, 0.1f, 1e30f, 1e30f}), 1, rate);
        CHECK(across && Near(across->velocity.z, 100, 1e-3));
        // Whole up to 20, then less and less up to 60. Measured: 75.4 is left.
        const auto near = After(With(Drag{{0, 0, 1}, 0.02f, 20, 60}), 1, rate);
        CHECK(near && Near(near->velocity.z, 75.4, 0.8));
        // Halfway more is lost near the node than far from it. Measured: 78.78 at 0.45 s, when it is 39 away.
        const auto between = After(With(Drag{{0, 0, 1}, 0.02f, 20, 60}), 0.5, rate);
        CHECK(between && Near(between->velocity.z, 78.78, 0.5));
        const auto sharp = After(With(Drag{{0, 0, 1}, 0.02f, 20, 20}), 1, rate);
        CHECK(sharp && Near(sharp->velocity.z, 87.75, 0.8));
    }
    const auto stopped = After(With(Drag{{0, 0, 1}, 1, 1e30f, 1e30f}), 1);
    CHECK(stopped && Near(stopped->velocity.z, 0, 1e-6));
}

TEST_CASE("rules: turbulence spreads the same at every frame rate")
{
    std::vector<double> spreads;
    for (const int rate : {30, 60, 144})
    {
        SystemDescription s = With(Pull{{0, 0, 1}, 0, false, 0.2f, 1});
        s.room = 4000;
        s.births.aSecond = {{0, 900}};
        s.births.birthSwitch.clear();
        s.births.once = true;
        auto copy = CopyOf({s});
        REQUIRE(copy);
        Run(*copy, 1.9, rate);
        double sum = 0;
        for (std::size_t i = 0; i < copy->Living(0); ++i)
        {
            const Particle p = copy->Look(0, i);
            sum += (p.velocity.x * p.velocity.x + p.velocity.y * p.velocity.y) / p.age / 2;
        }
        spreads.push_back(std::sqrt(sum / static_cast<double>(copy->Living(0))));
    }
    // An even kick of 100/60 on each side, 60 times a second.
    for (const double spread : spreads)
        CHECK(Near(spread, 100.0 / 60 / std::sqrt(3.0) * std::sqrt(60.0), 0.35));
}

TEST_CASE("rules: a pull toward a node stays one when it has turbulence")
{
    // The present program does other things then; no effect of the game shows it.
    for (const float decay : {0.0f, 0.01f})
        for (const float turbulence : {0.0f, 1e-6f})
        {
            SystemDescription s = With(Pull{{0, 1, 0}, decay, true, turbulence, 1}, 100, {200, 0, 0});
            s.source.numbers.speed = 0;
            const auto p = After(s, 0.1); // 0.05 s old.
            CHECK(p && Near(p->velocity.x, 160 * 0.05 * std::exp(-decay * 200), 0.02) && Near(p->velocity.y, 0, 1e-3));
        }
}

TEST_CASE("rules: the scale of the system counts, not that of its source or of a pull")
{
    for (const bool stays : {true, false})
    {
        SystemDescription s = With(Pull{{1, 0, 0}, 0, false}, 100);
        s.staysInWorld = stays;
        s.place.scale = 0.5f;
        s.source.shape = Box{0, 40, 0};
        s.source.place.scale = 3; // Stretches the box to 120, and nothing else.
        s.rules[1].start.place.scale = 7;
        auto copy = CopyOf({s});
        REQUIRE(copy);
        Run(*copy, 1.9, 60);
        const Particle p = copy->Look(0, 0);
        CHECK(Near(p.halfSide, 5, 1e-3));
        CHECK(Near(p.velocity.z, 50, 1e-2));
        CHECK(Near(p.velocity.x, 80 * p.age, 0.1));
        double widest = 0;
        for (std::size_t i = 0; i < copy->Living(0); ++i)
            widest = std::max(widest, std::fabs(copy->Look(0, i).place[1]));
        CHECK(widest > 45 && widest <= 60);
    }
}

TEST_CASE("rules: a push away from a point, a line and a plane")
{
    const auto speed = [](PushShape shape, PushDecay type)
    {
        SystemDescription s = With(Push{shape, type, 100, {1, 0, 0}}, 100, {-30, 0, -40});
        s.source.numbers.speed = 0;
        auto copy = CopyOf({s});
        if (!copy)
            return Vec3();
        Run(*copy, 0.1, 100);
        return copy->Look(0, 0).velocity; // 0.05 s old, still nearly in its place.
    };
    const Vec3 point = speed(PushShape::Point, PushDecay::None);
    CHECK(Near(point.x, 3, 0.01) && Near(point.z, 4, 0.01));
    const Vec3 line = speed(PushShape::Line, PushDecay::None);
    CHECK(Near(line.x, 0, 0.01) && Near(line.z, 5, 0.01));
    const Vec3 plane = speed(PushShape::Plane, PushDecay::None);
    CHECK(Near(plane.x, 5, 0.01) && Near(plane.z, 0, 0.01));
    CHECK(Near(speed(PushShape::Line, PushDecay::Straight).z, 5 * 0.6, 0.02));
    CHECK(Near(speed(PushShape::Line, PushDecay::Power).z, 5 * std::exp(-0.4), 0.02));
    SystemDescription far = With(Push{PushShape::Point, PushDecay::Straight, 10, {1, 0, 0}}, 100, {0, 0, -40});
    CHECK(Near(After(far, 1)->velocity.z, 100, 1e-6)); // Out of its reach.
}

TEST_CASE("rules: wind blows in the direction of the world, with the scale of the model")
{
    for (const bool stays : {true, false})
    {
        SystemDescription s = With(Wind(), 1);
        s.staysInWorld = stays;
        auto copy = CopyOf({s});
        REQUIRE(copy);
        StepInput input = For(1.0 / 60);
        input.wind = {0, 0.5f, 0};
        input.model.scale = 2;
        const float side[9] = {1, 0, 0, 0, 0, -1, 0, 1, 0}; // What was up points to -y.
        std::copy(side, side + 9, input.model.turned);
        for (int i = 0; i < 60; ++i)
            copy->Step(input);
        const Particle p = copy->Look(0, 0);
        CHECK(Near(p.velocity.y, 2 * (-100 + 50 * p.age), 0.1));
        CHECK(Near(p.velocity.z, 0, 0.1));
    }
}

TEST_CASE("rules: wind keeps its direction for particles that move with a model that is turned around")
{
    SystemDescription s = With(Wind(), 1);
    s.staysInWorld = false;
    auto copy = CopyOf({s});
    REQUIRE(copy);
    StepInput input = For(1.0 / 60);
    input.wind = {0, 0.5f, 0};
    const float around[9] = {0, -1, 0, 1, 0, 0, 0, 0, 1}; // A quarter around z.
    std::copy(around, around + 9, input.model.turned);
    for (int i = 0; i < 60; ++i)
        copy->Step(input);
    const Particle p = copy->Look(0, 0);
    CHECK(Near(p.velocity.x, 0, 0.1) && Near(p.velocity.y, 50 * p.age, 0.1));
}

TEST_CASE("rules: particles bounce off both sides of a rectangle, and beside it they fly on")
{
    Bounce wall;
    wall.width = 50;
    wall.height = 1000;
    for (const float turned : {1.0f, -1.0f})
        for (const int rate : {5, 60, 144})
        {
            wall.alongWidth = {turned, 0, 0};
            wall.bounce = 0.5f;
            SystemDescription s = With(wall, 0, {0, 0, 100});
            const auto p = After(s, 1.5, rate); // It comes there when it is 1 s old, with 100 a second.
            REQUIRE(p);
            CHECK(Near(p->velocity.z, -50, 1e-3));
            CHECK(Near(p->place[2], 100 - 50 * (p->age - 1), 0.05));
            s.source.place.at[0] = 26; // Half of the width is 25.
            CHECK(Near(After(s, 1.5, rate)->velocity.z, 100, 1e-3));
            s.source.place.at[0] = 24;
            CHECK(Near(After(s, 1.5, rate)->velocity.z, -50, 1e-3));
        }
    // The whole speed gets less, also along the rectangle.
    wall.width = 1000;
    SystemDescription slanted = With(wall, 0, {0, 0, 80});
    slanted.source.numbers.angleFromUp = 0.5f;
    const auto p = After(slanted, 1.5);
    CHECK(p && Near(p->velocity.x, 100 * std::sin(0.5) / 2, 0.01) &&
          Near(p->velocity.z, -100 * std::cos(0.5) / 2, 0.01));
    // One that ends its particles.
    wall.ends = true;
    auto copy = CopyOf({With(wall, 0, {0, 0, 100})});
    REQUIRE(copy);
    Run(*copy, 3, 60);
    CHECK(copy->Living(0) == 20 || copy->Living(0) == 19);
}

TEST_CASE("rules: what falls on a floor stays on it")
{
    for (const float bounce : {0.0f, 0.4f, 0.9f})
        for (const int rate : {2, 30, 144})
        {
            Bounce floor;
            floor.width = floor.height = 1000;
            floor.bounce = bounce;
            SystemDescription s = With(floor, 0, {0, 0, -50});
            Rule pull{Pull{{0, 0, -1}, 0, false}, {}};
            pull.start.strength = 200;
            s.rules.insert(s.rules.begin() + 1, pull);
            s.source.numbers.life = 30;
            s.births.once = true;
            auto copy = CopyOf({s});
            REQUIRE(copy);
            for (int i = 0; i < 25 * rate; ++i)
            {
                copy->Step(For(1.0 / rate));
                for (std::size_t k = 0; k < copy->Living(0); ++k)
                    CHECK(copy->Look(0, k).place[2] >= -50);
            }
            if (bounce < 0.5f)
                CHECK(copy->Look(0, 0).place[2] < -49);
        }
}

TEST_CASE("rules: a particle takes part of the speed of what carries it, as long as that lasts")
{
    for (const float part : {0.0f, 0.5f, 1.0f})
    {
        auto copy = CopyOf({With(SpeedOfCarrier{part})});
        REQUIRE(copy);
        StepInput input = For(1.0 / 60);
        copy->Step(For(0));
        for (int i = 1; i <= 60; ++i)
        {
            input.model.at[0] = 100.0 * i / 60;
            copy->Step(input);
        }
        const Particle p = copy->Look(0, 0);
        CHECK(Near(p.velocity.x, 100 * part, 0.1));
        CHECK(Near(p.place[0], 100 * 0.05 + 100 * part * p.age, 0.1));
        copy->Step(For(0)); // In a menu it says the same.
        input.seconds = 0;
        copy->Step(input);
        CHECK(Near(copy->Look(0, 0).velocity.x, 100 * part, 0.1));
        input.seconds = 0.1;
        copy->Step(input); // The carrier stands still.
        copy->Step(input);
        CHECK(Near(copy->Look(0, 0).velocity.x, 0, 0.1));
    }
}

TEST_CASE("rules: a system of half the size takes over half the speed of the carrier")
{
    auto copy = CopyOf({With(SpeedOfCarrier{1})});
    REQUIRE(copy);
    StepInput input = For(1.0 / 60);
    input.model.scale = 0.5f;
    StepInput begin = input;
    begin.seconds = 0;
    copy->Step(begin);
    for (int i = 1; i <= 60; ++i)
    {
        input.model.at[0] = 100.0 * i / 60;
        copy->Step(input);
    }
    CHECK(Near(copy->Look(0, 0).velocity.x, 50, 0.1));
}

TEST_CASE("rules: particles that move with the model take the speed of the carrier on top of that")
{
    SystemDescription s = With(SpeedOfCarrier{1});
    s.staysInWorld = false;
    auto copy = CopyOf({s});
    REQUIRE(copy);
    StepInput input = For(1.0 / 60);
    // Turned, and twice as large: then it takes over twice as much.
    const float turned[9] = {0, -1, 0, 1, 0, 0, 0, 0, 1};
    std::copy(turned, turned + 9, input.model.turned);
    input.model.scale = 2;
    StepInput begin = input;
    begin.seconds = 0;
    copy->Step(begin);
    for (int i = 1; i <= 60; ++i)
    {
        input.model.at[0] = 100.0 * i / 60;
        copy->Step(input);
    }
    const Particle p = copy->Look(0, 0);
    CHECK(Near(p.velocity.x, 200, 0.2) && Near(p.velocity.y, 0, 0.1));
    CHECK(Near(p.place[0], 100 + 200 * p.age, 0.2) && Near(p.place[1], 0, 0.1));
}

TEST_CASE("rules: who ends leaves others")
{
    LeaveOthers leave;
    leave.generations = 1;
    leave.life = 1;
    SystemDescription s = With(leave);
    for (const int rate : {10, 60, 144})
    {
        auto copy = CopyOf({s});
        REQUIRE(copy);
        Run(*copy, 3.02, rate);
        CHECK_EQ(copy->Living(0), 60U); // 40 and the 20 they left. Measured.
        std::size_t second = 0;
        for (std::size_t i = 0; i < copy->Living(0); ++i)
        {
            const Particle p = copy->Look(0, i);
            const bool left = p.life < 1.5f;
            second += left ? 1U : 0U;
            CHECK(Near(p.place[2], 100 * (p.age + (left ? 2 : 0)), 0.05));
        }
        CHECK_EQ(second, 20U);
    }
    // More of them, faster and to the side.
    leave.least = 2;
    leave.most = 4;
    leave.speedChaos = 0.5f;
    leave.directionChaos = 0.5f;
    auto wild = CopyOf({With(leave)});
    REQUIRE(wild);
    Run(*wild, 3.02, 60);
    CHECK(wild->Living(0) > 40 + 48 && wild->Living(0) < 40 + 72);
    for (std::size_t i = 0; i < wild->Living(0); ++i)
    {
        const Particle p = wild->Look(0, i);
        CHECK(Length(p.velocity) > 99.9 && Length(p.velocity) < 150.1 && p.velocity.z > -0.1f);
    }
    // None at all, and only some.
    leave.least = leave.most = 0;
    auto none = CopyOf({With(leave)});
    REQUIRE(none);
    Run(*none, 3.02, 60);
    CHECK_EQ(none->Living(0), 40U);
    // Growing is for its own generation only.
    leave.least = leave.most = 1;
    s = With(leave);
    s.rules.push_back({GrowAndShrink{1000, 0, 1, 0}, {}});
    auto grown = CopyOf({s});
    REQUIRE(grown);
    Run(*grown, 3.02, 60);
    for (std::size_t i = 0; i < grown->Living(0); ++i)
    {
        const Particle p = grown->Look(0, i);
        CHECK(p.life > 1.5f ? p.halfSide == 10 : p.halfSide < 0.02f);
    }
}

TEST_CASE("extremes: particles that leave others without end come to an end")
{
    LeaveOthers leave;
    leave.generations = 200;
    leave.least = 0;
    leave.most = std::numeric_limits<int>::max();
    leave.life = 0.001f;
    leave.lifeVariation = 0.0019f;
    SystemDescription s = With(leave);
    s.source.numbers.life = 0.01f;
    auto copy = CopyOf({s});
    REQUIRE(copy);
    for (int i = 0; i < 200; ++i)
    {
        copy->Step(For(i % 20 == 0 ? 15.0 : 1.0 / 60));
        CHECK(copy->Living(0) <= 200);
    }
}
