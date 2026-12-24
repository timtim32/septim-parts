// What a step costs with many things that all move. bodies_cost is no test: it only prints.
#include "Man.h"

#include <Jolt/Jolt.h>

#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSettings.h>

#include <array>
#include <chrono>
#include <cstdio>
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
} // namespace

TEST_CASE("what a ray costs") { MeasureRays(); }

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
        Measure("a full room at rest", 216, 0, false, pool.get());
        Measure("one dead man", 0, 1, true, pool.get());
        Measure("ten dead men", 0, 10, true, pool.get());
        Measure("thirty dead men", 0, 30, true, pool.get());
    }
}
