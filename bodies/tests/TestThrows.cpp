// Many things thrown about, for what must never happen. A program of its own, since it takes the longest.
#include "Places.h"

#include <random>

using namespace places;

namespace
{
// How low it comes. Of what is round, the middle of its lowest end.
float Lowest(const Piece& piece, const Place& place)
{
    std::vector<Vec> points;
    if (piece.kind == Piece::Kind::Hull || piece.kind == Piece::Kind::Mesh)
        points = piece.points;
    if (piece.kind == Piece::Kind::Box)
        for (int i = 0; i < 8; ++i)
            points.push_back({i & 1 ? piece.half.x : -piece.half.x, i & 2 ? piece.half.y : -piece.half.y,
                              i & 4 ? piece.half.z : -piece.half.z});
    if (piece.kind == Piece::Kind::Capsule || piece.kind == Piece::Kind::Cylinder)
        points = {piece.ends[0], piece.ends[1]};
    if (piece.kind == Piece::Kind::Sphere)
        points = {{0, 0, 0}};
    const Turn& t = place.turn;
    float lowest = 1e9f;
    for (const Vec& p : points)
        lowest = std::min(lowest, 2 * (t.x * t.z - t.w * t.y) * p.x + 2 * (t.y * t.z + t.w * t.x) * p.y +
                                      (1 - 2 * (t.x * t.x + t.y * t.y)) * p.z);
    return place.at.z + lowest;
}
} // namespace

// Thin floors whose triangles face any way, and things of every kind thrown at them as fast as the game can.
TEST_CASE("nothing falls through a floor, blows up or stays awake for ever")
{
    std::mt19937 random(11);
    std::uniform_real_distribution<float> any(-1, 1), part(0, 1);
    int through = 0, sunk = 0, wild = 0, awake = 0, thrown = 0;
    for (int round = 0; round < 40; ++round)
    {
        World world;
        AddStill(world, Floor(2000, 10));
        // Walls, so that nothing leaves the floor.
        for (const Vec side : {Vec{1, 0, 0}, Vec{-1, 0, 0}, Vec{0, 1, 0}, Vec{0, -1, 0}})
            AddStill(world, Box({side.x != 0 ? 200.0f : 2400.0f, side.y != 0 ? 200.0f : 2400.0f, 8000}),
                     {side.x * 2150, side.y * 2150, 7000});
        std::vector<BodyId> things;
        std::vector<Piece> pieces;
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
            pieces.push_back(piece);
        }
        thrown += static_cast<int>(things.size());
        Steps(world, 900,
              [&]
              {
                  for (const State& now : world.Moved())
                      wild += !(Length(now.speed) < 6000) || !(std::abs(now.place.at.z) < 9000);
              });
        // What is round may roll on for long, as nothing but the air brakes it, and what it leans against or pushes
        // stays awake with it.
        std::vector<State> rolling, waiting;
        for (size_t i = 0; i < things.size(); ++i)
        {
            const State state = world.Read(things[i]);
            const float lowest = Lowest(pieces[i], state.place);
            through += lowest < -100;
            sunk += lowest < -1;
            const bool round_ = pieces[i].kind == Piece::Kind::Sphere || pieces[i].kind == Piece::Kind::Capsule ||
                                pieces[i].kind == Piece::Kind::Cylinder;
            if (state.awake)
                (round_ ? rolling : waiting).push_back(state);
        }
        for (size_t i = 0; i < rolling.size(); ++i)
            for (size_t j = waiting.size(); j-- > 0;)
                if (Far(rolling[i].place, waiting[j].place) < 40)
                {
                    rolling.push_back(waiting[j]);
                    waiting.erase(waiting.begin() + static_cast<std::ptrdiff_t>(j));
                }
        awake += static_cast<int>(waiting.size());
    }
    CHECK_EQ(through, 0);
    CHECK_EQ(sunk, 0);
    CHECK_EQ(wild, 0);
    CHECK_EQ(awake, 0);
    CHECK_EQ(thrown, 800);
}

// Jolt does not look ahead along a turning, so this is the part's own guard.
TEST_CASE("long thin things that spin as fast as they can do not fall through either")
{
    std::mt19937 random(5);
    std::uniform_real_distribution<float> any(-1, 1), part(0, 1);
    int through = 0;
    for (int round = 0; round < 20; ++round)
    {
        World world;
        AddStill(world, Floor(2000, 10));
        std::vector<BodyId> things;
        for (int i = 0; i < 20; ++i)
        {
            Piece piece;
            piece.kind = i % 2 ? Piece::Kind::Capsule : Piece::Kind::Box;
            piece.half = {14, 1, 0.5f};
            piece.ends[0] = {-14, 0, 0};
            piece.ends[1] = {14, 0, 0};
            piece.radius = 0.6f;
            Body body = Thing({piece}, {any(random) * 1000, any(random) * 1000, 10 + 40 * part(random)}, 5);
            body.place.turn = About({any(random), any(random), 0.1f}, 180 * any(random));
            body.speed = {any(random) * 300, any(random) * 300, -1000 * part(random)};
            body.spin = {any(random) * 94, any(random) * 94, any(random) * 94};
            body.awake = true;
            things.push_back(world.Add(body));
        }
        Steps(world, 180);
        for (const BodyId id : things)
            through += world.Read(id).place.at.z < -2;
    }
    CHECK_EQ(through, 0);
}
