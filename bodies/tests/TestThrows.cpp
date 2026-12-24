// Many things thrown about, for what must never happen. A program of its own, since it takes the longest.
#include "Places.h"

#include <map>
#include <random>

using namespace places;

// Thin floors whose triangles face any way, and things of every kind thrown at them as fast as the game can.
TEST_CASE("nothing falls through a floor, blows up or stays awake for ever")
{
    std::mt19937 random(11);
    std::uniform_real_distribution<float> any(-1, 1), part(0, 1);
    int through = 0, wild = 0, awake = 0, thrown = 0;
    for (int round = 0; round < 40; ++round)
    {
        World world;
        AddStill(world, Floor(2000, 10));
        // Walls, so that nothing leaves the floor.
        for (const Vec side : {Vec{1, 0, 0}, Vec{-1, 0, 0}, Vec{0, 1, 0}, Vec{0, -1, 0}})
            AddStill(world, Box({side.x != 0 ? 200.0f : 2400.0f, side.y != 0 ? 200.0f : 2400.0f, 8000}),
                     {side.x * 2150, side.y * 2150, 7000});
        std::vector<BodyId> things;
        std::map<std::uint32_t, bool> kinds; // Whether it has corners.
        for (int i = 0; i < 20; ++i)
        {
            Piece piece;
            piece.kind = static_cast<Piece::Kind>(i % 6);
            const float size = 1 + 14 * part(random), thin = 0.5f + 3 * part(random);
            piece.half = {size, size * 0.7f, thin};
            piece.radius = thin;
            piece.rounding = 0.7f;
            piece.ends[0] = {-size, 0, 0};
            piece.ends[1] = {size, 0, 0};
            for (int p = 0; p < 9; ++p)
                piece.points.push_back({any(random) * size, any(random) * size, any(random) * thin});
            piece.corners = {0, 1, 2, 3, 4, 5, 6, 7, 8};
            Body body = Thing({piece}, {any(random) * 1500, any(random) * 1500, 60 + 300 * part(random)},
                              0.3f + 30 * part(random));
            body.place.turn = About({any(random), any(random), 0.1f}, 180 * any(random));
            const float speed = 3000 * part(random);
            body.speed = {any(random) * speed, any(random) * speed, -speed};
            body.spin = {any(random) * 30, any(random) * 30, any(random) * 30};
            things.push_back(world.Add(body));
            kinds[things.back().value] =
                piece.kind == Piece::Kind::Box || piece.kind == Piece::Kind::Hull || piece.kind == Piece::Kind::Mesh;
        }
        thrown += static_cast<int>(things.size());
        Steps(world, 900,
              [&]
              {
                  for (const State& now : world.Moved())
                      wild += !(Length(now.speed) < 6000) || !(std::abs(now.place.at.z) < 9000);
              });
        for (const BodyId id : things)
        {
            through += world.Read(id).place.at.z < -2;
            // What is round rolls on for long, as nothing but the air brakes it.
            const State state = world.Read(id);
            awake += state.awake && (kinds[id.value] || Length(state.speed) > 400);
        }
    }
    CHECK_EQ(through, 0);
    CHECK_EQ(wild, 0);
    CHECK_EQ(awake, 0);
    CHECK_EQ(thrown, 800);
}
