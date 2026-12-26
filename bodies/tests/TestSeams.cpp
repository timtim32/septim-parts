// Floors that are laid out of many bodies, and things that roll and slide over them.
#include "Places.h"

#include <array>
#include <random>

using namespace places;

namespace
{
constexpr float APART = 440, HALF = 224; // Of the boxes of a floor in the game, which overlap by 8. [measured]

struct Tiles
{
    float half = HALF;
    float second = 0;       // How much higher the second row is, and all after it.
    bool triangles = false; // Two for each tile, or a box.
    bool one = false;       // All tiles in one body.
};

Piece Tile(const Tiles& tiles, float half)
{
    if (tiles.triangles)
        return Floor(half, 1);
    Piece box = Box({half, half, 64});
    box.place.at.z = -64;
    return box;
}

// The second row begins at y = 0. Without `tiles` it is a floor of one piece.
void Lay(World& world, const Tiles* tiles)
{
    std::vector<Piece> pieces;
    for (int row = -1; row < 5 && tiles != nullptr; ++row)
        for (int column = -1; column < 2; ++column)
        {
            const Vec at = {static_cast<float>(column) * APART, static_cast<float>(row) * APART + HALF,
                            row >= 0 ? tiles->second : 0};
            Piece piece = Tile(*tiles, tiles->half);
            if (!tiles->one)
            {
                AddStill(world, piece, at);
                continue;
            }
            piece.place.at = {at.x, at.y, at.z + piece.place.at.z};
            pieces.push_back(piece);
        }
    if (tiles == nullptr)
        pieces.push_back(Tile(Tiles(), 4000));
    if (pieces.empty())
        return;
    Body floor;
    floor.shape = Shape::Make(pieces, Shape::For::Still);
    CHECK(static_cast<bool>(world.Add(floor)));
}

Turn Then(const Turn& a, const Turn& b) // First b.
{
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

// The roll of cloth of the game. Its axis goes along y, beside its place. [measured]
constexpr float THICK = 5.61f, BESIDE = 5.43f;
Body Cloth(float weight = 34)
{
    Piece thick;
    thick.kind = Piece::Kind::Capsule;
    thick.radius = THICK;
    thick.ends[0] = {0, -24.95f, BESIDE};
    thick.ends[1] = {0, 24.95f, BESIDE};
    Piece thin = thick;
    thin.radius = 1.91f;
    thin.ends[0].y = -34.4f;
    thin.ends[1].y = 34.4f;
    Body body = Thing({thick, thin}, {}, weight);
    body.damping = 0.1f;
    body.spinDamping = 0.05f;
    body.middle = {0, 0.36f, BESIDE};
    body.inertia[0] = body.inertia[8] = 9925;
    body.inertia[4] = 494;
    return body;
}

struct Way
{
    float up = 0;   // The largest gain of speed upwards in a step while it is over a seam: landing is none.
    float lost = 0; // The largest share of its speed forward that it lost over one.
    float highest = 0;
    int seams = 0; // That it came over.
    Vec end;
};

// Goes for 3.2 seconds, and looks from 10 before each edge to 9 behind it.
Way Go(World& world, BodyId id)
{
    Way way;
    State before = world.Read(id);
    float came = 0;
    for (int step = 0; step < 192; ++step)
    {
        CHECK(world.Step());
        const State now = world.Read(id);
        way.highest = std::max(way.highest, now.place.at.z);
        for (const float edge : {0.0f, APART, 2 * APART})
        {
            const float from = before.place.at.y - edge, to = now.place.at.y - edge;
            if (from < -10 && to >= -10)
                came = before.speed.y;
            if (from <= 9 && to >= -10)
                way.up = std::max(way.up, now.speed.z - std::max(before.speed.z, 0.0f));
            if (from <= 9 && to > 9)
            {
                way.lost = std::max(way.lost, 1 - now.speed.y / came);
                ++way.seams;
            }
        }
        before = now;
    }
    way.end = before.place.at;
    return way;
}

Way Roll(float speed, float turned, const Tiles* tiles)
{
    World world;
    Lay(world, tiles);
    Body cloth = Cloth();
    // It lies still with its place 9 high and starts at 12, so its axis is lower by as much as that takes.
    const float about = 180 - std::acos((9 - THICK) / BESIDE) * 180 / 3.14159265f;
    cloth.place = {{32, -124, 12}, Then(About({0, 0, 1}, 90 + turned), About({0, 1, 0}, about))};
    cloth.speed = {0, speed, 0};
    cloth.spin = {-speed / THICK, 0, 0};
    return Go(world, world.Add(cloth));
}

std::vector<Piece> Flat(int kind)
{
    Piece piece = Box({8, 5, 2});
    if (kind == 1)
        piece = Box({12, 9, 0.3f});
    if (kind == 1)
        piece.rounding = 0.7f;
    if (kind == 2)
    {
        piece.kind = Piece::Kind::Cylinder;
        piece.radius = 9;
        piece.ends[0] = {0, 0, -1.5f};
        piece.ends[1] = {0, 0, 1.5f};
    }
    if (kind == 3)
    {
        piece.kind = Piece::Kind::Hull;
        piece.rounding = 0.7f;
        piece.points = {{-14, -2, 0}, {-14, 2, 0}, {14, 0, 0}, {0, -3, 1}, {0, 3, 1}, {0, -3, -1}, {0, 3, -1}};
    }
    return {piece};
}
} // namespace

// The ten starts that were measured, over the first two seams. The same on a floor of one piece is what is right.
TEST_CASE("a roll goes over the seams of a floor as if it were of one piece")
{
    const Tiles tiles;
    for (const float speed : {100.0f, 200.0f, 300.0f, 400.0f, 500.0f})
        for (const float turned : {0.0f, 5.0f})
        {
            const Way way = Roll(speed, turned, &tiles), whole = Roll(speed, turned, nullptr);
            CHECK(way.seams >= (speed > 250 ? 2 : 1));
            CHECK(way.up < 30);
            CHECK(way.lost < 0.05f);
            // Its place goes round its axis, so rolling gives up to 11.04 where lying gives 9. 6 more is allowed.
            CHECK(way.highest < THICK + BESIDE + 6);
            CHECK(way.highest < whole.highest + 0.5f);
            CHECK(Length(Less(way.end, whole.end)) < 3);
        }
}

TEST_CASE("a real edge still stops or lifts a roll")
{
    Tiles tiles;
    tiles.second = 3;
    for (const float speed : {100.0f, 200.0f, 300.0f, 400.0f, 500.0f})
        for (const float turned : {0.0f, 5.0f})
        {
            const Way way = Roll(speed, turned, &tiles);
            CHECK(way.up > 25);
            CHECK(way.end.y < 10 || way.highest > THICK + BESIDE + 3);
        }
}

TEST_CASE("what is flat slides over the seams of a floor as if it were of one piece")
{
    const auto slide = [](int kind, float speed, int turn, const Tiles* tiles)
    {
        World world;
        Lay(world, tiles);
        Body body = Thing(Flat(kind), {32, -60, 2.4f});
        body.place.turn = About({0, 0, 1}, static_cast<float>(turn) * 15);
        body.speed = {0, speed, 0};
        return Go(world, world.Add(body));
    };
    for (int kind = 0; kind < 4; ++kind)
        for (const float speed : {150.0f, 300.0f, 500.0f})
            for (int turn = static_cast<int>(speed) / 150 % 2; turn < 12; turn += 2)
            {
                const Way whole = slide(kind, speed, turn, nullptr);
                for (const bool triangles : {false, true})
                    for (const bool one : {false, true})
                        for (const float half : {HALF, APART / 2}) // Over each other, and just beside each other.
                        {
                            Tiles tiles;
                            tiles.triangles = triangles;
                            tiles.one = one;
                            tiles.half = half;
                            const Way way = slide(kind, speed, turn, &tiles);
                            CHECK(way.up < 30);
                            CHECK(way.highest < whole.highest + 0.5f);
                            CHECK(Length(Less(way.end, whole.end)) < 12);
                        }
            }
}

// Small tiles that lie over each other, just beside each other, or a little apart, and not all quite as high.
TEST_CASE("nothing sinks into a seam of a floor")
{
    std::mt19937 random(7);
    std::uniform_real_distribution<float> any(-1, 1), part(0, 1);
    float deepest = 0, sunk = 0; // On the way, for a moment when an end that turns comes down, and at rest.
    for (const bool triangles : {false, true})
        for (const float apart : {38.0f, 40.0f, 40.05f, 40.3f})
            for (const float uneven : {0.0f, 0.05f, 0.3f})
            {
                World world;
                for (int i = 0; i < 400; ++i)
                {
                    Tiles tiles;
                    tiles.triangles = triangles;
                    AddStill(world, Tile(tiles, 20),
                             {static_cast<float>(i % 20 - 10) * apart, static_cast<float>(i / 20 - 10) * apart,
                              uneven * any(random)});
                }
                std::vector<BodyId> things;
                std::vector<Piece> pieces;
                for (int i = 0; i < 40; ++i)
                {
                    const float size = 1 + 9 * part(random), thin = 0.5f + part(random);
                    Piece piece = Box({size, size * 0.6f, thin});
                    piece.kind = std::array<Piece::Kind, 4>{Piece::Kind::Sphere, Piece::Kind::Box, Piece::Kind::Capsule,
                                                            Piece::Kind::Hull}[static_cast<size_t>(i % 4)];
                    piece.radius = thin;
                    piece.ends[0] = {-size, 0, 0};
                    piece.ends[1] = {size, 0, 0};
                    for (int p = 0; p < 9; ++p)
                        piece.points.push_back({any(random) * size, any(random) * size, any(random) * thin});
                    Body body = Thing({piece}, {static_cast<float>(i % 8 - 4) * 40, static_cast<float>(i / 8 - 2) * 40,
                                                12 + 20 * part(random)});
                    body.place.turn = About({any(random), any(random), 0.1f}, 180 * any(random));
                    body.speed = {300 * any(random), 300 * any(random), -500 * part(random)};
                    things.push_back(world.Add(body));
                    pieces.push_back(piece);
                }
                Steps(world, 240,
                      [&]
                      {
                          for (size_t i = 0; i < things.size(); ++i)
                          {
                              const Place place = world.Read(things[i]).place;
                              if (std::max(std::abs(place.at.x), std::abs(place.at.y)) > 360)
                                  continue;
                              const float deep = -Lowest(pieces[i], place) - uneven;
                              deepest = std::max(deepest, deep);
                              if (!world.Read(things[i]).awake)
                                  sunk = std::max(sunk, deep);
                          }
                      });
            }
    CHECK(deepest < 4);
    CHECK(sunk < 0.1f);
}

// Each side of a ridge lies under the plane of the other, and yet both must hold.
TEST_CASE("a ridge holds what falls on it")
{
    constexpr float LEAN = 12, HIGH = 10;
    const float lean = LEAN * 3.14159265f / 180;
    float deepest = -100;
    for (int kind = 0; kind < 4; ++kind)
        for (int i = 0; i < 24; ++i)
        {
            World world;
            for (const float side : {-1.0f, 1.0f})
            {
                Body slope;
                slope.shape = Shape::Make({Box({100, 100, 20})}, Shape::For::Still);
                slope.place = {{0, side * (100 * std::cos(lean) - 20 * std::sin(lean)),
                                -100 * std::sin(lean) - 20 * std::cos(lean)},
                               About({1, 0, 0}, -side * LEAN)};
                world.Add(slope);
            }
            Body body = Thing(Flat(kind), {0, static_cast<float>(i % 6 - 3), HIGH});
            body.place.turn = About({0, 0, 1}, static_cast<float>(i) * 15);
            body.speed = {0, static_cast<float>(i % 5 - 2) * 60, -static_cast<float>(i % 4) * 100};
            const BodyId id = world.Add(body);
            Steps(world, 60,
                  [&]
                  {
                      const Vec at = world.Read(id).place.at;
                      if (std::max(std::abs(at.x), std::abs(at.y)) < 80) // How far its middle is over the slope.
                          deepest = std::max(deepest, -(at.z + std::abs(at.y) * std::tan(lean)) * std::cos(lean));
                  });
        }
    CHECK(deepest < -0.3f); // The thinnest is 0.7 thick from its middle.
}
