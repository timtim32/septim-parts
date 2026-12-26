// Somebody walks into a thing that lies on a floor: it is pushed ahead, and into the floor.
#include "Places.h"

#include <Jolt/Jolt.h>

#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSettings.h>

using namespace places;

namespace
{
constexpr float PUSHED = 399; // Units a second. [measured]

struct Row
{
    float forward, up, spin, way;
};

// How far ahead the middle of a body is. Its place goes round that.
float Ahead(const State& state, const Vec& middle)
{
    const Turn& t = state.place.turn;
    return state.place.at.y + 2 * (t.x * t.y + t.w * t.z) * middle.x + (1 - 2 * (t.x * t.x + t.z * t.z)) * middle.y +
           2 * (t.y * t.z - t.w * t.x) * middle.z;
}

// Lies still on a box, or on triangles, and is given a speed. Tells how it goes in each step after that.
std::vector<Row> Pushed(Body body, float forward, float down, int steps, bool triangles = false, float spin = 0,
                        float lifted = 0)
{
    World world;
    if (triangles)
        AddStill(world, Floor(1000, 5));
    else
        AddStill(world, Box({1000, 1000, 64}), {0, 0, -64});
    const BodyId id = world.Add(body);
    Steps(world, 60);
    Place place = world.Read(id).place;
    place.at.z += lifted;
    if (lifted > 0)
        CHECK(world.Put(id, place));
    CHECK(world.SetSpeed(id, {0, forward, -down}, {-spin, 0, 0}));
    std::vector<Row> rows;
    const Vec middle = body.middle;
    float from = Ahead(world.Read(id), middle);
    Steps(world, steps,
          [&]
          {
              const State now = world.Read(id);
              rows.push_back({now.speed.y, now.speed.z, Length(now.spin), Ahead(now, middle) - from});
              from = Ahead(now, middle);
          });
    return rows;
}

// With its axis across the way it is pushed, and its place as high as its axis.
Body Lying()
{
    Body cloth = Cloth();
    cloth.place = {{0, 0, THICK}, Then(About({0, 0, 1}, 90), About({0, 1, 0}, 90))};
    return cloth;
}
} // namespace

// What the roll got from somebody who runs into it, and how it goes in the game after that, at 60 and at 144 pictures a
// second. [measured] The limits leave the room of the describing side's page. Not looked at is how fast it comes up: 72
// here and 23 in the game, because of the bounce that BEHAVIOUR.md gives.
TEST_CASE("a push goes on for one step before the floor brakes it")
{
    struct Kind
    {
        float forward, down, spin, first, firstSpin, second, secondSpin;
    };
    for (const Kind& kind : {Kind{399, 255, 1, 396, 2, 310, 35}, Kind{388, 248, 17, 384, 18, 301, 50}})
        for (const bool triangles : {false, true})
        {
            // Its middle was 6.3 above the floor.
            const std::vector<Row> rows =
                Pushed(Lying(), kind.forward, kind.down, 30, triangles, kind.spin, 6.3f - THICK);
            CHECK(rows[0].forward >= kind.first - 16 && rows[0].forward <= kind.first + 4);
            CHECK(rows[0].way >= kind.first / 60 - 0.3f && rows[0].way <= kind.first / 60 + 0.1f);
            CHECK(rows[0].spin < 20);
            CHECK(rows[1].forward >= kind.second - 15 && rows[1].forward <= kind.second + 5);
            CHECK(rows[1].spin >= kind.secondSpin - 5 && rows[1].spin <= kind.secondSpin + 20);
            for (std::size_t i = 1; i < 6; ++i)
                CHECK(rows[i].forward >= 280 && rows[i].forward <= 320);
        }
}

// Friction can take no more than its share of what presses.
TEST_CASE("a level push is braked by the weight alone")
{
    const std::vector<Row> rows = Pushed(Lying(), PUSHED, 0, 2);
    CHECK(rows[0].forward >= 380 && rows[0].forward <= 400);
    CHECK(rows[0].way >= 6.3f && rows[0].way <= 6.7f);
    CHECK(rows[0].up < 30 && rows[0].spin < 20);
    CHECK(rows[1].forward > 380 && rows[1].forward <= rows[0].forward);
}

TEST_CASE("what is pushed into the floor is braked as hard as friction can, whatever its shape")
{
    Piece drum;
    drum.kind = Piece::Kind::Cylinder;
    drum.radius = 9;
    drum.ends[0] = {0, 0, -3};
    drum.ends[1] = {0, 0, 3};
    const std::vector<Body> flat = {Thing({Box({12, 12, 2})}, {0, 0, 2}, 5), Thing({drum}, {0, 0, 3}, 20)};
    for (const Body& body : flat)
    {
        const std::vector<Row> rows = Pushed(body, 300, 200, 2);
        CHECK(rows[0].forward > 285 && rows[0].forward <= 300.1f);
        // 0.3 of the 200 and of what it came up again.
        CHECK(rows[1].forward > 215 && rows[1].forward < 245);
        // It never brakes so hard that a thing goes back.
        const std::vector<Row> slow = Pushed(body, 30, 300, 6);
        for (const Row& row : slow)
            CHECK(row.forward > -3);
        CHECK(slow[1].forward < 10);
    }
}

TEST_CASE("a blow comes out the same with more threads, also when a thing is gone before the floor brakes it")
{
    const auto run = [](JPH::JobSystem* workers)
    {
        World world;
        AddStill(world, Floor(1000, 25)); // Many things lie on two of its triangles or more.
        std::vector<BodyId> things;
        for (int i = 0; i < 48; ++i)
        {
            Body body = i % 2 == 0 ? Lying() : Thing({Box({12, 12, 2})}, {0, 0, 2}, 5);
            body.place.at.x = static_cast<float>(i % 8) * 80 - 280;
            body.place.at.y = static_cast<float>(i / 8) * 120 - 700;
            things.push_back(world.Add(body));
        }
        for (int step = 0; step < 10; ++step)
            CHECK(world.Step(workers));
        for (const BodyId id : things)
            CHECK(world.SetSpeed(id, {0, PUSHED, -300}, {}));
        CHECK(world.Step(workers));
        world.Remove(things[3]);
        for (int step = 0; step < 40; ++step)
            CHECK(world.Step(workers));
        std::vector<Place> places;
        for (const BodyId id : things)
            if (world.Has(id))
                places.push_back(world.Read(id).place);
        return places;
    };
    const std::vector<Place> once = run(nullptr);
    JPH::JobSystemThreadPool pool(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, 3);
    CHECK_EQ(once.size(), 47u);
    for (int again = 0; again < 5; ++again)
    {
        const std::vector<Place> spread = run(&pool);
        for (std::size_t i = 0; i < once.size(); ++i)
            CHECK(Far(once[i], spread[i]) == 0);
    }
}

// Nobody pushes it: it falls, tips over and clatters. Then the floor brakes in the same step, as it always did.
TEST_CASE("what falls by itself is braked at once")
{
    World world;
    AddStill(world, Box({1000, 1000, 64}), {0, 0, -64});
    Body box = Thing({Box({12, 12, 2})}, {0, 0, 2.2f}, 5);
    box.speed = {0, 300, -200};
    const BodyId id = world.Add(box);
    Steps(world, 1);
    CHECK(world.Read(id).speed.y < 260);
}

TEST_CASE("what is put elsewhere after a blow is not braked by the floor it left")
{
    World world;
    AddStill(world, Box({1000, 1000, 64}), {0, 0, -64});
    const BodyId id = world.Add(Lying());
    CHECK(world.SetSpeed(id, {0, PUSHED, -300}, {}));
    Steps(world, 1);
    Place high = world.Read(id).place;
    high.at.z += 200;
    CHECK(world.Put(id, high));
    Steps(world, 1);
    CHECK(world.Read(id).speed.y > 380);
}
