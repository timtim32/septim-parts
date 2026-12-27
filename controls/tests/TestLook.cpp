#include "Made.h"

#include <cmath>

namespace
{
constexpr double PI = 3.14159265358979;
// Degrees after some seconds of a stick, with so many pictures a second.
Turn Held(Tilt tilt, double seconds, int pictures, const Settings& settings = GAME)
{
    StickTurn stick;
    double right = 0, down = 0;
    for (int i = 0; i < std::lround(seconds * pictures); ++i)
    {
        const Turn one = stick.Go(tilt, 1.0 / pictures, settings);
        right += one.right;
        down += one.down;
    }
    return {static_cast<float>(right * 180 / PI), static_cast<float>(down * 180 / PI)};
}
} // namespace

TEST_CASE("look: the mouse")
{
    Devices devices;
    devices.right = 100;
    CHECK_EQ(MouseTurn(devices, GAME).right, 0.2f);
    CHECK_NEAR(Degrees(0.2f), 11.459, 0.001);
    devices.below = 7;
    CHECK_EQ(MouseTurn(devices, GAME).down, 7 * 0.002f);
    Settings other;
    other.invert = 1;
    CHECK_EQ(MouseTurn(devices, other).down, -7 * 0.002f);
    CHECK_EQ(MouseTurn(devices, other).right, 0.2f);
    // Once around are 3142 counts, and from straight ahead to the border below 777.
    CHECK(3142 * 0.002 >= 2 * PI && 3141 * 0.002 < 2 * PI);
    View view;
    int counts = 0;
    for (float before = -1; view.down != before; ++counts)
    {
        before = view.down;
        Look(view, {0, 0.002f}, {}, Seat::Feet, false, GAME);
    }
    CHECK_EQ(counts - 1, 777);
}

TEST_CASE("look: the borders")
{
    const struct
    {
        Seat seat;
        double up, down;
    } page[] = {{Seat::Feet, 89, 89}, {Seat::Horse, 89, 40}, {Seat::Chair, 89, 40}};
    for (const auto& row : page)
    {
        View view;
        Look(view, {0, 100}, {}, row.seat, false, GAME); // One very large step is taken whole.
        CHECK_LIKE(Degrees(view.down), row.down);
        // What is too much is lost: the first count back moves at once.
        const float border = view.down;
        Look(view, {0, -0.002f}, {}, row.seat, false, GAME);
        CHECK_NEAR(view.down, border - 0.002, 1e-6);
        Look(view, {0, -50}, {0, -50}, row.seat, false, GAME);
        CHECK_LIKE(Degrees(view.down), -row.up);
    }
    // Left and right goes round.
    View view;
    Look(view, {-0.1f, 0}, {}, Seat::Feet, false, GAME);
    CHECK_NEAR(view.heading, 2 * PI - 0.1, 1e-5);
    Look(view, {0.15f, 0}, {0.05f, 0}, Seat::Feet, false, GAME);
    CHECK_NEAR(view.heading, 0.1, 1e-5);
    // Sitting the body stays, and the head turns 90 degrees at most.
    Look(view, {1, 0}, {}, Seat::Chair, false, GAME);
    CHECK_NEAR(view.heading, 0.1, 1e-5);
    CHECK_LIKE(view.head, 1);
    Look(view, {9, 0}, {}, Seat::Horse, false, GAME);
    CHECK_LIKE(Degrees(view.head), 90);
    Look(view, {-9, 0}, {}, Seat::Horse, false, GAME);
    CHECK_LIKE(Degrees(view.head), -90);
    // When he gets up he stands as the seat stood, not as he looked. Up and down stays.
    view.down = 0.3f;
    Look(view, {}, {}, Seat::Feet, false, GAME);
    CHECK_NEAR(view.heading, 0.1, 1e-5);
    CHECK_EQ(view.head, 0.0f);
    CHECK_EQ(view.down, 0.3f);
    view.down = 0;
    // Dead, staggering and so on: only up and down.
    Look(view, {1, 0.1f}, {1, 0.1f}, Seat::Feet, true, GAME);
    CHECK_NEAR(view.heading, 0.1, 1e-5);
    CHECK_NEAR(view.down, 0.2, 1e-5);
}

TEST_CASE("look: the tilt of a stick")
{
    Devices devices;
    devices.pad = PAD;
    const auto right = [&](float way)
    {
        devices.axes[AXIS_RIGHT_RIGHT] = way;
        return LookTilt(devices, GAME).right;
    };
    CHECK(right(0) == 0 && right(0.1f) <= 1e-5f && right(-0.09f) == 0);
    CHECK_LIKE(right(0.19f), 10);
    CHECK_LIKE(right(0.55f), 50);
    CHECK_LIKE(right(-1), -100);
    CHECK_LIKE(right(7), 100);
    CHECK_EQ(right(NAN), 0.0f);
    CHECK_LIKE(right(Way(37)), 37);

    devices.axes = {0.28f, -0.37f, 0.46f, 0.55f, 0.64f, -0.73f};
    CHECK_LIKE(WalkTilt(devices, GAME).right, 20);
    CHECK_LIKE(WalkTilt(devices, GAME).down, -30);
    CHECK_LIKE(LookTilt(devices, GAME).right, 40);
    CHECK_LIKE(LookTilt(devices, GAME).down, -70);
    Settings other;
    other.walkAxisRight = 4;
    other.walkAxisBack = 5;
    other.walkTimesRight = 0.5f;
    other.walkTimesBack = 0.25f;
    other.swapLookAxes = 1;
    CHECK_LIKE(WalkTilt(devices, other).right, 25);
    CHECK_LIKE(WalkTilt(devices, other).down, 15);
    CHECK_LIKE(LookTilt(devices, other).right, -70);
    CHECK_LIKE(LookTilt(devices, other).down, 40);
    other.walkAxisRight = 0;
    other.walkAxisBack = 7;
    CHECK(WalkTilt(devices, other).Rests());
    other.usePad = 0;
    CHECK(LookTilt(devices, other).Rests());
    devices.inFront = false;
    CHECK(LookTilt(devices, GAME).Rests() && WalkTilt(devices, GAME).Rests());
    devices.inFront = true;
    devices.pad = DEVICES;
    CHECK(LookTilt(devices, GAME).Rests());
}

TEST_CASE("look: the speed of a stick")
{
    // The full speed, once the start is over.
    StickTurn stick;
    stick.Go({100, 100}, 0.4, GAME);
    CHECK_LIKE(stick.Go({100, 0}, 1, GAME).right, 3);
    CHECK_LIKE(stick.Go({0, 100}, 1, GAME).down, 1.8);
    CHECK_NEAR(Degrees(3), 172, 0.5);
    CHECK_NEAR(Degrees(1.8f), 103, 0.5);
    CHECK_LIKE(stick.Go({-50, 0}, 1, GAME).right, -1.5);

    // Two seconds, with any number of pictures.
    for (const int pictures : {5, 30, 60, 120, 200})
    {
        CHECK_NEAR(Held({100, 0}, 2, pictures).right, 326.6, 0.05);
        CHECK_NEAR(Held({0, -100}, 2, pictures).down, -196.0, 0.05);
    }
    CHECK_NEAR(Held({100, 0}, 0.4, 60).right, 0.4 * 0.75 * 171.887, 0.01); // The start goes evenly from 0.5 to 1.
    CHECK_NEAR(Held({100, 0}, 0.2, 60).right, 0.2 * 0.625 * 171.887, 0.01);

    // One picture at rest, and it begins anew.
    StickTurn again;
    again.Go({100, 0}, 1, GAME);
    CHECK(again.Go({}, 0.01, GAME).right == 0);
    CHECK_LIKE(again.Go({100, 0}, 0.4, GAME).right, 3 * 0.4 * 0.75);

    // Nearly along an axis is along it.
    CHECK_EQ(Held({100, 14.9f}, 1, 60).down, 0.0f);
    CHECK(Held({100, 15.1f}, 1, 60).down > 0);
    CHECK_EQ(Held({-14.9f, 100}, 1, 60).right, 0.0f);
    CHECK(Held({-15.1f, 100}, 1, 60).right < 0);

    // From 0.05 on the numbers of the ini count.
    Settings other;
    other.lookTimesRight = 0.05f;
    other.lookTimesDown = 0.3f;
    other.stickStartTime = 0;
    CHECK_NEAR(Held({100, 0}, 1, 60, other).right, 171.887 / 5, 0.01);
    CHECK_NEAR(Held({0, 100}, 1, 60, other).down, 171.887 * 1.2, 0.05);
    other.invert = 1;
    CHECK_NEAR(Held({0, 100}, 1, 60, other).down, -171.887 * 1.2, 0.05);
    other.stick = 0.004f;
    other.lookTimesRight = 0.049f;
    CHECK_NEAR(Held({100, 0}, 1, 60, other).right, 2 * 171.887, 0.01);
}

TEST_CASE("look: the legs")
{
    // 24 counts in a picture of 1/60 second is 1.
    CHECK_LIKE(LegsOfTurn(24 * 0.002f, 1.0 / 60, GAME), 1);
    CHECK_LIKE(LegsOfTurn(-12 * 0.002f, 1.0 / 60, GAME), 0.5);
    CHECK_LIKE(LegsOfTurn(12 * 0.002f, 1.0 / 120, GAME), 1);
    CHECK_LIKE(LegsOfTurn(1, 1.0 / 60, GAME), 1.5);
    CHECK(LegsOfTurn(0, 0, GAME) == 0 && LegsOfTurn(1, 0, GAME) == 1.5f);
    CHECK_LIKE(LegsOfTilt(-30), 0.6);
    CHECK_LIKE(LegsOfTilt(100), 1.5);
}

TEST_CASE("camera: the wheel")
{
    Camera camera;
    camera.third = true;
    camera.distance = 100;
    Wheel(camera, 120, false, GAME);
    CHECK_LIKE(camera.distance, 88);
    Wheel(camera, -240, false, GAME);
    CHECK_LIKE(camera.distance, 112);
    Wheel(camera, -120 * 60, false, GAME);
    CHECK(camera.third && camera.distance == 600);
    Wheel(camera, 5699, false, GAME);
    CHECK(camera.third);
    Wheel(camera, 2, false, GAME);
    CHECK(!camera.third); // Nearer than 30.
    Wheel(camera, 120, false, GAME);
    CHECK(!camera.third);
    Wheel(camera, -120, false, GAME);
    CHECK(camera.third && camera.distance == 50);
    // In by the view key at 182: there it comes back, however many notches in one picture. At the start it is 150.
    for (const float notches : {1.0f, 3.0f})
    {
        camera = {};
        Wheel(camera, -120 * notches, false, GAME);
        CHECK(camera.third && camera.distance == 150);
        camera.third = false;
        camera.distance = 182;
        Wheel(camera, 120, false, GAME); // Forwards does nothing in his own eyes.
        CHECK(!camera.third && camera.distance == 182);
        Wheel(camera, -120 * notches, false, GAME);
        CHECK(camera.third && camera.distance == 182);
    }
    // Sitting down and so on.
    SeatChanges(camera, GAME);
    CHECK_EQ(camera.distance, 300.0f);
    camera.distance = 400;
    SeatChanges(camera, GAME);
    CHECK_EQ(camera.distance, 400.0f);
    camera.distance = 78;
    Wheel(camera, 480, true, GAME);
    CHECK(camera.third && camera.distance == 75);
    Wheel(camera, 0, true, GAME);
    CHECK(camera.distance == 75);
}

TEST_CASE("camera: around him")
{
    Devices devices;
    devices.right = 90;
    devices.below = -60;
    Camera camera;
    Around(camera, true, devices, {}, GAME);
    CHECK_LIKE(Degrees(camera.right), 45);
    CHECK_LIKE(Degrees(camera.down), -10);
    Around(camera, true, devices, {0.1f, 0.05f}, GAME);
    CHECK_NEAR(Degrees(camera.right), 90 + 5.7296, 0.001);
    CHECK_NEAR(Degrees(camera.down), -20 + 2.8648, 0.001);
    Settings other;
    other.invert = 1;
    Around(camera, true, devices, {}, other);
    CHECK_NEAR(Degrees(camera.down), -10 + 2.8648, 0.001);
    devices.below = 1e6f;
    Around(camera, true, devices, {}, GAME);
    CHECK_LIKE(Degrees(camera.down), 89);
    Around(camera, false, devices, {}, GAME);
    CHECK(camera.right == 0 && camera.down == 0);
}

TEST_CASE("camera: by itself after 120 seconds")
{
    for (const int pictures : {20, 60})
    {
        Camera camera;
        const auto go = [&](double seconds)
        {
            for (long i = std::lround(seconds * pictures); i > 0; --i)
                ByItself(camera, false, 1.0 / pictures, GAME);
        };
        const auto left = [&] { return camera.right == 0 ? 0 : 360 - Degrees(camera.right); };
        go(119);
        CHECK(!camera.byItself);
        go(11);
        CHECK(camera.byItself);
        CHECK_NEAR(left(), 70, 0.4); // 7 degrees a second, to the left.
        CHECK_NEAR(Degrees(camera.down), 22 * std::sin(20 * PI / 180), 0.05);
        Around(camera, false, {}, {}, GAME);
        CHECK(camera.right != 0);
        go(35);
        CHECK_NEAR(Degrees(camera.down), 22, 0.01); // Lowest look after 45 s, and a whole swing takes 180.
        CHECK_NEAR(left(), 315, 0.4);
        go(6.4286);
        CHECK(left() < 0.5 || left() > 359.5); // Once round in 51.4 s.
        go(45 - 6.4286);
        CHECK_NEAR(Degrees(camera.down), 0, 0.05);
        // The wheel changes how far, and does not end it.
        camera.distance = 100;
        Wheel(camera, -120, false, GAME);
        CHECK(camera.byItself);
        CHECK_LIKE(camera.distance, 112);
        Wheel(camera, 120 * 9, false, GAME);
        CHECK(camera.distance == 30 && !camera.third);
        ByItself(camera, true, 1.0 / pictures, GAME);
        CHECK(!camera.byItself && camera.right == 0 && camera.down == 0 && camera.untouched == 0);
        // The next time it begins behind him again, but up and down goes on where it was.
        go(120 + 45);
        CHECK_NEAR(left(), 315, 0.4);
        CHECK_NEAR(Degrees(camera.down), -22, 0.01);
    }
}

TEST_CASE("camera: what counts as touching")
{
    Player he;
    he.devices.pad = PAD;
    Now now;
    Able able;
    Camera camera;
    const auto touched = [&]
    {
        he.controls.Read(he.devices, he.layout, he.settings);
        const bool one = Touched(he.controls, he.devices, camera, now, able, he.settings);
        he.devices.NextPicture();
        return one;
    };
    // The answers of three pictures: pressed, held, let go.
    const auto uses = [&](Action action)
    {
        const Device device = he.layout[action].of[KEYS] != NONE ? KEYS : MOUSE;
        std::string all;
        for (const bool down : {true, true, false})
        {
            Turned(he.devices, device, he.layout[action].of[device], down);
            all += touched() ? 'x' : '-';
        }
        CHECK(!touched());
        return all;
    };
    CHECK(!touched());
    he.devices.right = 1;
    CHECK(touched() && !touched());
    he.devices.axes[AXIS_RIGHT_DOWN] = 1;
    CHECK(touched());
    he.devices.axes = {};
    he.devices.wheel = 120;
    CHECK(touched());
    camera.byItself = true;
    he.devices.wheel = 120;
    CHECK(!touched());

    for (int i = 0; i < ACTIONS; ++i)
    {
        const auto action = static_cast<Action>(i);
        const char* page = "---";
        if (action <= RIGHT || action == USE || action == CAST)
            page = "xx-";
        else if (action == BLOCK)
            page = "x-x";
        else if (action == JUMP || action == ACTIVATE)
            page = "x--";
        else if (action == VIEW)
            page = "xxx";
        if (i < ACTIONS_OF_FILE)
            CHECK_EQ(std::to_string(i) + uses(action), std::to_string(i) + page);
    }
    able.weaponOut = able.casts = able.jumps = false;
    CHECK_EQ(uses(USE), "x--"); // It takes the weapon out.
    CHECK(uses(CAST) == "---" && uses(JUMP) == "---");
    able = {};
    now.seat = Seat::Chair;
    CHECK(uses(USE) == "---" && uses(BLOCK) == "---" && uses(CAST) == "---" && uses(JUMP) == "---");
    CHECK(uses(VIEW) == "xxx" && uses(ACTIVATE) == "x--");
    now.seat = Seat::Feet;
    // Walking on by itself and a stick count too: GoWalk presses the action for them.
    he.Picture();
    he.controls.Press(RUN);
    CHECK(!Touched(he.controls, he.devices, camera, now, able, he.settings));
    he.controls.Press(FORWARD);
    CHECK(Touched(he.controls, he.devices, camera, now, able, he.settings));
}
