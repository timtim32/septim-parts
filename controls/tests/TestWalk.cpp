#include "Made.h"

namespace
{
struct Walker : Player
{
    Feet feet;
    Now now;
    Walk Go(Tilt stick = {})
    {
        Picture();
        return GoWalk(feet, controls, stick, now, settings);
    }
    void Tap(std::uint8_t key)
    {
        Key(key, true);
        Go();
        Key(key, false);
    }
};
constexpr std::uint8_t W = 0x11, S = 0x1F, A = 0x1E, D = 0x20, Q = 0x10, SHIFT = 0x2A, CAPS = 0x3A;
} // namespace

TEST_CASE("walk: with keys")
{
    Walker he;
    CHECK(!he.Go().Any());
    he.Key(W, true);
    Walk walk = he.Go();
    CHECK(walk.forward && !walk.byStick && !walk.runs && walk.speed == 1 && walk.ahead == 1 && walk.toRight == 0);
    he.Key(A, true);
    walk = he.Go();
    CHECK(walk.forward && walk.left);
    CHECK_LIKE(walk.toRight, -0.7071);
    CHECK_LIKE(walk.ahead, 0.7071);
    he.Key(S, true); // Both are set; who walks him says what wins.
    walk = he.Go();
    CHECK(walk.forward && walk.back && walk.ahead == 0 && walk.toRight == -1);
    he.Key(SHIFT, true);
    CHECK(he.Go().runs);
    he.Key(SHIFT, false);
    CHECK(!he.Go().runs);
}

TEST_CASE("walk: always running turns the key round")
{
    Walker he;
    he.Key(W, true);
    he.Tap(CAPS);
    CHECK(he.feet.alwaysRun);
    CHECK(he.Go().runs);
    CHECK(he.controls.Down(RUN) && !he.controls.AskPlayer(RUN).down); // Mods see it.
    he.Key(SHIFT, true);
    CHECK(!he.Go().runs);
    he.Key(SHIFT, false);
    he.Tap(CAPS);
    CHECK(!he.feet.alwaysRun && !he.Go().runs);
    CHECK(!he.controls.Down(RUN));
}

TEST_CASE("walk: on by itself")
{
    Walker he;
    he.Tap(Q);
    CHECK(he.feet.autoMove);
    Walk walk = he.Go();
    CHECK(walk.forward && walk.speed == 1);
    CHECK(he.controls.Down(FORWARD));
    he.Tap(Q);
    CHECK(!he.feet.autoMove && !he.Go().Any());
    for (const std::uint8_t key : {W, S, A, D})
    {
        he.Tap(Q);
        CHECK(he.Go().forward);
        he.Tap(key);
        CHECK(!he.feet.autoMove && !he.Go().Any());
    }
    // He holds W, taps Q and lets go of W.
    he.Key(W, true);
    he.Go();
    he.Tap(Q);
    he.Key(W, false);
    CHECK(he.Go().forward);
    CHECK_EQ(he.Says(FORWARD), "dpl"); // The key goes, the game goes on.
    CHECK(he.Go().forward);
    // A stick ends it when it leaves its rest.
    he.Go({0, -50});
    CHECK(!he.feet.autoMove);
    he.Tap(Q);
    // On a horse a side step steers.
    he.now.seat = Seat::Horse;
    he.Key(A, true);
    walk = he.Go();
    CHECK(he.feet.autoMove && walk.forward && walk.left);
    he.Key(A, false);
    walk = he.Go({80, 10});
    CHECK(he.feet.autoMove && walk.forward && walk.right && !walk.byStick && walk.sideByStick && !walk.runs);
    he.Go();
    he.Go({10, -80});
    CHECK(!he.feet.autoMove);
}

TEST_CASE("walk: with a stick")
{
    Walker he;
    // The eight directions, for whoever asks the actions.
    const struct
    {
        Tilt tilt;
        const char* on;
    } ways[] = {{{0, -40}, "f"},   {{30, -30}, "fr"}, {{40, 0}, "r"},     {{30, 30}, "br"}, {{0, 40}, "b"},
                {{-30, 30}, "bl"}, {{-40, 0}, "l"},   {{-30, -30}, "fl"}, {{16, -40}, "f"}, {{17, -40}, "fr"}};
    for (const auto& way : ways)
    {
        const Walk walk = he.Go(way.tilt);
        const auto on = [&](Action action, char c) { return he.controls.Down(action) ? std::string(1, c) : ""; };
        CHECK_EQ(on(FORWARD, 'f') + on(BACK, 'b') + on(LEFT, 'l') + on(RIGHT, 'r'), way.on);
        CHECK(walk.byStick && !walk.runs && !he.controls.Down(RUN));
        const double length = std::hypot(way.tilt.right, way.tilt.down);
        CHECK_LIKE(walk.toRight, way.tilt.right / length); // The angle of the stick.
        CHECK_LIKE(walk.ahead, -way.tilt.down / length);
    }
    // Full speed from half way on.
    CHECK_LIKE(he.Go({0, -25}).speed, 0.5);
    CHECK_LIKE(he.Go({-30, -25}).speed, 0.6);
    CHECK_LIKE(he.Go({0, 50}).speed, 1);
    CHECK_LIKE(he.Go({0, 80}).speed, 1);
    // Running from 90, of both together.
    CHECK(!he.Go({0, -89.9f}).runs && he.Go({0, -90}).runs);
    CHECK(!he.Go({63, -63}).runs && he.Go({64, -64}).runs);
    CHECK(he.controls.Down(RUN));
    // Always running does not count for it.
    he.feet.alwaysRun = true;
    CHECK(he.Go({0, -100}).runs && !he.Go({0, -60}).runs);
    // Keys after the stick go at full speed, and before it.
    he.Go({0, -10});
    he.Key(D, true);
    const Walk keys = he.Go({0, -10});
    CHECK(!keys.byStick && keys.speed == 1 && keys.right && !keys.forward && keys.runs);
    he.Key(D, false);
    // Only eight directions: on a horse, or when the ini says so.
    he.now.seat = Seat::Horse;
    CHECK_LIKE(he.Go({16, -40}).toRight, 0);
    CHECK_LIKE(he.Go({17, -40}).toRight, 0.7071);
    he.now.seat = Seat::Feet;
    he.settings.anyDirection = 0;
    CHECK_LIKE(he.Go({16, -40}).ahead, 1);
    // Also without a button for walking.
    for (const Action action : {FORWARD, BACK, LEFT, RIGHT, RUN})
        he.layout[action] = {};
    he.Go();
    he.Go();
    CHECK(he.Go({0, -95}).forward);
    CHECK(he.Says(FORWARD) == "dp" && he.Says(RUN) == "dp");
}

TEST_CASE("walk: in a menu, and with the controls off")
{
    for (const bool menu : {true, false})
    {
        Walker he;
        he.feet.autoMove = he.feet.alwaysRun = true;
        he.now.menu = menu;
        he.now.off = !menu;
        he.Key(W, true);
        CHECK(!he.Go({0, -100}).Any());
        CHECK(he.controls.AskPlayer(FORWARD).down && !he.controls.Down(RUN));
        CHECK(he.feet.autoMove);
        he.Tap(Q); // These two still turn with the controls off, not in a menu.
        he.Tap(CAPS);
        CHECK(he.feet.autoMove == menu && he.feet.alwaysRun == menu);
    }
}

TEST_CASE("walk: turning a horse")
{
    Walk left, right, both, stick;
    left.left = right.right = both.left = both.right = stick.right = stick.sideByStick = true;
    for (const int pictures : {30, 60, 120})
    {
        HorseTurn horse;
        double turned = 0;
        for (int i = 0; i < 2 * pictures; ++i)
            turned += horse.Go(right, {}, 1.0 / pictures, GAME);
        // Full after 45 / 80 = 0.5625 seconds.
        CHECK_NEAR(Degrees(static_cast<float>(turned)), 45 * (2 - 0.5625 / 2), 0.01);
        CHECK_LIKE(horse.speed, 45);
    }
    HorseTurn once;
    CHECK_LIKE(Degrees(once.Go(right, {}, 2, GAME)), 77.3438); // In one picture.
    HorseTurn horse;
    CHECK_LIKE(Degrees(horse.Go(left, {}, 0.5, GAME)), -10);
    CHECK_LIKE(horse.speed, 40);
    CHECK(horse.Go(both, {}, 0.1, GAME) == 0 && horse.speed == 0); // At once.
    horse.Go(right, {}, 5, GAME);
    CHECK_LIKE(Degrees(horse.Go(left, {}, 0.5, GAME)), -10); // The other way it begins anew.
    horse.Go(stick, {100, 0}, 5, GAME);
    CHECK_LIKE(Degrees(horse.Go(stick, {25, 0}, 1, GAME)), 22.5);
    CHECK_LIKE(Degrees(horse.Go(stick, {-100, 0}, 1, GAME)), 67.5); // 1.5 at most.
}
