// Telekinesis: held from far away, thrown and dropped.
#include "Places.h"

#include <cstdio>
#include <random>

using namespace places;

namespace
{
Piece Capsule(float half, float radius)
{
    Piece piece;
    piece.kind = Piece::Kind::Capsule;
    piece.ends[0] = {0, 0, -half};
    piece.ends[1] = {0, 0, half};
    piece.radius = radius;
    return piece;
}

struct Kind
{
    const char* name;
    std::vector<Piece> pieces;
    float weight;
};

std::vector<Kind> Kinds()
{
    Piece roll = Capsule(18, 5);
    Piece blade = Box({1.2f, 24, 0.6f});
    return {{"book", {Box({9, 12.7f, 2})}, 1.3f},
            {"sword", {blade}, 10},
            {"roll of cloth", {roll}, 34},
            {"coin", {Box({1.2f, 1.2f, 0.4f})}, 0.1f}};
}

// Up over 124 in 0.4 second, a second of rest, a quarter turn at 229 away in half a second, and rest.
Vec Wanted(float time)
{
    const float up = std::min(time / 0.4f, 1.0f), round = std::min(std::max(time - 1.4f, 0.0f) / 0.5f, 1.0f);
    const float turn = round * 1.5707963f;
    return {229 * std::sin(turn), 229 * std::cos(turn), 124 * up};
}
} // namespace

TEST_CASE("telekinesis trails, catches up and hangs still, whatever the thing weighs")
{
    for (const Kind& kind : Kinds())
        for (const int rate : {30, 60, 144})
        {
            World world;
            Body body = Thing(kind.pieces, {0, 229, 0}, kind.weight);
            const BodyId id = world.Add(body);
            CHECK(world.Hold(id, Grip::Far(), Wanted(0)));
            float lift = 0, turn = 0, top = 0, spin = 0, last = 1e9f;
            int there = 0;
            Vec to = Wanted(0);
            for (int step = 1; step <= 60 * 4; ++step)
            {
                // The game moves the place once a frame, not once a step.
                const float time = std::floor(static_cast<float>(step * rate) / 60 + 0.001f) / static_cast<float>(rate);
                to = Wanted(time);
                CHECK(world.MoveHold(id, to));
                CHECK(world.Step());
                const State now = world.Read(id);
                const float off = Length(Less(to, now.place.at));
                (time < 1.4f ? lift : turn) = std::max(time < 1.4f ? lift : turn, off);
                top = std::max(top, Length(now.speed));
                spin = std::max(spin, Length(now.spin));
                if (time >= 1.9f)
                {
                    CHECK(off < last + 0.05f); // Never past it and back.
                    last = off;
                    if (there == 0 && off < 3)
                        there = step;
                }
            }
            const State now = world.Read(id);
            if (rate == 60)
                std::printf(
                    "telekinesis, %s: trails %.1f and %.1f, fastest %.0f, there after %.2f s, hangs %.2f under, "
                    "spin %.3f\n",
                    kind.name, lift, turn, top, static_cast<float>(there) / 60 - 1.9f, to.z - now.place.at.z, spin);
            CHECK(lift > 30 && lift < 42);
            CHECK(turn > 68 && turn < 84); // The hand: 23 to 25.
            CHECK(top > 650 && top < 760);
            CHECK(there > 0 && static_cast<float>(there) / 60 - 1.9f < 0.45f);
            CHECK(to.z - now.place.at.z > 0.5f && to.z - now.place.at.z < 2.5f);
            CHECK(Length(now.speed) < 0.1f);
            CHECK(std::abs(now.place.turn.w) > 0.999f); // It lies as it lay, to within 5 degrees.
        }
}

TEST_CASE("what telekinesis lets go falls straight down, also after a long time")
{
    for (const float seconds : {0.0f, 0.5f, 20.0f})
    {
        World world;
        const BodyId id = world.Add(Thing({Box({9, 12, 2})}, {0, 0, 0}, 1.3f));
        CHECK(world.Hold(id, Grip::Far(), {seconds == 0 ? 300.0f : 0.0f, 0, 0}));
        Steps(world, 6 + static_cast<int>(seconds * 60));
        const Vec from = world.Read(id).place.at;
        CHECK(world.LetGo(id));
        CHECK(world.SetSpeed(id, {}, {}));
        const float falls[] = {9, 17, 26, 34};
        for (const float speed : falls)
        {
            Steps(world, 1);
            CHECK(std::abs(world.Read(id).speed.z + speed) < 0.6f);
        }
        Steps(world, 56);
        const State now = world.Read(id);
        CHECK(now.awake);
        CHECK(from.z - now.place.at.z > 230);
        CHECK(std::hypot(now.place.at.x - from.x, now.place.at.y - from.y) < 0.01f);
    }
}

TEST_CASE("a thrown thing keeps its speed but for its damping")
{
    for (const Kind& kind : Kinds())
    {
        World world;
        const BodyId id = world.Add(Thing(kind.pieces, {}, kind.weight));
        CHECK(world.Hold(id, Grip::Far(), {40, 0, 0}));
        Steps(world, 10);
        CHECK(world.LetGo(id));
        CHECK(world.SetSpeed(id, {1377, 0, 0}, {}));
        Steps(world, 42);
        const State now = world.Read(id);
        CHECK(now.speed.x > 1270 && now.speed.x < 1377); // The game: 1286.
        CHECK(Length(now.spin) < 0.05f);
    }
}

// A room of single triangles with a person in it. 23 in a step is more than most of these things are thick.
TEST_CASE("nothing that is thrown or pulled by telekinesis goes through a wall, a floor or a person")
{
    std::mt19937 random(7);
    const auto any = [&](float from, float to)
    { return from + (to - from) * static_cast<float>(random() % 100001) / 100000; };
    constexpr float HALF = 120;
    const std::vector<Kind> kinds = Kinds();
    float out = 0, inPerson = 0;
    int thrown = 0;
    for (int round = 0; round < 400; ++round)
    {
        World world;
        for (int wall = 0; wall < 6; ++wall)
        {
            Place place;
            const float side = wall % 2 == 0 ? 1.0f : -1.0f;
            // The floor looks up. Turned about x or y each wall looks into the room.
            if (wall < 2)
            {
                place.turn = About({1, 0, 0}, wall == 0 ? 0.0f : 180.0f);
                place.at.z = -HALF * side;
            }
            else if (wall < 4)
            {
                place.turn = About({1, 0, 0}, 90 * side);
                place.at.y = HALF * side;
            }
            else
            {
                place.turn = About({0, 1, 0}, -90 * side);
                place.at.x = HALF * side;
            }
            Body still;
            still.shape = Shape::Make({Floor(200, 4)}, Shape::For::Still);
            still.place = place;
            CHECK(static_cast<bool>(world.Add(still)));
        }
        Body person;
        person.shape = Shape::Make({Capsule(44, 20)}, Shape::For::Loose);
        person.motion = Motion::Driven;
        person.weight = 80;
        const BodyId man = world.Add(person);
        CHECK(static_cast<bool>(man));

        const Kind& kind = kinds[static_cast<size_t>(round) % kinds.size()];
        Vec at = {any(-80, 80), any(-80, 80), any(-80, 80)};
        if (std::hypot(at.x, at.y) < 55)
            at.x = at.x < 0 ? -70.0f : 70.0f;
        Body body = Thing(kind.pieces, at, kind.weight);
        body.place.turn = About({any(-1, 1), any(-1, 1), 1}, any(0, 360));
        const BodyId id = world.Add(body);
        const bool pull = round % 5 == 4;
        Vec way = {any(-1, 1), any(-1, 1), any(-1, 1)};
        if (round % 3 == 0) // At the person.
            way = {-at.x, -at.y, any(-20, 20)};
        const float length = std::max(Length(way), 0.01f);
        way = {way.x / length, way.y / length, way.z / length};
        if (pull) // To a place far outside.
            CHECK(world.Hold(id, Grip::Far(), {way.x * 900, way.y * 900, way.z * 900}));
        else
        {
            CHECK(world.Hold(id, Grip::Far(), at));
            Steps(world, 5);
            CHECK(world.LetGo(id));
            CHECK(world.SetSpeed(id, {way.x * 1377, way.y * 1377, way.z * 1377}, {}));
            ++thrown;
        }
        Steps(world, 90,
              [&]
              {
                  const Vec now = world.Read(id).place.at;
                  out = std::max({out, std::abs(now.x), std::abs(now.y), std::abs(now.z)});
                  const float up = std::max(std::abs(now.z) - 44, 0.0f);
                  inPerson = std::max(inPerson, 20 - std::hypot(now.x, now.y, up));
              });
    }
    std::printf("%d throws at 1377: the middle at most %.2f of %.0f out, %.2f deep in a person of 20\n", thrown, out,
                HALF, inPerson);
    CHECK(out < HALF);
    CHECK(inPerson < 5);
}
