// What is told of touches, what may meet, zones, rays and moving shapes.
#include "Man.h"

#include <map>
#include <random>
#include <set>
#include <utility>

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

namespace
{
Body Watcher(Vec half, Vec at)
{
    Body zone;
    zone.shape = Shape::Make({Box(half)}, Shape::For::Still);
    zone.place.at = at;
    zone.zone = true;
    return zone;
}

Body Person(Vec at)
{
    Piece capsule;
    capsule.kind = Piece::Kind::Capsule;
    capsule.radius = 20;
    capsule.ends[0] = {0, 0, 20};
    capsule.ends[1] = {0, 0, 110};
    Body person;
    person.shape = Shape::Make({capsule}, Shape::For::Loose);
    person.motion = Motion::Driven;
    person.layer = PERSON;
    person.place.at = at;
    return person;
}
} // namespace

TEST_CASE("a zone sees who sleeps or stands still in it, from its first step on")
{
    World world;
    const BodyId floor = AddStill(world, Box({500, 500, 10}), {0, 0, -10});
    Body stone = Thing({Box({5, 5, 5})}, {20, 20, 5});
    stone.awake = false;
    const BodyId sleeps = world.Add(stone), walker = world.Add(Person({-10, 0, 0}));
    stone.place.at.x = 90;
    const BodyId outside = world.Add(stone);
    Steps(world, 10);
    const BodyId zone = world.Add(Watcher({40, 40, 30}, {0, 0, 30})),
                 second = world.Add(Watcher({40, 40, 30}, {5, 0, 30}));

    CHECK(world.Step());
    Count stoneIn, walkerIn, none;
    const auto take = [&]
    {
        stoneIn.Take(world, zone, sleeps);
        walkerIn.Take(world, zone, walker);
        for (const BodyId other : {outside, floor, second})
            none.Take(world, zone, other);
    };
    take();
    CHECK_EQ(stoneIn.begins, 1);
    CHECK_EQ(walkerIn.begins, 1);
    REQUIRE(!walkerIn.all.empty());
    CHECK(walkerIn.all[0].zone);
    CHECK_EQ(walkerIn.all[0].speed, 0.0f);

    // Minutes later nothing was told again.
    Steps(world, 7200, take);
    CHECK(!world.Read(sleeps).awake);
    CHECK_EQ(stoneIn.begins + walkerIn.begins, 2);
    CHECK_EQ(stoneIn.ends + walkerIn.ends, 0);

    // Taken out, put back, and gone for good.
    CHECK(world.TakeOut(walker));
    Steps(world, 1, take);
    CHECK_EQ(walkerIn.ends, 1);
    CHECK(world.PutBack(walker));
    Steps(world, 5, take);
    CHECK_EQ(walkerIn.begins, 2);
    world.Remove(sleeps);
    Steps(world, 1, take);
    CHECK_EQ(stoneIn.ends, 1);
    world.Remove(zone);
    Steps(world, 1, take);
    CHECK_EQ(walkerIn.ends, 2);
    CHECK_EQ(none.begins, 0);
    Steps(world, 5, take);
    CHECK_EQ(walkerIn.begins, 2);
}

TEST_CASE("a zone may grow, be put elsewhere and hang on something that swings")
{
    World world;
    Body stone = Thing({Box({5, 5, 5})}, {60, 0, 0});
    stone.awake = false;
    const BodyId id = world.Add(stone);
    Body watch = Watcher({20, 20, 20}, {0, 0, 0});
    const BodyId zone = world.Add(watch);
    Count in;
    const auto after = [&](int steps) { Steps(world, steps, [&] { in.Take(world, zone, id); }); };
    after(3);
    CHECK_EQ(in.begins, 0);
    CHECK(world.SetSize(zone, 3));
    after(1);
    CHECK_EQ(in.begins, 1);
    CHECK(world.SetSize(zone, 1));
    after(1);
    CHECK_EQ(in.ends, 1);
    CHECK(world.Put(zone, {{50, 0, 0}, {}}));
    after(1);
    CHECK_EQ(in.begins, 2);
    CHECK(world.Put(zone, {{-100, 0, 0}, {}}));
    after(1);
    CHECK_EQ(in.ends, 2);

    // It swings past the stone and back, and the stone sleeps on.
    watch.motion = Motion::Driven;
    const BodyId swings = world.Add(watch);
    Count swung;
    float round = 0;
    Steps(world, 240,
          [&]
          {
              swung.Take(world, swings, id);
              round += 6.2831853f / 240;
              CHECK(world.Drive(swings, {{150 * std::sin(round), 0, 0}, {}}));
          });
    CHECK_EQ(swung.begins, 2);
    CHECK_EQ(swung.ends, 2);
    CHECK(!world.Read(id).awake);
}

TEST_CASE("who may be in a zone may change at any time")
{
    struct Changing final : Meetings
    {
        bool yes = true;
        bool MayMeet(const Named&, const Named&) const override { return yes; }
    } rules;
    Settings settings;
    settings.meetings = &rules;
    World world(settings);
    const BodyId walker = world.Add(Person({0, 0, 0})), zone = world.Add(Watcher({40, 40, 40}, {0, 0, 40}));
    Count in;
    const auto after = [&](int steps) { Steps(world, steps, [&] { in.Take(world, zone, walker); }); };
    after(1);
    CHECK_EQ(in.begins, 1);
    rules.yes = false;
    after(1);
    CHECK_EQ(in.ends, 1);
    after(5);
    rules.yes = true;
    after(1);
    CHECK_EQ(in.begins, 2);
    CHECK_EQ(in.ends, 1);
}

TEST_CASE("who stands at the edge of a zone does not come in again and again")
{
    World world;
    const BodyId walker = world.Add(Person({0, 0, 0})), zone = world.Add(Watcher({40, 40, 40}, {59.98f, 0, 40}));
    Count in;
    float breath = 0;
    Steps(world, 200,
          [&]
          {
              in.Take(world, zone, walker);
              breath += 0.3f;
              CHECK(world.Drive(walker, {{0.05f * std::sin(breath), 0, 0}, {}}));
          });
    CHECK_EQ(in.begins, 1);
    CHECK_EQ(in.ends, 0);
}

TEST_CASE("a zone of triangles sees who touches them, their rounding too")
{
    World world;
    Piece plate = Floor(50, 5);
    plate.rounding = 0.7f;
    Body watch;
    watch.shape = Shape::Make({plate}, Shape::For::Still);
    watch.zone = true;
    const BodyId zone = world.Add(watch);
    Body stone = Thing({Box({5, 5, 5})}, {10, 10, 5.5f});
    stone.awake = false;
    const BodyId on = world.Add(stone);
    stone.place.at = {-20, 10, 6.5f};
    const BodyId above = world.Add(stone);
    Count in, high;
    Steps(world, 3,
          [&]
          {
              in.Take(world, zone, on);
              high.Take(world, zone, above);
          });
    CHECK_EQ(in.begins, 1);
    CHECK_EQ(high.begins, 0);
}

TEST_CASE("a ray finds a zone only for who asks for it")
{
    struct Zones final : Choice
    {
        bool Sees(const Named&) const override { return true; }
        bool SeesZone(const Named& zone) const override { return zone.layer == SMOKE; }
    } zones;
    World world;
    Body watch = Watcher({10, 10, 10}, {100, 0, 0});
    watch.layer = SMOKE;
    const BodyId smoke = world.Add(watch);
    watch.layer = THING;
    watch.place.at.x = 50;
    world.Add(watch);
    const BodyId wall = AddStill(world, Box({10, 10, 10}), {200, 0, 0});
    CHECK(world.Ray({0, 0, 0}, {300, 0, 0}).who.body == wall);
    const NotLayer others(THING);
    CHECK(world.Ray({0, 0, 0}, {300, 0, 0}, &others).who.body == wall);
    std::vector<Found> all;
    world.RayThrough({0, 0, 0}, {300, 0, 0}, all, &zones);
    REQUIRE(all.size() == 2);
    CHECK(all[0].who.body == smoke && all[0].zone);
    CHECK(all[1].who.body == wall && !all[1].zone);
    CHECK(world.Sweep(Shape::Make({Box({2, 2, 2})}, Shape::For::Loose), {}, {300, 0, 0}, &zones).zone);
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
    CHECK_EQ(world.Ray({100, 0, 0}, {400, 0, 0}).material, 8u); // It begins inside the near one.
    CHECK(!world.Ray({200, 0, 0}, {400, 0, 0}));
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

TEST_CASE("a ray meets a triangle from its front only")
{
    const auto one = [](const std::vector<Vec>& fronts, std::string* wrong = nullptr)
    {
        Piece mesh;
        mesh.kind = Piece::Kind::Mesh;
        mesh.points = {{-50, -50, 0}, {50, -50, 0}, {0, 50, 0}};
        mesh.corners = {0, 1, 2};
        mesh.fronts = fronts;
        return Shape::Make({mesh}, Shape::For::Still, wrong);
    };
    const auto meets = [&](const std::vector<Vec>& fronts, Vec from, Vec to, Turn turn = {})
    {
        World world;
        Body body;
        body.shape = one(fronts);
        body.place.turn = turn;
        const BodyId id = world.Add(body);
        CHECK(world.SetSize(id, 2));
        const Found found = world.Ray(from, to);
        CHECK(!found || (std::abs(found.away.z - (from.z > to.z ? 1.0f : -1.0f)) < 0.001f));
        // The rest of the world is stopped from both sides.
        Piece ball;
        ball.kind = Piece::Kind::Sphere;
        ball.radius = 3;
        CHECK(static_cast<bool>(world.Sweep(Shape::Make({ball}, Shape::For::Loose), {from, {}}, to)));
        return static_cast<bool>(found);
    };
    const Vec up{0, 0, 40}, down{0, 0, -40};
    CHECK(meets({}, up, down) && meets({}, down, up));
    CHECK(meets({{0, 0, 0}}, up, down) && meets({{0, 0, 0}}, down, up));
    CHECK(meets({{0, 0, 7}}, up, down) && !meets({{0, 0, 7}}, down, up));
    CHECK(!meets({{0, 0, -1}}, up, down) && meets({{0, 0, -1}}, down, up));
    // The body lies on its head, and its front with it.
    CHECK(!meets({{0, 0, 1}}, up, down, About({1, 0, 0}, 180)) && meets({{0, 0, 1}}, down, up, About({1, 0, 0}, 180)));
    // The front leans, and this ray runs with it although it comes from above.
    CHECK(meets({{-3, 0, 1}}, {-20, 0, 5}, {20, 0, -5}));
    CHECK(!meets({{3, 0, 1}}, {-20, 0, 5}, {20, 0, -5}));

    std::string wrong;
    CHECK(!one({{0, 0, 1}, {0, 0, 1}}, &wrong) && !wrong.empty());
    CHECK(!one({{0, BAD, 1}}, &wrong) && !wrong.empty());
}

TEST_CASE("rays find what one finds by hand")
{
    std::mt19937 dice(3);
    const auto any = [&](float most) { return (static_cast<float>(dice() % 20001) / 10000 - 1) * most; };
    const auto point = [&](float most)
    {
        const float x = any(most), y = any(most), z = any(most);
        return Vec{x, y, z};
    };
    const auto cross = [](Vec a, Vec b)
    { return Vec{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; };
    const auto dot = [](Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; };

    Piece mesh;
    mesh.kind = Piece::Kind::Mesh;
    mesh.place = {{5, -8, 3}, About({1, 2, 3}, 50)};
    for (std::uint32_t t = 0; t < 150; ++t)
    {
        const Vec middle = point(100);
        for (std::uint32_t c = 0; c < 3; ++c)
        {
            const Vec off = point(40);
            mesh.points.push_back({middle.x + off.x, middle.y + off.y, middle.z + off.z});
            mesh.corners.push_back(t * 3 + c);
        }
        mesh.fronts.push_back(t % 10 == 0 ? Vec() : point(1));
    }
    Body body;
    body.shape = Shape::Make({mesh}, Shape::For::Still);
    body.place = {{-20, 30, 10}, About({2, -1, 1}, 110)};
    World world;
    world.Add(body);
    const auto placed = [&](Vec v, bool turnOnly)
    {
        for (const Place& place : {mesh.place, body.place})
        {
            v = Rotate(place.turn, v);
            if (!turnOnly)
                v = {v.x + place.at.x, v.y + place.at.y, v.z + place.at.z};
        }
        return v;
    };

    int met = 0, passed = 0, differs = 0;
    std::vector<Found> all;
    for (int i = 0; i < 2000; ++i)
    {
        const Vec from = point(150), to = point(150), way = Less(to, from);
        float nearest = 2;
        for (size_t t = 0; t < mesh.fronts.size(); ++t)
        {
            const Vec a = placed(mesh.points[t * 3], false), ab = Less(placed(mesh.points[t * 3 + 1], false), a),
                      ac = Less(placed(mesh.points[t * 3 + 2], false), a);
            const Vec p = cross(way, ac), s = Less(from, a), q = cross(s, ab);
            const float size = dot(ab, p), u = dot(s, p) / size, v = dot(way, q) / size, share = dot(ac, q) / size;
            if (!(u >= 0 && v >= 0 && u + v <= 1 && share >= 0 && share <= 1))
                continue;
            const Vec front = placed(mesh.fronts[t], true);
            if (Length(front) > 0 && dot(front, way) >= 0)
                ++passed;
            else
                nearest = std::min(nearest, share);
        }
        const Found found = world.Ray(from, to);
        met += nearest <= 1;
        differs += static_cast<bool>(found) != (nearest <= 1) ||
                   (found && std::abs(found.share - nearest) * Length(way) > 0.01f);
        world.RayThrough(from, to, all);
        differs += all.size() != (found ? 1u : 0u) || (found && all[0].share != found.share); // It is one piece.
    }
    CHECK(met > 500);
    CHECK(passed > 500);
    CHECK(differs <= 2); // Through an edge both may be right.
}

TEST_CASE("the same triangle twice stops rays from the front of each")
{
    Piece mesh;
    mesh.kind = Piece::Kind::Mesh;
    mesh.points = {{-50, -50, 0}, {50, -50, 0}, {0, 50, 0}};
    mesh.corners = {0, 1, 2, 2, 1, 0};
    for (const float second : {1.0f, -1.0f})
    {
        mesh.fronts = {{0, 0, 1}, {0, 0, second}};
        World world;
        AddStill(world, mesh);
        CHECK(static_cast<bool>(world.Ray({0, 0, 9}, {0, 0, -9})));
        CHECK_EQ(static_cast<bool>(world.Ray({0, 0, -9}, {0, 0, 9})), second < 0);
    }
}

TEST_CASE("a ray that begins inside a solid piece does not meet that piece")
{
    Piece ball, capsule, cylinder, hull;
    ball.kind = Piece::Kind::Sphere;
    capsule.kind = Piece::Kind::Capsule;
    cylinder.kind = Piece::Kind::Cylinder;
    ball.radius = capsule.radius = cylinder.radius = 10;
    capsule.ends[0] = cylinder.ends[0] = {0, 0, -10};
    capsule.ends[1] = cylinder.ends[1] = {0, 0, 10};
    hull.kind = Piece::Kind::Hull;
    for (int corner = 0; corner < 8; ++corner)
        hull.points.push_back({corner & 1 ? 10.0f : -10.0f, corner & 2 ? 10.0f : -10.0f, corner & 4 ? 10.0f : -10.0f});
    for (const Piece& piece : {ball, Box({10, 10, 10}), capsule, cylinder, hull})
    {
        World world;
        const BodyId near = AddStill(world, piece), far = AddStill(world, piece, {100, 0, 0});
        CHECK(world.Ray({-50, 1, 2}, {200, 1, 2}).who.body == near);
        CHECK(world.Ray({3, 1, 2}, {200, 1, 2}).who.body == far);
        CHECK(!world.Ray({103, 1, 2}, {200, 1, 2}));
        CHECK(!world.Ray({3, 1, 2}, {5, 1, 2}));
    }
}

TEST_CASE("everything on the way comes from near to far, each piece once")
{
    World world;
    Body wall;
    Piece a = Box({5, 5, 5}), b = Box({5, 5, 5});
    a.place.at.x = 300;
    b.place.at.x = 100;
    b.material = 4;
    wall.shape = Shape::Make({a, b}, Shape::For::Still);
    const BodyId both = world.Add(wall);
    Body thing = Thing({Box({5, 5, 5})}, {200, 0, 0});
    thing.awake = false;
    thing.layer = THING;
    const BodyId loose = world.Add(thing);
    Piece bend; // A ray meets both of its triangles.
    bend.kind = Piece::Kind::Mesh;
    bend.points = {{0, -50, -50}, {0, 50, -50}, {0, 0, 50}, {20, -50, -50}, {20, 50, -50}, {20, 0, 50}};
    bend.corners = {3, 4, 5, 0, 1, 2};
    const BodyId sheets = AddStill(world, bend, {150, 0, 0});

    Piece ball;
    ball.kind = Piece::Kind::Sphere;
    ball.radius = 2;
    const Shape shape = Shape::Make({ball}, Shape::For::Loose);
    const NotLayer others(THING);
    std::vector<Found> all(7);
    for (const bool sweep : {false, true})
    {
        const auto look = [&](Vec from, Vec to, const Choice* choice)
        {
            if (sweep)
                world.SweepThrough(shape, {from, {}}, to, all, choice);
            else
                world.RayThrough(from, to, all, choice);
        };
        const float early = sweep ? 2.0f : 0.0f;
        look({0, 0, 0}, {400, 0, 0}, nullptr);
        REQUIRE(all.size() == 4);
        const BodyId whose[] = {both, sheets, loose, both};
        const std::uint32_t parts[] = {1, 0, 0, 0};
        const float at[] = {95, 150, 195, 295};
        for (size_t i = 0; i < 4; ++i)
        {
            CHECK(all[i].who.body == whose[i]);
            CHECK_EQ(all[i].part, parts[i]);
            CHECK(std::abs(all[i].share * 400 - at[i] + early) < 0.1f);
            CHECK(std::abs(all[i].point.x - at[i]) < 0.1f);
            CHECK(std::abs(all[i].away.x + 1) < 0.01f);
        }
        CHECK_EQ(all[0].material, 4u);
        look({400, 0, 0}, {0, 0, 0}, &others);
        REQUIRE(all.size() == 3);
        CHECK(all[0].who.body == both && all[1].who.body == sheets && all[2].who.body == both);
        look({0, 90, 0}, {400, 90, 0}, nullptr);
        CHECK(all.empty());
        look({0, BAD, 0}, {400, 0, 0}, nullptr);
        CHECK(all.empty());
    }
}

TEST_CASE("a shape that touches something is stopped only when it goes further in")
{
    Piece ball, capsule, box = Box({6, 9, 10});
    ball.kind = Piece::Kind::Sphere;
    capsule.kind = Piece::Kind::Capsule;
    ball.radius = 10;
    capsule.radius = 6;
    capsule.ends[0] = {0, 0, -4};
    capsule.ends[1] = {0, 0, 4};
    std::mt19937 dice(5);
    const auto any = [&](float most) { return (static_cast<float>(dice() % 20001) / 10000 - 1) * most; };
    for (const bool triangles : {true, false})
        for (const Piece& piece : {ball, capsule, box})
        {
            World world;
            AddStill(world, triangles ? Floor(400, 40) : Box({400, 400, 10}), {0, 0, triangles ? 0.0f : -10.0f});
            const Shape shape = Shape::Make({piece}, Shape::For::Loose);
            int leaves = 0, slides = 0, enters = 0;
            for (int i = 0; i < 200; ++i)
            {
                const float deep = 0.05f + 0.45f * static_cast<float>(i % 10) / 9; // All are 10 high.
                const Place from{{any(100), any(100), 10 - deep}, {}};
                const Vec aside{any(100), any(100), 0};
                const auto stops = [&](float up) {
                    return static_cast<bool>(
                        world.Sweep(shape, from, {from.at.x + aside.x, from.at.y + aside.y, from.at.z + up}));
                };
                leaves += stops(5 + std::abs(any(100)));
                slides += stops(0);
                const Vec down{from.at.x + aside.x, from.at.y + aside.y, from.at.z - 5 - std::abs(any(100))};
                const Found found = world.Sweep(shape, from, down);
                enters += found && found.share == 0 && found.away.z > 0.99f;
            }
            CHECK_EQ(leaves, 0);
            CHECK_EQ(slides, 0);
            CHECK_EQ(enters, 200);
        }
}

// Only what changed is looked at again, so this does everything that can change something, at random, and works out by
// hand who must be in and who must be out.
TEST_CASE("a zone misses nobody, whatever happens to him or to the zone")
{
    class Some final : public Meetings
    {
    public:
        bool MayMeet(const Named& one, const Named& other) const override
        {
            return apart.count({std::min(one.user, other.user), std::max(one.user, other.user)}) == 0;
        }
        std::set<std::pair<std::uint64_t, std::uint64_t>> apart;
    };
    struct One
    {
        BodyId body;
        Vec at;
        float size = 1;
        bool there = true, large = false;
    };
    Some some;
    Settings settings;
    settings.meetings = &some;
    World world(settings);
    std::mt19937 dice(11);
    const auto any = [&](float most) { return static_cast<float>(dice() % 2001) * 0.001f * most - most; };
    const auto place = [&] { return Vec{any(60), any(60), any(20)}; };
    const auto ball = [](bool large)
    {
        Piece piece;
        piece.kind = Piece::Kind::Sphere;
        piece.radius = large ? 12.0f : 5.0f;
        return Shape::Make({piece}, Shape::For::Loose);
    };
    std::vector<One> zones(6), guests(12);
    const auto add = [&](One& one, bool zone, size_t number)
    {
        Body body;
        one = One();
        one.at = place();
        body.shape = zone ? Shape::Make({Box({15, 15, 15})}, Shape::For::Loose) : ball(false);
        body.motion = zone && number % 2 ? Motion::Still : Motion::Driven;
        body.zone = zone;
        body.user = number + (zone ? 100 : 0);
        body.place.at = one.at;
        one.body = world.Add(body);
    };
    for (size_t i = 0; i < zones.size(); ++i)
        add(zones[i], true, i);
    for (size_t i = 0; i < guests.size(); ++i)
        add(guests[i], false, i);

    std::map<std::pair<std::uint32_t, std::uint32_t>, bool> in; // As it was told.
    int wrong = 0, twice = 0, inside = 0, still = 0;
    for (int step = 0; step < 6000; ++step)
    {
        const bool calm = step / 100 % 4 == 3; // Now and then nothing happens for a while.
        for (int k = calm ? 0 : static_cast<int>(dice() % 4); k > 0; --k)
        {
            const bool zone = dice() % 5 == 0;
            const size_t number = dice() % (zone ? zones.size() : guests.size());
            One& one = zone ? zones[number] : guests[number];
            switch (dice() % 9)
            {
            case 0:
                world.Remove(one.body);
                add(one, zone, number);
                break;
            case 1:
                one.there = false;
                world.TakeOut(one.body);
                break;
            case 2:
            case 3:
                one.there = true;
                world.PutBack(one.body);
                break;
            case 4:
                one.size = 1 + any(0.5f);
                CHECK(world.SetSize(one.body, one.size));
                break;
            case 5:
                if (zone)
                    break;
                one.large = !one.large;
                CHECK(world.SetShape(one.body, ball(one.large)));
                break;
            case 6:
            {
                const std::pair<std::uint64_t, std::uint64_t> pair(dice() % guests.size(), 100 + dice() % zones.size());
                if (some.apart.erase(pair) == 0)
                    some.apart.insert(pair);
                break;
            }
            case 7:
                one.at = {one.at.x + any(3), one.at.y + any(3), one.at.z + any(3)};
                CHECK(world.Put(one.body, {one.at, {}}));
                break;
            default:
                one.at = place();
                CHECK(world.Put(one.body, {one.at, {}}, dice() % 2 ? Others::Wake : Others::Sleep));
            }
        }
        Steps(world, 1);
        for (const Touch& touch : world.Touches())
        {
            if (!touch.zone)
                continue;
            const bool first = touch.one.who.user >= 100;
            bool& is = in[{(first ? touch.one : touch.other).who.body.value,
                           (first ? touch.other : touch.one).who.body.value}];
            twice += is == touch.begins;
            is = touch.begins;
        }
        still += calm && !world.Touches().empty();
        for (size_t z = 0; z < zones.size(); ++z)
            for (size_t g = 0; g < guests.size(); ++g)
            {
                const One &zone = zones[z], &guest = guests[g];
                const Vec way = Less(guest.at, zone.at);
                const auto out = [&](float d) { return std::max(std::abs(d) - 15 * zone.size, 0.0f); };
                const float far =
                    Length({out(way.x), out(way.y), out(way.z)}) - (guest.large ? 12.0f : 5.0f) * guest.size;
                const bool may = zone.there && guest.there && some.apart.count({g, 100 + z}) == 0;
                const bool is = in[{zone.body.value, guest.body.value}];
                wrong += (is && (!may || far > 0.15f)) || (!is && may && far < -0.05f);
                inside += is;
            }
    }
    CHECK_EQ(wrong, 0);
    CHECK_EQ(twice, 0);
    CHECK(inside > 5000);
    CHECK(still < 20); // At the first calm step only.
}
