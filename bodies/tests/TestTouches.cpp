// What is told of touches, what may meet, zones, rays and moving shapes.
#include "Places.h"

using namespace places;

namespace
{
constexpr std::uint32_t PERSON = 1, THING = 2, SMOKE = 3;

class Rules final : public Meetings
{
public:
    bool MayMeet(const Named& one, const Named& other) const override
    {
        return (one.layer != SMOKE || other.layer == 0) && (other.layer != SMOKE || one.layer == 0);
    }
};

class NotLayer final : public Choice
{
public:
    explicit NotLayer(std::uint32_t which) : layer(which) {}
    bool Sees(const Named& body) const override { return body.layer != layer; }

private:
    std::uint32_t layer;
};

struct Count
{
    int begins = 0, ends = 0;
    std::vector<Touch> all;

    void Take(const World& world, BodyId one, BodyId other)
    {
        for (const Touch& touch : world.Touches())
        {
            const BodyId a = touch.one.who.body, b = touch.other.who.body;
            if (!((a == one && b == other) || (a == other && b == one)))
                continue;
            ++(touch.begins ? begins : ends);
            all.push_back(touch);
        }
    }
};
} // namespace

TEST_CASE("a hit is told once, with how hard, where and on what")
{
    World world;
    Body ground;
    Piece wood = Box({200, 200, 10}), stone = Box({200, 200, 10});
    wood.material = 9;
    wood.place.at.x = -200;
    stone.material = 4;
    stone.place.at.x = 200;
    ground.shape = Shape::Make({wood, stone}, Shape::For::Still);
    ground.place.at.z = -10;
    ground.user = 77;
    const BodyId floor = world.Add(ground);
    Piece lead = Box({5, 5, 5});
    lead.material = 6;
    Body body = Thing({lead}, {50, 20, 105});
    body.bounce = 0;
    body.user = 5;
    body.layer = THING;
    const BodyId id = world.Add(body);

    Count count;
    Steps(world, 300, [&] { count.Take(world, floor, id); });
    CHECK(!world.Read(id).awake); // And falling asleep is no end.
    CHECK_EQ(count.begins, 1);
    CHECK_EQ(count.ends, 0);
    REQUIRE(count.all.size() == 1);
    const Touch hit = count.all[0];
    const bool first = hit.one.who.body == id;
    const Touch::Side &its = first ? hit.one : hit.other, &under = first ? hit.other : hit.one;
    CHECK_EQ(its.who.user, 5u);
    CHECK_EQ(its.who.layer, THING);
    CHECK_EQ(its.material, 6u);
    CHECK_EQ(under.who.user, 77u);
    CHECK_EQ(under.part, 1u);
    CHECK_EQ(under.material, 4u);
    CHECK(hit.speed > 300 && hit.speed < 330); // The root of 2 x 515 x 100 is 321.
    CHECK(std::abs(its.speed.z + hit.speed) < 1);
    CHECK(Length(under.speed) < 0.001f);
    CHECK(std::abs(hit.away.z - (first ? 1.0f : -1.0f)) < 0.01f);
    CHECK(std::abs(hit.point.x - 50) < 6 && std::abs(hit.point.y - 20) < 6 && std::abs(hit.point.z) < 6);

    // It ends when it is taken off, put elsewhere or removed.
    CHECK(world.Put(id, {{50, 20, 300}, {}}));
    Steps(world, 5, [&] { count.Take(world, floor, id); });
    CHECK_EQ(count.ends, 1);
    CHECK(world.Wake(id));
    Steps(world, 120, [&] { count.Take(world, floor, id); });
    CHECK_EQ(count.begins, 2);
    world.Remove(id);
    Steps(world, 5, [&] { count.Take(world, floor, id); });
    CHECK_EQ(count.ends, 2);
    CHECK_EQ(count.all.back().begins, false);
    CHECK_EQ(first ? count.all.back().one.who.user : count.all.back().other.who.user, 5u);
}

TEST_CASE("a thing that rolls or slides is not told again and again")
{
    World world;
    const BodyId floor = AddStill(world, Floor(1000, 40));
    Piece roll;
    roll.kind = Piece::Kind::Capsule;
    roll.radius = 5;
    roll.ends[0] = {0, -15, 0};
    roll.ends[1] = {0, 15, 0};
    Body body = Thing({roll}, {-500, 0, 5.1f});
    body.speed = {150, 0, 0};
    const BodyId id = world.Add(body);
    Count count;
    Steps(world, 240, [&] { count.Take(world, floor, id); });
    CHECK_EQ(count.begins, 1);
    CHECK_EQ(count.ends, 0);
}

TEST_CASE("what passes close by did not touch")
{
    World world;
    const BodyId pole = AddStill(world, Box({5, 5, 100}));
    Body body = Thing({Box({2, 2, 2})}, {-300, 7.05f, 0});
    body.speed = {1200, 0, 0};
    const BodyId id = world.Add(body);
    Count count;
    Steps(world, 30, [&] { count.Take(world, pole, id); });
    CHECK_EQ(count.begins, 0);
    CHECK(world.Read(id).place.at.x > 200);
}

TEST_CASE("only what may meets")
{
    const Rules rules;
    Settings settings;
    settings.meetings = &rules;
    World world(settings);
    AddStill(world, Box({200, 200, 10}), {0, 0, -10});
    Body table = Thing({Box({40, 40, 10})}, {0, 0, 10.1f}, 50);
    table.layer = THING;
    world.Add(table);
    Body body = Thing({Box({5, 5, 5})}, {-20, 0, 60});
    body.layer = THING;
    const BodyId on = world.Add(body);
    body.place.at.x = 20;
    body.layer = SMOKE;
    const BodyId through = world.Add(body);
    Steps(world, 180);
    CHECK(std::abs(world.Read(on).place.at.z - 25) < 0.6f);
    CHECK(std::abs(world.Read(through).place.at.z - 5) < 0.6f);
}

TEST_CASE("a zone stops nothing and tells once who comes and who goes")
{
    World world;
    AddStill(world, Box({500, 500, 10}), {0, 0, -10});
    Body watch;
    watch.shape = Shape::Make({Box({30, 30, 30})}, Shape::For::Still);
    watch.place.at = {0, 0, 30};
    watch.zone = true;
    const BodyId zone = world.Add(watch);

    // A person, whom the game drives, and a thing that falls through it.
    Body person;
    Piece capsule;
    capsule.kind = Piece::Kind::Capsule;
    capsule.radius = 12;
    capsule.ends[0] = {0, 0, 12};
    capsule.ends[1] = {0, 0, 110};
    person.shape = Shape::Make({capsule}, Shape::For::Loose);
    person.motion = Motion::Driven;
    person.layer = PERSON;
    person.place.at = {-100, 0, 0};
    const BodyId walker = world.Add(person);
    const BodyId thing = world.Add(Thing({Box({5, 5, 5})}, {20, 20, 200}));

    Count walked, fell;
    float x = -100;
    Steps(world, 180,
          [&]
          {
              walked.Take(world, zone, walker);
              fell.Take(world, zone, thing);
              x = std::min(x + 3, 100.0f);
              CHECK(world.Drive(walker, {{x, 0, 0}, {}}));
          });
    CHECK_EQ(walked.begins, 1);
    CHECK_EQ(walked.ends, 1);
    CHECK_EQ(fell.begins, 1);
    CHECK_EQ(fell.ends, 0); // It lies in it, asleep.
    CHECK(!world.Read(thing).awake);
    CHECK(std::abs(world.Read(thing).place.at.z - 5) < 0.6f);
    REQUIRE(!walked.all.empty());
    CHECK(walked.all[0].zone);
    CHECK(!world.Ray({-100, -20, 40}, {100, -20, 40})); // No ray finds it.

    // Standing in it is no end.
    x = 0;
    Steps(world, 200,
          [&]
          {
              walked.Take(world, zone, walker);
              CHECK(world.Drive(walker, {{0, 0, 0}, {}}));
          });
    CHECK_EQ(walked.begins, 2);
    CHECK_EQ(walked.ends, 1);

    watch.weight = 1;
    CHECK(!world.Add(watch));
}

TEST_CASE("a person against a driven trap is told, and against a still wall not")
{
    World world;
    const BodyId wall = AddStill(world, Box({5, 50, 50}), {0, 0, 50});
    Body blade;
    blade.shape = Shape::Make({Box({5, 30, 5})}, Shape::For::Loose);
    blade.motion = Motion::Driven;
    blade.place.at = {-60, 0, 50};
    const BodyId trap = world.Add(blade);
    Body person = blade;
    person.shape = Shape::Make({Box({10, 10, 50})}, Shape::For::Loose);
    person.place.at = {-14, 0, 50}; // One in the wall.
    const BodyId walker = world.Add(person);
    Count hit, stood;
    float x = -60;
    Steps(world, 20,
          [&]
          {
              hit.Take(world, trap, walker);
              stood.Take(world, wall, walker);
              x += 3;
              CHECK(world.Drive(trap, {{x, 0, 50}, {}}));
          });
    CHECK_EQ(hit.begins, 1);
    CHECK_EQ(stood.begins, 0);
    REQUIRE(!hit.all.empty());
    CHECK(std::abs(hit.all[0].speed - 180) < 5);
}

TEST_CASE("touches are told in the same order each time")
{
    const auto run = []
    {
        World world;
        AddStill(world, Floor(300, 10));
        for (int i = 0; i < 60; ++i)
            world.Add(Thing({Box({5, 5, 5})}, {static_cast<float>(i % 6) * 9, static_cast<float>(i / 6) * 9,
                                               20 + static_cast<float>(i % 7) * 11}));
        std::vector<std::uint32_t> told;
        Steps(world, 90,
              [&]
              {
                  for (const Touch& touch : world.Touches())
                      told.insert(told.end(),
                                  {touch.one.who.body.value, touch.other.who.body.value, touch.begins ? 1u : 0u});
              });
        return told;
    };
    const auto first = run();
    CHECK(first.size() > 180);
    CHECK(first == run());
}

TEST_CASE("a ray finds the first thing, its side, piece and material")
{
    World world;
    Piece near = Box({5, 5, 5}), far = Box({5, 5, 5});
    near.place.at.x = 100;
    near.material = 3;
    far.place.at.x = 200;
    far.material = 8;
    Body body;
    body.shape = Shape::Make({far, near}, Shape::For::Still);
    body.user = 12;
    body.layer = THING;
    const BodyId id = world.Add(body);
    Found found = world.Ray({0, 0, 0}, {400, 0, 0});
    CHECK(found.who.body == id);
    CHECK_EQ(found.who.user, 12u);
    CHECK_EQ(found.part, 1u);
    CHECK_EQ(found.material, 3u);
    CHECK(std::abs(found.point.x - 95) < 0.1f);
    CHECK(std::abs(found.share - 95 / 400.0f) < 0.001f);
    CHECK(std::abs(found.away.x + 1) < 0.001f);
    found = world.Ray({150, 0, 0}, {400, 0, 0});
    CHECK_EQ(found.material, 8u);
    CHECK_EQ(world.Ray({100, 0, 0}, {400, 0, 0}).share, 0.0f); // It begins inside.
    CHECK(!world.Ray({0, 50, 0}, {400, 50, 0}));
    const NotLayer others(THING);
    CHECK(!world.Ray({0, 0, 0}, {400, 0, 0}, &others));
    CHECK(!world.Ray({0, 0, 0}, {0, 0, 0}));
    CHECK(!world.Ray({BAD, 0, 0}, {400, 0, 0}));

    // Triangles have two sides.
    AddStill(world, Floor(50, 5), {0, 0, -50});
    CHECK(std::abs(world.Ray({3, 7, 0}, {3, 7, -100}).away.z - 1) < 0.001f);
    CHECK(std::abs(world.Ray({3, 7, -100}, {3, 7, 0}).away.z + 1) < 0.001f);
    CHECK(std::abs(world.Ray({8, 2, -100}, {8, 2, 0}).away.z + 1) < 0.001f);
}

TEST_CASE("a moving shape finds what is in its way")
{
    World world;
    AddStill(world, Floor(200, 7));
    Piece ball;
    ball.kind = Piece::Kind::Sphere;
    ball.radius = 10;
    const Shape shape = Shape::Make({ball}, Shape::For::Loose);
    Found found = world.Sweep(shape, {{13, 4, 100}, {}}, {13, 4, -100});
    REQUIRE(static_cast<bool>(found));
    CHECK(std::abs(found.share - 90 / 200.0f) < 0.002f);
    CHECK(std::abs(found.away.z - 1) < 0.01f);
    CHECK(Length(Less(found.point, {13, 4, 0})) < 0.5f);
    CHECK(!world.Sweep(shape, {{13, 4, 100}, {}}, {13, 4, 20}));
    CHECK_EQ(world.Sweep(shape, {{13, 4, 5}, {}}, {13, 4, -100}).share, 0.0f);
    CHECK(!world.Sweep(Shape(), {{13, 4, 100}, {}}, {13, 4, -100}));
    CHECK(!world.Sweep(Shape::Make({Floor(20, 2)}, Shape::For::Still), {{0, 0, 100}, {}}, {0, 0, -100}));
}
