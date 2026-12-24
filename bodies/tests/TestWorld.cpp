// Loose things in made-up places.
#include "Man.h"

#include <Jolt/Jolt.h>

#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSettings.h>

#include <algorithm>
#include <random>

using namespace places;

TEST_CASE("things fall as fast as in the game")
{
    World world;
    Body body = Thing({Box({5, 5, 5})}, {0, 0, 1000});
    body.damping = 0;
    const BodyId id = world.Add(body);
    Steps(world, 60);
    CHECK(std::abs(world.Read(id).speed.z + 515) < 0.5f);
    CHECK(std::abs(world.Read(id).place.at.z - (1000 - 515 / 2.0f)) < 5);
    // A tenth of the speed goes in a second.
    body.damping = 0.1f;
    const BodyId slower = world.Add(body);
    Steps(world, 60);
    CHECK(std::abs(world.Read(slower).speed.z + 490) < 5);
}

TEST_CASE("a place between two steps, and none seen on the way of what is put elsewhere")
{
    World world;
    Body body = Thing({Box({5, 5, 5})}, {0, 0, 0});
    body.speed = {600, 0, 0};
    body.spin = {0, 0, 3};
    body.middle = {20, 0, 0};
    for (const int i : {0, 4, 8})
        body.inertia[i] = 100;
    const BodyId id = world.Add(body);
    Steps(world, 1);
    const Place from = world.Between(id, 0), half = world.Between(id, 0.5f), to = world.Between(id, 1);
    CHECK(Length(from.at) < 0.01f);
    CHECK(Far(to, world.Read(id).place) < 0.001f);
    // Its middle goes 10 in a step.
    CHECK(std::abs(half.at.x - 5) < 0.2f);
    CHECK(half.turn.z > 0 && half.turn.z < to.turn.z);
    CHECK(Far(world.Between(id, BAD), to) < 0.001f);

    CHECK(world.Put(id, {{500, 0, 0}, {}}));
    CHECK(Far(world.Between(id, 0), world.Between(id, 1)) < 0.001f);
    CHECK(std::abs(world.Read(id).speed.x - 600) < 5); // It keeps its speed.
    Steps(world, 1);
    CHECK(std::abs(world.Between(id, 0).at.x - 500) < 0.01f);
}

TEST_CASE("friction holds on 12 degrees and not on 25")
{
    for (const float degrees : {12.0f, 25.0f})
    {
        World world;
        AddStill(world, Floor(2000, 20, degrees));
        Body body = Thing({Box({10, 10, 3})}, {0, 0, 5});
        body.place.turn = About({1, 0, 0}, degrees);
        const BodyId id = world.Add(body);
        Steps(world, 180);
        const float way = Length(world.Read(id).place.at);
        CHECK(degrees < 20 ? way < 15 : way > 200);
    }
}

TEST_CASE("friction may be more than 1")
{
    // On the 0.3 of the slope 5 becomes 1.22, and 2 becomes 0.77. At 45 degrees 1 is needed.
    for (const float friction : {5.0f, 2.0f})
    {
        World world;
        AddStill(world, Floor(2000, 20, 45));
        Body body = Thing({Box({10, 10, 3})}, {0, 0, 4.3f});
        body.place.turn = About({1, 0, 0}, 45);
        body.friction = friction;
        const BodyId id = world.Add(body);
        Steps(world, 180);
        const float way = Length(world.Read(id).place.at);
        CHECK(friction > 3 ? way < 15 : way > 200);
    }
}

TEST_CASE("things lie on the rounding of triangles, and those of a save stay there when they wake")
{
    constexpr float ROUND = 0.7f, HALF = 3;
    for (const float degrees : {0.0f, 10.0f})
        for (const float deep : {0.02f, 0.1f}) // So much less than both roundings, as in the game.
        {
            World world;
            Piece floor = Floor(400, 10, degrees);
            floor.rounding = ROUND;
            AddStill(world, floor);
            Piece box = Box({10, 10, HALF});
            box.rounding = ROUND;
            const float high = HALF + 2 * ROUND - deep, turn = degrees * 3.14159265f / 180;
            Body body = Thing({box}, {5, -std::sin(turn) * high, std::cos(turn) * high});
            body.place.turn = About({1, 0, 0}, degrees);
            body.awake = false;
            const BodyId id = world.Add(body);
            Steps(world, 60);
            CHECK(Far(world.Read(id).place, body.place) < 0.001f);

            CHECK(world.Wake(id));
            float furthest = 0;
            Steps(world, 120, [&] { furthest = std::max(furthest, Far(world.Read(id).place, body.place)); });
            CHECK(furthest < 0.12f);
            CHECK(!world.Read(id).awake);
        }
}

TEST_CASE("the rounding of triangles is on both sides, at their ends, and grows with the body")
{
    // Under each second triangle its back is up. What falls on either lies as high.
    for (const float size : {1.0f, 2.0f})
        for (const Vec at : {Vec{20, 10, 30}, Vec{10, 20, 30}})
        {
            World world;
            Piece floor = Floor(200, 5);
            floor.rounding = 0.7f;
            CHECK(world.SetSize(AddStill(world, floor), size));
            Piece ball;
            ball.kind = Piece::Kind::Sphere;
            ball.radius = 5;
            const BodyId id = world.Add(Thing({ball}, at));
            Steps(world, 240);
            const float z = world.Read(id).place.at.z;
            CHECK(z > 4.9f + 0.7f * size && z < 5.01f + 0.7f * size);
        }

    // Beside the end of the floor a ball goes down when it is further away than both, and not when it is nearer.
    for (const float beside : {5.2f, 6.2f})
    {
        World world;
        Piece floor = Floor(100, 2);
        floor.rounding = 0.7f;
        AddStill(world, floor);
        Piece ball;
        ball.kind = Piece::Kind::Sphere;
        ball.radius = 5;
        Body body = Thing({ball}, {100 + beside, 30, 20});
        const BodyId id = world.Add(body);
        Steps(world, 40);
        const float x = world.Read(id).place.at.x;
        CHECK(beside < 5.7f ? x > 105.6f : std::abs(x - 100 - beside) < 0.01f);
    }

    // What lies on triangles wakes when they go.
    World world;
    Piece floor = Floor(200, 5);
    floor.rounding = 2;
    const BodyId ground = AddStill(world, floor);
    Body body = Thing({Box({5, 5, 5})}, {0, 0, 7});
    body.awake = false;
    const BodyId id = world.Add(body);
    world.Remove(ground);
    Steps(world, 60);
    CHECK(world.Read(id).place.at.z < -50);
}

TEST_CASE("a sword that turns does not go into the floor with its point")
{
    for (int i = 0; i < 24; ++i)
    {
        World world;
        AddStill(world, Box({400, 400, 10}), {0, 0, -10});
        Body body = Thing({Bone({-10, 0, 0}, {65, 0, 0}, 2.5f)}, {0, 0, 80 + 1.3f * static_cast<float>(i)}, 10);
        body.speed = {0, 0, -120};
        body.spin = {0, i % 2 ? 9.5f : -9.5f, 0};
        const BodyId id = world.Add(body);
        float lowest = 1e9f;
        Steps(world, 120,
              [&]
              {
                  const Place place = world.Read(id).place;
                  for (const float end : {-10.0f, 65.0f})
                      lowest = std::min(lowest, place.at.z + Rotate(place.turn, {end, 0, 0}).z - 2.5f);
              });
        CHECK(lowest > -0.3f);
        CHECK(lowest < 0.1f);
    }
}

TEST_CASE("a flat floor has no seams for what slides over it")
{
    World world;
    AddStill(world, Floor(1000, 80)); // A seam every 25.
    std::vector<BodyId> things;
    for (int i = 0; i < 20; ++i)
    {
        const float turn = static_cast<float>(i) * 9;
        Body body = Thing({Box({8, 5, 2})}, {-600, static_cast<float>(i - 10) * 40 + 3, 2.2f});
        body.place.turn = About({0, 0, 1}, turn);
        body.speed = {400, 0, 0};
        things.push_back(world.Add(body));
    }
    float highest = 0;
    Steps(world, 240,
          [&]
          {
              for (const BodyId id : things)
                  highest = std::max(highest, world.Read(id).place.at.z);
          });
    CHECK(highest < 2.5f);
    for (const BodyId id : things)
    {
        // 400 a second against a friction of 0.3 is some 500.
        const float went = world.Read(id).place.at.x + 600;
        CHECK(went > 420 && went < 540);
    }
}

TEST_CASE("bounce: none without it on either side, much with much")
{
    const auto highest = [](float floor, float thing)
    {
        World world;
        Body ground;
        ground.shape = Shape::Make({Box({200, 200, 10})}, Shape::For::Still);
        ground.place.at.z = -10;
        ground.bounce = floor;
        world.Add(ground);
        Piece ball;
        ball.kind = Piece::Kind::Sphere;
        ball.radius = 5;
        Body body = Thing({ball}, {0, 0, 105});
        body.bounce = thing;
        const BodyId id = world.Add(body);
        float top = 0;
        bool up = false;
        Steps(world, 120,
              [&]
              {
                  up = up || world.Read(id).speed.z > 1;
                  if (up)
                      top = std::max(top, world.Read(id).place.at.z - 5);
              });
        return top;
    };
    CHECK(highest(0, 0.9f) < 1);
    CHECK(highest(0.3f, 0) < 1);
    const float little = highest(0.3f, 0.3f), much = highest(0.9f, 0.9f);
    CHECK(little > 5 && little < 13);
    CHECK(much > 60 && much < 90);
}

TEST_CASE("what was loaded sleeps where it is, also in the air")
{
    World world;
    AddStill(world, Box({200, 200, 10}), {0, 0, -10});
    Body body = Thing({Box({5, 5, 5})}, {0, 0, 30});
    body.awake = false;
    const BodyId id = world.Add(body);
    Steps(world, 120);
    CHECK(!Told(world, id));
    CHECK(world.Read(id).place.at.z == 30);
    CHECK(world.Wake(id));
    Steps(world, 1);
    CHECK(Told(world, id));
    Steps(world, 120);
    CHECK(world.Read(id).place.at.z < 6);
}

TEST_CASE("it sleeps after its own time of rest, and the last step in which it is told of says so")
{
    for (const float seconds : {0.5f, 1.0f})
    {
        World world;
        AddStill(world, Box({200, 200, 10}), {0, 0, -10});
        Body body = Thing({Box({5, 5, 5})}, {0, 0, 5});
        body.rest.seconds = seconds;
        const BodyId id = world.Add(body);
        int steps = 0;
        while (world.Read(id).awake && steps < 600)
        {
            Steps(world, 1);
            ++steps;
        }
        CHECK(std::abs(static_cast<float>(steps) / 60 - seconds) < 0.1f);
        CHECK(Told(world, id));
        CHECK(!world.Moved().front().awake);
        CHECK(Length(world.Read(id).speed) == 0);
        Steps(world, 1);
        CHECK(!Told(world, id));
    }
}

TEST_CASE("what wakes a thing, and what does not")
{
    World world;
    AddStill(world, Box({500, 500, 10}), {0, 0, -10});
    // A table that sleeps, with two plates on it, and one plate a hair over the lower ones.
    Body table = Thing({Box({40, 40, 20})}, {0, 0, 20}, 50);
    table.awake = false;
    const BodyId tableId = world.Add(table);
    Body plate = Thing({Box({6, 6, 1})}, {0, 0, 41.1f});
    plate.awake = false;
    const BodyId low = world.Add(plate);
    plate.place.at = {25, 25, 41.1f};
    const BodyId beside = world.Add(plate);
    plate.place.at = {200, 200, 41};
    const BodyId far = world.Add(plate);
    Steps(world, 30);
    CHECK(!world.Read(low).awake);

    // Taken away without a word: nothing notices.
    CHECK(world.TakeOut(tableId, Others::Sleep));
    Steps(world, 10);
    CHECK(!world.Read(low).awake);
    CHECK(world.PutBack(tableId));
    CHECK(!world.PutBack(tableId));
    CHECK(!world.Read(tableId).awake);

    // Put elsewhere it sleeps on itself, but what lay on it falls.
    CHECK(world.Put(tableId, {{-300, 0, 20}, {}}));
    CHECK(!world.Read(tableId).awake);
    CHECK(world.Read(low).awake && world.Read(beside).awake && !world.Read(far).awake);
    Steps(world, 200);
    CHECK(world.Read(low).place.at.z < 2);
    CHECK(!world.Read(low).awake && !world.Read(tableId).awake);
    CHECK(world.Read(far).place.at.z == 41);

    // Something that comes flying wakes what it hits.
    Body ball = Thing({Box({4, 4, 4})}, {-300, -200, 25}, 20);
    ball.speed = {0, 500, 0};
    world.Add(ball);
    bool woke = false;
    Steps(world, 60, [&] { woke = woke || world.Read(tableId).awake; });
    CHECK(woke);

    CHECK(world.SetSpeed(far, {0, 0, 0}, {0, 0, 0}));
    CHECK(!world.Read(far).awake);
    CHECK(world.SetSpeed(far, {0, 0, 50}, {0, 0, 0}));
    CHECK(world.Read(far).awake);
    CHECK(world.Sleep(far));
    CHECK(!world.Read(far).awake);
    world.Remove(low);
    CHECK(!world.Has(low));
}

TEST_CASE("a stack stays up")
{
    World world;
    AddStill(world, Box({500, 500, 10}), {0, 0, -10});
    std::vector<BodyId> stack;
    for (int i = 0; i < 10; ++i)
        stack.push_back(
            world.Add(Thing({Box({8, 11, 2})}, {0, 0, 2.3f + static_cast<float>(i) * 4.3f}, i % 2 ? 1.0f : 4.0f)));
    Steps(world, 300);
    for (int i = 0; i < 10; ++i)
    {
        const State now = world.Read(stack[static_cast<size_t>(i)]);
        CHECK(!now.awake);
        CHECK(std::abs(now.place.at.x) + std::abs(now.place.at.y) < 0.5f);
        CHECK(std::abs(now.place.at.z - (2 + static_cast<float>(i) * 4)) < 0.5f);
    }
}

// One start says little: with the same things a hair further one stack stood and the next one fell.
TEST_CASE("a stack stays up, however it begins")
{
    Piece hull;
    hull.kind = Piece::Kind::Hull;
    for (int corner = 0; corner < 8; ++corner) // As large as the box, with the skin that every hull gets.
        hull.points.push_back(
            {corner & 1 ? 7.95f : -7.95f, corner & 2 ? 10.95f : -10.95f, corner & 4 ? 1.95f : -1.95f});
    for (const Piece& piece : {Box({8, 11, 2}), hull})
    {
        std::mt19937 dice(7);
        const auto hair = [&] { return static_cast<float>(dice() % 2001) * 1e-5f - 0.01f; };
        for (int run = 0; run < 12; ++run)
        {
            World world;
            AddStill(world, Box({500, 500, 10}), {0, 0, -10});
            std::vector<BodyId> stack;
            for (int i = 0; i < 10; ++i)
            {
                const float x = hair(), y = hair(), z = hair();
                stack.push_back(
                    world.Add(Thing({piece}, {x, y, 2.3f + static_cast<float>(i) * 4.3f + z}, i % 2 ? 1.0f : 4.0f)));
                CHECK(stack.back());
            }
            Steps(world, 200);
            for (const BodyId body : stack)
            {
                const State now = world.Read(body);
                CHECK(!now.awake);
                CHECK(std::abs(now.place.at.x) + std::abs(now.place.at.y) < 0.5f);
            }
        }
    }
}

// With too few rounds of the solver some of these fall, while the stacks above still stand.
TEST_CASE("a stack of cylinders that is let down from higher does not fall")
{
    Piece piece;
    piece.kind = Piece::Kind::Cylinder;
    piece.radius = 9;
    piece.ends[0] = {0, 0, -2};
    piece.ends[1] = {0, 0, 2};
    std::mt19937 dice(7);
    const auto hair = [&] { return static_cast<float>(dice() % 2001) * 1e-6f - 0.001f; };
    for (int run = 0; run < 12; ++run)
    {
        World world;
        AddStill(world, Box({500, 500, 10}), {0, 0, -10});
        std::vector<BodyId> stack;
        for (int i = 0; i < 10; ++i)
        {
            const float x = hair(), y = hair(), z = hair();
            stack.push_back(world.Add(Thing({piece}, {x, y, 3 + static_cast<float>(i) * 5 + z}, i % 2 ? 1.0f : 4.0f)));
        }
        Steps(world, 300);
        for (size_t i = 0; i < stack.size(); ++i)
        {
            const Vec at = world.Read(stack[i]).place.at;
            CHECK(std::abs(at.x) + std::abs(at.y) < 2);
            CHECK(std::abs(at.z - (2 + static_cast<float>(i) * 4)) < 2); // Under its own weight it sags a little.
        }
    }
}

TEST_CASE("top speeds and another weight")
{
    World world;
    Body body = Thing({Box({5, 5, 5})}, {0, 0, 0});
    body.topSpeed = 300;
    body.speed = {1000, 0, 0};
    body.spin = {0, 0, 1000};
    const BodyId id = world.Add(body);
    Steps(world, 1);
    CHECK(Length(world.Read(id).speed) < 301);
    CHECK(Length(world.Read(id).spin) < 95); // Three times that of the file.
    CHECK(world.SetTopSpeed(id, 100, 1));
    Steps(world, 1);
    CHECK(Length(world.Read(id).speed) < 101);
    CHECK(!world.SetTopSpeed(id, BAD, 1));

    // A heavy one shoves a light one off, and hardly the other way round.
    const auto shoved = [](float weight)
    {
        World flat({1.0f / 70.0f, {0, 0, 0}, 100, 100, 100});
        const BodyId still = flat.Add(Thing({Box({5, 5, 5})}, {20, 0, 0}, 10));
        Body hits = Thing({Box({5, 5, 5})}, {0, 0, 0}, 1);
        hits.speed = {100, 0, 0};
        const BodyId hit = flat.Add(hits);
        CHECK(flat.SetWeight(hit, weight));
        CHECK(!flat.SetWeight(hit, 0));
        CHECK(!flat.SetWeight(hit, BAD));
        Steps(flat, 30);
        return flat.Read(still).speed.x;
    };
    CHECK(shoved(1) < 20);
    CHECK(shoved(1000) > 90);
}

TEST_CASE("what is not a number, or not there, is refused and changes nothing")
{
    World world({1.0f / 70.0f, {0, 0, -515}, 2, 16, 16});
    std::string wrong;
    const Body good = Thing({Box({5, 5, 5})}, {1, 2, 3});
    CHECK(!world.Add(Body(), &wrong));
    CHECK(!wrong.empty());
    const std::function<void(Body&)> spoil[] = {
        [](Body& b) { b.place.at.x = BAD; },   [](Body& b) { b.place.turn = {0, 0, 0, 0}; },
        [](Body& b) { b.speed.y = BAD; },      [](Body& b) { b.spin.z = BAD; },
        [](Body& b) { b.weight = -1; },        [](Body& b) { b.friction = BAD; },
        [](Body& b) { b.bounce = -0.5f; },     [](Body& b) { b.damping = BAD; },
        [](Body& b) { b.topSpeed = BAD; },     [](Body& b) { b.rest.seconds = BAD; },
        [](Body& b) { b.place.at.x = 1e30f; }, [](Body& b) { b.middle.x = BAD; },
    };
    for (const auto& one : spoil)
    {
        Body body = good;
        one(body);
        wrong.clear();
        CHECK(!world.Add(body, &wrong));
        CHECK(!wrong.empty());
    }
    // An inertia that makes no sense is not used.
    Body body = good;
    body.inertia[0] = BAD;
    const BodyId id = world.Add(body, &wrong);
    CHECK(static_cast<bool>(id));
    CHECK_EQ(wrong, "");
    CHECK(!world.Put(id, {{BAD, 0, 0}, {}}));
    CHECK(!world.Put(id, {{0, 0, 0}, {BAD, 0, 0, 1}}));
    CHECK(!world.SetSpeed(id, {BAD, 0, 0}, {}));
    CHECK(!world.SetSpeed(id, {}, {0, BAD, 0}));
    CHECK(world.Read(id).place.at.y == 2);

    // Of a mesh made for the world nothing loose can be made.
    body = good;
    body.shape = Shape::Make({Floor(10, 1)}, Shape::For::Still);
    CHECK(!world.Add(body));
    body.shape = Shape::Make({Floor(10, 1)}, Shape::For::Loose);
    const BodyId second = world.Add(body);
    CHECK(static_cast<bool>(second));
    CHECK(!world.Add(good, &wrong)); // Full.
    CHECK(!wrong.empty());

    world.Remove(second);
    world.Remove(second);
    CHECK(!world.Has(second) && !world.Read(second).body);
    CHECK(!world.Put(second, {}) && !world.Wake(second) && !world.Sleep(second) && !world.TakeOut(second));
    CHECK(!world.Has(BodyId()));
    const BodyId third = world.Add(good);
    CHECK(static_cast<bool>(third));
    CHECK(third != second && !world.Has(second));
    CHECK(world.Step());
}

TEST_CASE("the same start gives the same way, on one thread or on four")
{
    const auto run = [](JPH::JobSystem* workers)
    {
        World world;
        AddStill(world, Floor(300, 12));
        std::mt19937 random(5);
        std::uniform_real_distribution<float> any(-1, 1);
        std::vector<BodyId> things;
        for (int i = 0; i < 60; ++i)
        {
            Body body = Thing({Box({6, 9, 3})}, {any(random) * 60, any(random) * 60, 60 + 40 * any(random)});
            body.spin = {any(random) * 5, any(random) * 5, any(random) * 5};
            things.push_back(world.Add(body));
        }
        for (int i = 0; i < 200; ++i)
            CHECK(world.Step(workers));
        std::vector<Place> places;
        for (const BodyId id : things)
            places.push_back(world.Read(id).place);
        return places;
    };
    const std::vector<Place> once = run(nullptr), again = run(nullptr);
    JPH::JobSystemThreadPool pool(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, 3);
    const std::vector<Place> spread = run(&pool);
    for (size_t i = 0; i < once.size(); ++i)
    {
        CHECK(Far(once[i], again[i]) == 0);
        CHECK(Far(once[i], spread[i]) == 0);
    }
}

TEST_CASE("what creeps falls asleep, and what rolls on does not")
{
    for (const float speed : {0.5f, 20.0f})
    {
        World world;
        AddStill(world, Box({400, 400, 10}), {0, 0, -10});
        Piece ball;
        ball.kind = Piece::Kind::Sphere;
        ball.radius = 5;
        Body body = Thing({ball}, {0, 0, 4.93f}, 5);
        body.damping = body.spinDamping = 0;
        body.awake = true;
        body.speed = {speed, 0, 0};
        body.spin = {0, speed / 5, 0};
        const BodyId id = world.Add(body);
        Steps(world, 240);
        CHECK_EQ(world.Read(id).awake, speed > 1);
    }
}

TEST_CASE("what rolls slowly does not speed up by itself, and comes to rest")
{
    for (const float speed : {0.5f, 4.0f, 12.0f})
    {
        World world;
        AddStill(world, Box({400, 400, 10}), {0, 0, -10});
        Piece roll;
        roll.kind = Piece::Kind::Cylinder;
        roll.ends[0] = {0, -20, 0};
        roll.ends[1] = {0, 20, 0};
        roll.radius = 5;
        Body body = Thing({roll}, {0, 0, 4.93f}, 5);
        body.speed = {speed, 0, 0};
        body.spin = {0, speed / 5, 0};
        const BodyId id = world.Add(body);
        float fastest = 0;
        Steps(world, 300, [&] { fastest = std::max(fastest, world.Read(id).speed.x); });
        CHECK(fastest < speed * 1.1f);
        CHECK(world.Read(id).speed.x < speed * 0.8f);
        CHECK_EQ(world.Read(id).awake, speed > 5);
    }
}

TEST_CASE("slow things lose their speed fast, and faster ones do not")
{
    for (const float speed : {5.0f, 8.0f})
    {
        World world;
        AddStill(world, Box({400, 400, 10}), {0, 0, -10});
        Piece ball;
        ball.kind = Piece::Kind::Sphere;
        ball.radius = 10;
        Body body = Thing({ball}, {0, 0, 9.93f}, 5);
        body.speed = {speed, 0, 0};
        body.spin = {0, speed / 10, 0};
        const BodyId id = world.Add(body);
        Steps(world, 20);
        const float left = world.Read(id).speed.x / speed;
        CHECK(speed > 6 ? left > 0.9f : left < 0.1f);
    }
}
