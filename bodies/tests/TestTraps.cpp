// Traps: an animation holds bodies still and then lets them all go in one step.
#include "Man.h"

#include <cstdio>
#include <random>

using namespace places;

namespace
{
Body Held(const std::vector<Piece>& pieces, Vec at, float weight)
{
    Body body = Thing(pieces, at, weight);
    body.motion = Motion::Driven;
    return body;
}
} // namespace

TEST_CASE("what an animation held falls from the first step on, however long it was held")
{
    int hang = 0, slow = 0;
    for (const float seconds : {0.5f, 1.0f})          // The dead, and things.
        for (const float way : {1.0f, 3.0f})          // Things, and the dead.
            for (const float apart : {38.0f, 90.0f})  // In each other by 2, and each alone.
                for (const bool each : {true, false}) // An animation tells in each step where a body is, or only once.
                    for (int held = 0; held < 135; ++held)
                    {
                        World world;
                        std::vector<BodyId> stones;
                        for (int i = 0; i < 3; ++i)
                        {
                            Body stone = Held({Box({20, 15, 10})}, {static_cast<float>(i) * apart, 0, 0}, 500);
                            stone.rest = {seconds, way};
                            stones.push_back(world.Add(stone));
                        }
                        for (int step = 0; step < held; ++step)
                        {
                            for (size_t i = 0; i < stones.size() && (each || step == 0); ++i)
                                CHECK(world.Drive(stones[i], {{static_cast<float>(i) * apart, 0, 0}, Turn()}));
                            Steps(world, 1);
                        }
                        for (const BodyId id : stones)
                            CHECK(world.SetMotion(id, Motion::Loose));
                        Steps(world, 1);
                        for (const BodyId id : stones)
                            slow += std::abs(world.Read(id).speed.z + 8.6f) < 0.3f ? 0 : 1;
                        Steps(world, 39);
                        for (const BodyId id : stones)
                            hang += world.Read(id).place.at.z < -110 && world.Read(id).awake ? 0 : 1;
                    }
    std::printf("let go after 0 to 134 steps: %d hang, %d begin to fall too slowly\n", hang, slow);
    CHECK_EQ(hang, 0);
    CHECK_EQ(slow, 0);
}

TEST_CASE("stones that start inside each other fall apart without a jump and without being thrown")
{
    std::mt19937 random(5);
    const auto any = [&](float from, float to)
    { return from + (to - from) * static_cast<float>(random() % 100001) / 100000; };
    float furthest = 0, fastest = 0, sideways = 0, inside = 0;
    for (int round = 0; round < 60; ++round)
    {
        World world;
        AddStill(world, Floor(900, 8));
        std::vector<BodyId> stones;
        for (int i = 0; i < 7; ++i) // Each up to 14 inside the next.
        {
            Body stone = Held({Box({20, 15, 10})}, {static_cast<float>(i) * 26, any(-8, 8), 470 + any(-5, 5)}, 100);
            stone.place.turn = About({any(-1, 1), any(-1, 1), 1}, any(-10, 10));
            stones.push_back(world.Add(stone));
        }
        Steps(world, 30);
        for (const BodyId id : stones)
            CHECK(world.SetMotion(id, Motion::Loose));
        std::vector<Vec> before;
        for (const BodyId id : stones)
            before.push_back(world.Read(id).place.at);
        for (int step = 1; step <= 60; ++step) // The floor is 76 steps down.
        {
            Steps(world, 1);
            for (size_t i = 0; i < stones.size(); ++i)
            {
                const State now = world.Read(stones[i]);
                const Vec moved = Less(now.place.at, before[i]);
                before[i] = now.place.at;
                // What its speed does not explain.
                furthest = std::max(furthest, Length({moved.x - now.speed.x / 60, moved.y - now.speed.y / 60,
                                                      moved.z - now.speed.z / 60}));
                fastest = std::max(fastest, -now.speed.z - 515 * static_cast<float>(step) / 60);
                sideways = std::max(sideways, std::hypot(now.speed.x, now.speed.y));
            }
        }
        Steps(world, 60 * 12);
        for (const BodyId id : stones)
        {
            const State now = world.Read(id);
            CHECK(!now.awake);
            CHECK(now.place.at.z > 9 && now.place.at.z < 90); // A heap on the floor.
        }
        for (size_t i = 0; i + 1 < stones.size(); ++i)
            inside =
                std::max(inside, 20 - Length(Less(world.Read(stones[i]).place.at, world.Read(stones[i + 1]).place.at)));
    }
    std::printf("stones inside each other: at most %.2f in a step, %.1f faster than their fall, %.1f sideways\n",
                furthest, fastest, sideways);
    CHECK(furthest < 1); // 10.6 when Jolt may take a fifth of the whole depth at once.
    CHECK(fastest < 5);
    CHECK(sideways < 20);
    CHECK(inside < 1); // The thinnest way through two of them is 20.
}

TEST_CASE("a chain with a weight is held exactly, and swings from standstill when it is let go")
{
    World world;
    constexpr int LINKS = 6;
    constexpr float LONG = 30, LEAN = 1.2f; // Radians from straight down.
    std::vector<BodyId> links;
    std::vector<Place> places;
    const Vec along = {std::sin(LEAN), 0, -std::cos(LEAN)};
    BodyId last;
    for (int i = 0; i <= LINKS; ++i)
    {
        const bool weight = i == LINKS;
        const float far = LONG * (static_cast<float>(i) + 0.5f);
        Body link = Held({weight ? Box({14, 14, 14}) : Box({1.5f, 1.5f, 13})}, {along.x * far, 0, 500 + along.z * far},
                         weight ? 200.0f : 10.0f);
        link.place.turn = About({0, 1, 0}, -LEAN * 180 / 3.14159265f);
        const BodyId id = world.Add(link);
        Joint joint;
        joint.one = id;
        joint.its.at = {0, 0, LONG / 2};
        joint.other = last;
        joint.others.at = last ? Vec{0, 0, -LONG / 2} : Vec{0, 0, 500};
        CHECK(static_cast<bool>(world.AddJoint(joint)));
        links.push_back(id);
        places.push_back(link.place);
        last = id;
    }
    for (int step = 0; step < 100; ++step)
    {
        for (size_t i = 0; i < links.size(); ++i)
            CHECK(world.Drive(links[i], places[i]));
        Steps(world, 1);
        for (size_t i = 0; i < links.size(); ++i)
            CHECK(Far(world.Read(links[i]).place, places[i]) < 0.001f);
    }
    for (const BodyId id : links)
        CHECK(world.SetMotion(id, Motion::Loose));
    Steps(world, 1);
    for (const BodyId id : links)
        CHECK(Length(world.Read(id).speed) < 12); // Gravity alone gives 8.6.
    float left = 0, top = 0, gap = 0;
    Steps(world, 150,
          [&]
          {
              const State now = world.Read(links.back());
              left = std::min(left, now.place.at.x);
              top = std::max(top, Length(now.speed));
              Vec end = {0, 0, 500}; // Of the link above.
              for (const BodyId id : links)
              {
                  const Place place = world.Read(id).place;
                  const Vec half = Rotate(place.turn, {0, 0, LONG / 2});
                  gap =
                      std::max(gap, Length(Less({place.at.x + half.x, place.at.y + half.y, place.at.z + half.z}, end)));
                  end = Less(place.at, half);
              }
          });
    // As high on the other side but for what the air takes; at the bottom as fast as it fell deep.
    const float away = LONG * (LINKS + 0.5f), fall = std::sqrt(2 * 515 * away * (1 - std::cos(LEAN)));
    std::printf("a chain: %.0f of %.0f to the other side, %.0f of %.0f fast, at most %.2f open at a joint\n", -left,
                away * std::sin(LEAN), top, fall, gap);
    CHECK(left < -0.75f * away * std::sin(LEAN));
    CHECK(top > 0.85f * fall && top < 1.1f * fall);
    CHECK(gap < 0.5f); // The weight is 20 times as heavy as a link.
}
