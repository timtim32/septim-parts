// What a step costs with many things that all move. bodies_cost is no test: it only prints.
#include "Man.h"

#include <Jolt/Jolt.h>

#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSettings.h>

#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <random>

using namespace places;

namespace
{
constexpr int STEPS = 180;

// Shelves of things, or dead men. Every sixth of a second everything gets a little push, so that nothing sleeps.
void Measure(const char* name, int things, int men, bool shaken, JPH::JobSystem* workers)
{
    std::mt19937 random(2);
    std::uniform_real_distribution<float> any(-1, 1);
    World world;
    AddStill(world, Floor(1500, 60)); // 7,200 triangles.
    std::vector<BodyId> all;
    for (int i = 0; i < things; ++i)
    {
        Piece piece = Box({6 + 4 * any(random), 6 + 4 * any(random), 3 + 2 * any(random)});
        if (i % 4 == 1)
        {
            piece.kind = Piece::Kind::Hull;
            for (int p = 0; p < 16; ++p)
                piece.points.push_back({any(random) * 8, any(random) * 8, any(random) * 4});
        }
        const Vec at = {static_cast<float>(i % 14) * 24, static_cast<float>(i / 14 % 8) * 24,
                        6 + static_cast<float>(i / 112) * 12};
        all.push_back(world.Add(Thing({piece}, at)));
    }
    for (int i = 0; i < men; ++i)
        for (const BodyId limb : MakeMan(world, {{-300 - 90 * static_cast<float>(i), 0, 3}, {}}).limbs)
            all.push_back(limb);
    Steps(world, 120);
    double sum = 0, most = 0;
    size_t awake = 0;
    for (int step = 0; step < STEPS; ++step)
    {
        if (shaken && step % 10 == 0)
            for (const BodyId id : all)
                world.AddSpeed(id, {any(random) * 40, any(random) * 40, 40}, {any(random), any(random), any(random)});
        if (!shaken && step == 0)
            Steps(world, 600);
        const auto start = std::chrono::steady_clock::now();
        world.Step(workers);
        const double took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        sum += took;
        most = std::max(most, took);
        awake += world.Moved().size();
    }
    std::printf("| %s | %zu | %zu | %.3f | %.3f |\n", name, all.size(), awake / STEPS, sum / STEPS, most);
}

// Rays through a place as large as one out of doors: 2,500 bodies, hills of triangles with a front, and boxes.
void MeasureRays()
{
    std::mt19937 random(2);
    std::uniform_real_distribution<float> any(-1, 1);
    World world;
    Piece hill = Floor(1000, 32);
    for (Vec& point : hill.points)
        point.z = 60 * std::sin(point.x / 200) * std::cos(point.y / 300);
    hill.fronts.assign(hill.corners.size() / 3, Vec{0, 0, 1});
    for (int i = 0; i < 25; ++i)
        AddStill(world, hill, {static_cast<float>(i % 5 - 2) * 2000, static_cast<float>(i / 5 - 2) * 2000, 0});
    for (int i = 0; i < 2475; ++i)
    {
        const Vec at = {5000 * any(random), 5000 * any(random), 60 * any(random)};
        AddStill(world, Box({40 + 30 * any(random), 40 + 30 * any(random), 100}), at);
    }
    world.Step(); // Then Jolt has sorted them: before that a ray takes 25 millionths of a second.
    std::vector<std::array<Vec, 2>> rays(20000);
    for (std::array<Vec, 2>& ray : rays)
    {
        const Vec from = {3000 * any(random), 3000 * any(random), 150};
        ray = {from, Vec{from.x + 1500 * any(random), from.y + 1500 * any(random), 150 + 100 * any(random)}};
    }
    std::vector<Found> all;
    for (const bool every : {false, true})
    {
        size_t found = 0;
        const auto start = std::chrono::steady_clock::now();
        for (const std::array<Vec, 2>& ray : rays)
        {
            if (every)
                world.RayThrough(ray[0], ray[1], all);
            found += every ? all.size() : static_cast<bool>(world.Ray(ray[0], ray[1]));
        }
        const std::chrono::duration<double, std::micro> took = std::chrono::steady_clock::now() - start;
        std::printf("%s: %.2f millionths of a second a ray, %zu found by %zu\n",
                    every ? "Everything on the way" : "The first on the way",
                    took.count() / static_cast<double>(rays.size()), found, rays.size());
    }
}

// The question of an arrow in flight at 60 pictures a second: a ball of 0.7 that goes 21, among 400 thin sheets.
void MeasureSweeps()
{
    std::mt19937 random(2);
    std::uniform_real_distribution<float> any(-1, 1);
    constexpr float HALF = 0.3f, BALL = 0.7f;
    World world;
    for (int i = 0; i < 400; ++i) // They lie flat, so that it is known how the ball meets them.
        AddStill(world, Box({12, 12, HALF}), {static_cast<float>(i % 20) * 60, static_cast<float>(i / 20) * 60, 0});
    world.Step();
    Piece piece;
    piece.kind = Piece::Kind::Sphere;
    piece.radius = BALL;
    const Shape ball = Shape::Make({piece}, Shape::For::Loose);
    struct Kind
    {
        const char* name;
        float least, most; // How steeply it comes down, up and down for each 1 along the sheet.
        float height;      // Of its middle over that of the sheet, halfway.
    };
    const Kind kinds[] = {{"past the sheets", 0, 0, 5},
                          {"straight at one", 1, 3, 0},
                          {"nearly along one, into it", 0.02f, 0.1f, 0.5f},
                          {"exactly along one, touching", 0, 0, HALF + BALL - 0.005f}};
    for (const Kind& kind : kinds)
    {
        std::vector<std::array<Vec, 2>> ways(20000);
        for (std::array<Vec, 2>& way : ways)
        {
            const float about = 3.14159265f * any(random),
                        down = kind.least + (kind.most - kind.least) * std::abs(any(random));
            const float size = 10.5f / std::sqrt(1 + down * down);
            const Vec half = {std::cos(about) * size, std::sin(about) * size, -down * size};
            const Vec at = {60 * std::floor(10 + 9.9f * any(random)) + 6 * any(random),
                            60 * std::floor(10 + 9.9f * any(random)) + 6 * any(random), kind.height};
            way = {Less(at, half), Vec{at.x + half.x, at.y + half.y, at.z + half.z}};
        }
        size_t found = 0;
        double least = 1e9;
        for (int round = 0; round < 7; ++round)
        {
            found = 0;
            const auto start = std::chrono::steady_clock::now();
            for (const std::array<Vec, 2>& way : ways)
                found += static_cast<bool>(world.Sweep(ball, {way[0], Turn()}, way[1]));
            const std::chrono::duration<double, std::micro> took = std::chrono::steady_clock::now() - start;
            least = std::min(least, took.count() / static_cast<double>(ways.size()));
        }
        std::printf("a ball that goes %s: %.2f millionths of a second, %zu of %zu meet one\n", kind.name, least, found,
                    ways.size());
    }
}
} // namespace

TEST_CASE("what a ray costs") { MeasureRays(); }

TEST_CASE("what a sweep costs") { MeasureSweeps(); }

TEST_CASE("what zones cost")
{
    for (const int zones : {0, 100})
    {
        World world;
        AddStill(world, Floor(1500, 60));
        for (int i = 0; i < 100; ++i) // In each zone three things that sleep.
        {
            const Vec at = {static_cast<float>(i % 10) * 200 - 900, static_cast<float>(i / 10) * 200 - 900, 30};
            for (int k = -1; k < 2; ++k)
            {
                Body body = Thing({Box({5, 5, 5})}, {at.x + 20 * static_cast<float>(k), at.y, 5});
                body.awake = false;
                world.Add(body);
            }
            Body zone;
            zone.shape = Shape::Make({Box({50, 50, 30})}, Shape::For::Still);
            zone.place.at = at;
            zone.zone = true;
            if (i < zones)
                world.Add(zone);
        }
        Steps(world, 60);
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < STEPS; ++i)
            world.Step();
        const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - start;
        std::printf("%d zones with three things in each, all asleep: %.4f ms a step\n", zones, took.count() / STEPS);
    }
}

TEST_CASE("what people cost")
{
    for (const int people : {0, 106})
    {
        World world;
        AddStill(world, Floor(1500, 60));
        for (int i = 0; i < 2400; ++i)
            AddStill(world, Box({10, 10, 30}),
                     {static_cast<float>(i % 50) * 60 - 1500, static_cast<float>(i / 50) * 60 - 1450, 30});
        std::vector<BodyId> all;
        for (int i = 0; i < people; ++i)
        {
            Body person;
            person.shape = Shape::Make({Box({20, 20, 60})}, Shape::For::Loose);
            person.motion = Motion::Driven;
            person.place.at = {static_cast<float>(i % 11) * 200 - 1000, static_cast<float>(i / 11) * 200 - 1000, 62};
            all.push_back(world.Add(person));
        }
        Steps(world, 60);
        const auto start = std::chrono::steady_clock::now();
        for (int step = 0; step < STEPS; ++step)
        {
            for (const BodyId id : all)
            {
                Place place = world.Read(id).place;
                place.at.x += 2;
                world.Put(id, place);
            }
            world.Step();
        }
        const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - start;
        std::printf("%d people who walk among 2,400 still bodies: %.4f ms a step\n", people, took.count() / STEPS);
    }
}

// A place as the game has it: 2,550 bodies, most of them still, and few awake at any moment.
TEST_CASE("what a place in the game costs")
{
    struct Kind
    {
        const char* name;
        int people, zones, awake, dead;
    };
    std::printf("| 2,400 still bodies and | Awake | ms a step | at most |\n|---|---|---|---|\n");
    for (const Kind& place :
         {Kind{"150 things asleep", 0, 0, 0, 0}, Kind{"one thing that rolls", 0, 0, 1, 0},
          Kind{"ten things that roll", 0, 0, 10, 0}, Kind{"a dead man who falls", 0, 0, 0, 1},
          Kind{"20 people who walk", 20, 0, 0, 0}, Kind{"30 zones", 0, 30, 0, 0}, Kind{"all of these", 20, 30, 10, 1}})
    {
        std::mt19937 random(5);
        std::uniform_real_distribution<float> any(-1, 1);
        World world;
        AddStill(world, Floor(1500, 60));
        for (int i = 0; i < 2400; ++i)
            AddStill(world, Box({10, 10, 30}),
                     {static_cast<float>(i % 50) * 60 - 1500, static_cast<float>(i / 50) * 60 - 1450, 30});
        const auto spot = [](int i)
        { return Vec{static_cast<float>(i % 15) * 180 - 1290, static_cast<float>(i / 15) * 240 - 1180, 0}; };
        std::vector<BodyId> people, awake;
        for (int i = 0; i < 150; ++i)
        {
            Body thing = Thing({Box({5, 5, 5})}, spot(i));
            thing.place.at.z = 5;
            thing.awake = i < place.awake;
            const BodyId id = world.Add(thing);
            if (thing.awake)
                awake.push_back(id);
        }
        for (int i = 0; i < place.people; ++i)
        {
            Body person;
            person.shape = Shape::Make({Box({20, 20, 60})}, Shape::For::Loose);
            person.motion = Motion::Driven;
            person.place.at = spot(i * 7);
            person.place.at.z = 62;
            people.push_back(world.Add(person));
        }
        for (int i = 0; i < place.zones; ++i)
        {
            Body zone;
            zone.shape = Shape::Make({Box({40, 40, 40})}, Shape::For::Still);
            zone.place.at = spot(i * 4);
            zone.zone = true;
            world.Add(zone);
        }
        for (int i = 0; i < place.dead; ++i)
            for (const BodyId limb : MakeMan(world, {{0, 0, 60}, {}}).limbs)
                awake.push_back(limb);
        Steps(world, 60);
        double sum = 0, most = 0;
        size_t moved = 0;
        for (int step = 0; step < 10 * STEPS; ++step)
        {
            for (const BodyId id : people)
            {
                Place at = world.Read(id).place;
                at.at.x += step / 60 % 2 ? 1.5f : -1.5f;
                world.Put(id, at);
            }
            if (step % 60 == 0)
                for (const BodyId id : awake)
                    world.AddSpeed(id, {any(random) * 40, any(random) * 40, 60}, {any(random), any(random), 0});
            const auto start = std::chrono::steady_clock::now();
            world.Step();
            const double took =
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            sum += took;
            most = std::max(most, took);
            moved += world.Moved().size();
        }
        std::printf("| %s | %zu | %.4f | %.4f |\n", place.name, moved / (10 * STEPS), sum / (10 * STEPS), most);
    }
}

// A fight in such a place: some 90 bodies awake on hills of triangles. Six fall dead with a sword at the hip, and loose
// things are pushed about between ten people who walk. The last column says what came of it: a gain in speed that
// should change nothing leaves it as it is, and so do threads.
TEST_CASE("what a fight costs")
{
    struct Kind
    {
        const char* name;
        int dead, things;
        bool swords, threads;
    };
    const World first; // Starts Jolt.
    JPH::JobSystemThreadPool pool(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, 3);
    const Kind fights[] = {{"six dead, 18 things", 6, 18, true, false},
                           {"six dead", 6, 0, true, false},
                           {"six dead without swords", 6, 0, false, false},
                           {"18 things", 0, 18, false, false},
                           {"six dead, 18 things, 3 more threads", 6, 18, true, true}};
    std::printf("| A fight | Awake | ms a step | at most | Comes to |\n|---|---|---|---|---|\n");
    for (const Kind& fight : fights)
    {
        double sum = 0, most = 0;
        size_t awake = 0, steps = 0;
        std::uint32_t comes = 2166136261u;
        for (unsigned seed = 1; seed <= 5; ++seed)
        {
            std::mt19937 random(seed);
            const auto any = [&] { return static_cast<float>(random() % 20001) / 10000 - 1; };
            World world;
            Piece hills = Floor(1500, 40);
            for (Vec& point : hills.points)
                point.z = 12 * std::sin(point.x / 90) * std::cos(point.y / 70);
            AddStill(world, hills);
            for (int i = 0; i < 2400; ++i)
                AddStill(world, Box({10, 10, 30}),
                         {static_cast<float>(i % 50) * 60 - 1500, static_cast<float>(i / 50) * 60 - 1450, 230});
            std::vector<BodyId> loose, people;
            for (int i = 0; i < fight.dead; ++i)
            {
                const Vec at = {static_cast<float>(i % 3) * 110 - 110, static_cast<float>(i / 3) * 110 - 55, 14};
                const Man man = MakeMan(world, {at, About({0, 0, 1}, 60 * static_cast<float>(i))});
                loose.insert(loose.end(), man.limbs.begin(), man.limbs.end());
                if (!fight.swords)
                    continue;
                Body sword = Thing({Box({1, 3, 30}), Box({1.5f, 7, 1})}, {at.x, at.y + 16, at.z + 40}, 8);
                sword.rounds = 4;
                loose.push_back(world.Add(sword));
                Joint hangs;
                hangs.kind = Joint::Kind::Limb;
                hangs.one = loose.back();
                hangs.other = man.limbs.front();
                hangs.its = {{0, 0, 24}, {0, 0, -1}, {1, 0, 0}};
                hangs.others = {{0, 14, 0}, {-1, 0, 0}, {0, 0, 1}};
                hangs.cone = 0.3f;
                hangs.low = -0.1f;
                hangs.high = 0.1f;
                CHECK(static_cast<bool>(world.AddJoint(hangs)));
            }
            for (int i = 0; i < fight.things; ++i)
            {
                Piece piece = Box({6 + 3 * any(), 6 + 3 * any(), 4 + 2 * any()});
                if (i % 2 == 1)
                {
                    piece.kind = Piece::Kind::Hull;
                    for (int p = 0; p < 16; ++p)
                        piece.points.push_back({any() * 8, any() * 8, any() * 5});
                }
                loose.push_back(world.Add(Thing({piece}, {any() * 170, any() * 120, 30 + 20 * any()}, 3)));
            }
            for (int i = 0; i < 10; ++i)
            {
                Body person;
                person.shape = Shape::Make({Box({20, 20, 60})}, Shape::For::Loose);
                person.motion = Motion::Driven;
                person.place.at = {any() * 250, any() * 200, 75};
                people.push_back(world.Add(person));
            }
            for (int step = 0; step < 2 * STEPS; ++step, ++steps)
            {
                for (size_t i = 0; i < people.size(); ++i)
                {
                    Place at = world.Read(people[i]).place;
                    at.at.x += (step / 60 + static_cast<int>(i)) % 2 ? 1.5f : -1.5f;
                    world.Put(people[i], at, Others::Sleep);
                }
                if (step % 45 == 0) // Blows.
                    for (const BodyId id : loose)
                        world.AddSpeed(id, {any() * 120, any() * 120, 90}, {any(), any(), any()});
                const auto start = std::chrono::steady_clock::now();
                world.Step(fight.threads ? &pool : nullptr);
                const double took =
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
                sum += took;
                most = std::max(most, took);
                awake += world.Moved().size();
            }
            for (const BodyId id : loose)
            {
                const State state = world.Read(id);
                for (const float value : {state.place.at.x, state.place.at.y, state.place.at.z, state.speed.x})
                {
                    std::uint32_t bits;
                    std::memcpy(&bits, &value, sizeof bits);
                    comes = (comes ^ bits) * 16777619u;
                }
            }
        }
        std::printf("| %s | %zu | %.4f | %.4f | %08x |\n", fight.name, awake / steps, sum / static_cast<double>(steps),
                    most, static_cast<unsigned>(comes));
    }
}

TEST_CASE("what a step costs")
{
    const World first; // Starts Jolt.
    for (const int threads : {0, 3})
    {
        std::unique_ptr<JPH::JobSystemThreadPool> pool;
        if (threads > 0)
            pool = std::make_unique<JPH::JobSystemThreadPool>(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, threads);
        std::printf("With %d more threads:\n| What | Bodies | Awake | ms a step | at most |\n|---|---|---|---|---|\n",
                    threads);
        Measure("the fullest room", 448, 0, true, pool.get());
        Measure("a full room", 216, 0, true, pool.get());
        Measure("twenty things", 20, 0, true, pool.get());
        Measure("thirty things", 30, 0, true, pool.get());
        Measure("forty things", 40, 0, true, pool.get());
        Measure("sixty things", 60, 0, true, pool.get());
        Measure("a hundred things", 100, 0, true, pool.get());
        Measure("a full room at rest", 216, 0, false, pool.get());
        Measure("one dead man", 0, 1, true, pool.get());
        Measure("two dead men", 0, 2, true, pool.get());
        Measure("three dead men", 0, 3, true, pool.get());
        Measure("four dead men", 0, 4, true, pool.get());
        Measure("six dead men", 0, 6, true, pool.get());
        Measure("ten dead men", 0, 10, true, pool.get());
        Measure("thirty dead men", 0, 30, true, pool.get());
    }
}
