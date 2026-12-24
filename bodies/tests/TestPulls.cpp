// Blows, wind, water, the hand, what is driven, and other sizes.
#include "Places.h"

using namespace places;

namespace
{
// Nothing slows it down, and it weighs as much about every axis.
Body Ball(Vec at, float weight = 1)
{
    Piece ball;
    ball.kind = Piece::Kind::Sphere;
    ball.radius = 5;
    Body body = Thing({ball}, at, weight);
    body.damping = body.spinDamping = 0;
    return body;
}

Settings NoGravity()
{
    Settings settings;
    settings.gravity = {};
    return settings;
}
} // namespace

TEST_CASE("a blow gives speed by weight, and spin when it is beside the middle")
{
    World world(NoGravity());
    Body body = Ball({}, 4);
    body.awake = false;
    const BodyId id = world.Add(body);
    CHECK(world.Push(id, {400, 0, 0}, {0, 0, 0}));
    CHECK(std::abs(world.Read(id).speed.x - 100) < 0.01f);
    CHECK(Length(world.Read(id).spin) < 0.001f);
    CHECK(world.Read(id).awake);
    // 80 at 5 over the middle, against 2/5 of 4 times 5 squared.
    CHECK(world.Push(id, {80, 0, 0}, {0, 0, 5}));
    CHECK(std::abs(world.Read(id).spin.y - 10) < 0.01f);
    CHECK(world.AddSpeed(id, {0, 7, 0}, {1, 0, 0}));
    CHECK(std::abs(world.Read(id).speed.y - 7) < 0.01f);
    CHECK(std::abs(world.Read(id).spin.x - 1) < 0.01f);

    CHECK(!world.Push(id, {BAD, 0, 0}, {}));
    CHECK(!world.Push(id, {1, 0, 0}, {0, BAD, 0}));
    CHECK(!world.AddSpeed(id, {0, 0, BAD}));
    CHECK(!world.Push(AddStill(world, Box({5, 5, 5}), {900, 0, 0}), {1, 0, 0}, {}));
    CHECK(!world.Push(BodyId(), {1, 0, 0}, {}));
}

TEST_CASE("wind blows for one step")
{
    World world(NoGravity());
    const BodyId id = world.Add(Ball({}, 2));
    CHECK(world.Blow(id, {1200, 0, 0}));
    Steps(world, 1);
    CHECK(std::abs(world.Read(id).speed.x - 10) < 0.01f);
    Steps(world, 5);
    CHECK(std::abs(world.Read(id).speed.x - 10) < 0.01f);
}

TEST_CASE("in water a thing floats, comes to rest, and falls again when it leaves")
{
    World world;
    const BodyId id = world.Add(Ball({0, 0, 100}));
    CHECK(world.AddSpeed(id, {200, 0, 0}, {0, 0, 5}));
    Medium water;
    water.gravity = 0;
    water.brakeUp = 2;
    water.brakeSideways = 4;
    water.brakeSpin = 3;
    CHECK(world.Enter(id, water));
    Steps(world, 60);
    CHECK(std::abs(world.Read(id).speed.x - 200 * std::exp(-4.0f)) < 1.5f);
    CHECK(std::abs(world.Read(id).spin.z - 5 * std::exp(-3.0f)) < 0.05f);
    Steps(world, 240);
    CHECK(world.Read(id).awake); // It lies still, but the water may move.
    water.gravity = -0.2f;
    CHECK(world.Enter(id, water));
    Steps(world, 30);
    CHECK(world.Read(id).place.at.z > 105);
    CHECK(world.Leave(id));
    CHECK(!world.Leave(id));
    Steps(world, 60);
    CHECK(world.Read(id).speed.z < -300);
    // Carried beside its middle, it turns that side up.
    const BodyId other = world.Add(Ball({500, 0, 100}));
    water.gravity = 0;
    water.beside = {3, 0, 0};
    CHECK(world.Enter(other, water));
    Steps(world, 600);
    const Turn turn = world.Read(other).place.turn;
    CHECK(2 * (turn.x * turn.z - turn.w * turn.y) > 0.98f); // How far up its x points.
    water.brakeUp = BAD;
    CHECK(!world.Enter(id, water));
}

TEST_CASE("a held thing hangs just under the hand, whatever it weighs")
{
    for (const float weight : {0.1f, 3.0f, 300.0f})
    {
        World world;
        const BodyId id = world.Add(Thing({Box({9, 12, 2})}, {0, 0, 0}, weight));
        Grip grip;
        CHECK(world.Hold(id, grip, {0, 0, 50}));
        Steps(world, 240);
        const float under = 50 - world.Read(id).place.at.z;
        CHECK(under > 0.4f && under < 1.0f);
        CHECK(world.Read(id).awake); // A held thing never sleeps.

        // It follows, and is let go with the speed it has.
        float x = 0, most = 0;
        Steps(world, 60,
              [&]
              {
                  most = std::max(most, x - world.Read(id).place.at.x);
                  x += 4;
                  CHECK(world.MoveHold(id, {x, 0, 50}));
              });
        CHECK(most < 30);
        CHECK(world.LetGo(id));
        CHECK(!world.LetGo(id));
        CHECK(!world.MoveHold(id, {}));
        CHECK(world.Read(id).speed.x > 150);
        Steps(world, 30);
        CHECK(world.Read(id).place.at.z < 0);
    }
}

TEST_CASE("a hand is not endlessly strong")
{
    World world;
    AddStill(world, Box({100, 100, 10}), {0, 0, -10});
    AddStill(world, Box({5, 100, 100}), {60, 0, 100}); // A wall between the thing and the hand.
    const BodyId id = world.Add(Thing({Box({5, 5, 5})}, {0, 0, 5.1f}));
    CHECK(world.Hold(id, Grip(), {500, 0, 20}));
    float top = 0;
    Steps(world, 240, [&] { top = std::max(top, Length(world.Read(id).speed)); });
    CHECK(top < 500);
    CHECK(world.Read(id).place.at.x < 51);
    Grip weak;
    weak.most = 400; // Less than gravity.
    CHECK(world.Hold(id, weak, {0, 0, 80}));
    Steps(world, 120);
    CHECK(world.Read(id).place.at.z < 6);
    weak.loses = 2;
    CHECK(!world.Hold(id, weak, {}));
}

TEST_CASE("what is driven goes where the game says, pushes, and keeps its speed when it is let go")
{
    World world;
    AddStill(world, Box({500, 500, 10}), {0, 0, -10});
    Body beam = Thing({Box({5, 50, 5})}, {-100, 0, 6}, 20);
    beam.motion = Motion::Driven;
    const BodyId driven = world.Add(beam);
    const BodyId loose = world.Add(Thing({Box({5, 5, 5})}, {-60, 0, 5.1f}));
    float x = -100;
    Steps(world, 30,
          [&]
          {
              CHECK(std::abs(world.Read(driven).place.at.x - x) < 0.05f);
              x += 5;
              CHECK(world.Drive(driven, {{x, 0, 6}, {}}));
          });
    CHECK(world.Read(loose).place.at.x > x - 5);
    CHECK(std::abs(world.Read(driven).speed.x - 300) < 1);
    CHECK(world.SetMotion(driven, Motion::Loose));
    CHECK(std::abs(world.Read(driven).speed.x - 300) < 1);
    Steps(world, 10);
    CHECK(world.Read(driven).place.at.x > x + 20);

    // Without a new place it stands.
    CHECK(world.SetMotion(driven, Motion::Driven));
    const float at = world.Read(driven).place.at.x;
    CHECK(world.Drive(driven, {{at + 3, 0, 6}, {}}));
    Steps(world, 1);
    Steps(world, 20);
    CHECK(std::abs(world.Read(driven).place.at.x - at - 3) < 0.05f);

    CHECK(world.SetMotion(driven, Motion::Still));
    CHECK(!world.Drive(driven, {}));
    CHECK(!world.Push(driven, {1, 0, 0}, {}));
    CHECK(world.SetMotion(driven, Motion::Loose));
    CHECK(world.Read(driven).awake);

    // Triangles can be driven but never fall, and what was made still stays so.
    Body gate;
    gate.shape = Shape::Make({Floor(50, 2)}, Shape::For::Still);
    gate.place.at = {0, 0, 300};
    gate.motion = Motion::Driven;
    const BodyId moves = world.Add(gate);
    CHECK(world.Drive(moves, {{0, 0, 290}, {}}));
    CHECK(!world.SetMotion(moves, Motion::Loose));
    CHECK(!world.SetMotion(AddStill(world, Box({5, 5, 5}), {900, 0, 0}), Motion::Driven));
}

TEST_CASE("a thing of another size turns as if it had been made so")
{
    World world(NoGravity());
    const BodyId id = world.Add(Ball({}, 2));
    CHECK(world.SetSize(id, 2));
    CHECK(world.SetSize(id, 3)); // Of what it was, not of what it is.
    CHECK(world.Push(id, {0, 0, 180}, {15, 0, 0}));
    CHECK(std::abs(world.Read(id).speed.z - 90) < 0.05f);
    CHECK(std::abs(world.Read(id).spin.y + 180 * 15 / (0.4f * 2 * 225)) < 0.05f);
    CHECK(std::abs(world.Ray({100, 0, 0}, {-100, 0, 0}).point.x - 15) < 0.1f);
    CHECK(!world.SetSize(id, 0));
    CHECK(!world.SetSize(id, BAD));
}
