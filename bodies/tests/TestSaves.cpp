// A state that is saved and loaded, and what goes very fast.
#include "Man.h"

#include <random>

using namespace places;

TEST_CASE("a dead man is loaded as he lay, and does not stir")
{
    World world;
    AddStill(world, Floor(400, 10));
    const Man man = MakeMan(world, {{0, 0, 3}, {}});
    Steps(world, 600);
    std::vector<State> saved;
    for (const BodyId limb : man.limbs)
        saved.push_back(world.Read(limb));

    World other;
    AddStill(other, Floor(400, 10));
    const Man again = MakeMan(other, {{0, 0, 3}, {}});
    for (size_t i = 0; i < saved.size(); ++i)
    {
        saved[i].body = again.limbs[i];
        CHECK(other.Load(saved[i]));
    }
    Steps(other, 60);
    for (const State& state : saved)
    {
        CHECK(!other.Read(state.body).awake);
        CHECK(Far(other.Read(state.body).place, state.place) < 0.001f);
    }

    // And when somebody stirs him he does not jump.
    CHECK(other.Wake(again.limbs[0]));
    float fastest = 0;
    Steps(other, 120,
          [&]
          {
              for (const State& state : other.Moved())
                  fastest = std::max(fastest, Length(state.speed));
          });
    CHECK(fastest < 30);
}

TEST_CASE("one who was falling falls on")
{
    World world, other;
    std::vector<Man> men;
    for (World* each : {&world, &other})
    {
        AddStill(*each, Floor(400, 10));
        men.push_back(MakeMan(*each, {{0, 0, 100}, About({1, 0, 0}, 40)}));
    }
    for (const BodyId limb : men[0].limbs)
        CHECK(world.SetSpeed(limb, {100, 0, 0}, {}));
    Steps(world, 20);
    for (size_t i = 0; i < men[0].limbs.size(); ++i)
    {
        State state = world.Read(men[0].limbs[i]);
        CHECK(state.awake);
        state.body = men[1].limbs[i];
        CHECK(other.Load(state));
        CHECK(Length(Less(other.Read(state.body).speed, state.speed)) < 0.01f);
    }
    Steps(world, 10);
    Steps(other, 10);
    for (size_t i = 0; i < men[0].limbs.size(); ++i)
        CHECK(Far(world.Read(men[0].limbs[i]).place, other.Read(men[1].limbs[i]).place) < 1);
}

TEST_CASE("a hundred saves move nothing, wake nobody, and rubbish is refused")
{
    World world;
    AddStill(world, Box({200, 200, 10}), {0, 0, -10});
    const BodyId under = world.Add(Thing({Box({9, 12, 2})}, {30, 20, 2}));
    Body top = Thing({Box({9, 12, 2})}, {30, 20, 6});
    top.place.turn = About({0, 0, 1}, 33);
    const BodyId id = world.Add(top);
    Steps(world, 240);
    const State first = world.Read(id);
    CHECK(!first.awake);
    for (int i = 0; i < 100; ++i)
    {
        CHECK(world.Load(world.Read(id)));
        CHECK(world.Load(world.Read(under)));
        Steps(world, 1);
        CHECK(world.Moved().empty());
    }
    CHECK(Far(world.Read(id).place, first.place) < 0.001f);

    State bad = first;
    bad.place.at.x = BAD;
    CHECK(!world.Load(bad));
    bad = first;
    bad.spin.y = BAD;
    CHECK(!world.Load(bad));
    bad = first;
    bad.body = BodyId();
    CHECK(!world.Load(bad));
    CHECK(Far(world.Read(id).place, first.place) < 0.001f);
}

TEST_CASE("what goes as fast as a file allows stops at a thin floor, a thin wall and a thing")
{
    std::mt19937 random(5);
    const auto in = [&](float low, float high) { return std::uniform_real_distribution<float>(low, high)(random); };
    int through = 0;
    for (int i = 0; i < 300; ++i)
    {
        World world;
        AddStill(world, Floor(3000, 30));
        Piece wall = Floor(3000, 30); // Upright, at x = 1000.
        wall.place.turn = About({0, 1, 0}, 90);
        AddStill(world, wall, {1000, 0, 0});
        const float size = in(0.5f, 8);
        Body body = Thing({Box({size, size * in(0.1f, 1), size * in(0.1f, 1)})},
                          {in(-500, 500), in(-500, 500), in(100, 600)}, in(0.3f, 30));
        body.place.turn = About({in(-1, 1), in(-1, 1), in(-1, 1)}, in(0, 360));
        body.speed = {in(5000, 60000), in(-9000, 9000), in(-60000, 3000)};
        body.spin = {in(-90, 90), in(-90, 90), in(-90, 90)};
        const BodyId id = world.Add(body);
        // Until it leaves the wall and the floor at their edges, it is on this side of both.
        bool on = true;
        for (int step = 0; step < 60 && on; ++step)
        {
            CHECK(world.Step());
            const Vec at = world.Read(id).place.at;
            on = std::abs(at.x) < 2900 && std::abs(at.y) < 2900 && at.z < 2900;
            if (on && (at.z < -2 || at.x > 1002))
            {
                ++through;
                on = false;
            }
        }
    }
    CHECK_EQ(through, 0);

    // One thing against another, without a floor.
    Settings settings;
    settings.gravity = {};
    World world(settings);
    const BodyId hit = world.Add(Thing({Box({10, 10, 10})}, {500, 0, 0}, 10));
    Body bolt = Thing({Box({3, 0.5f, 0.5f})}, {0, 0, 0}, 1);
    bolt.speed = {30000, 0, 0};
    world.Add(bolt);
    int told = 0;
    float speed = 0;
    Steps(world, 20,
          [&]
          {
              for (const Touch& touch : world.Touches())
                  if (touch.begins)
                  {
                      ++told;
                      speed = touch.speed;
                  }
          });
    CHECK_EQ(told, 1);
    CHECK(std::abs(speed - 30000) < 300);
    CHECK(world.Read(hit).speed.x > 2000);
}
