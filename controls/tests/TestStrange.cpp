#include "Made.h"

#include <limits>
#include <random>

namespace
{
struct Dice
{
    std::mt19937 engine{7};
    std::uint32_t Below(std::uint32_t most) { return static_cast<std::uint32_t>(engine() % most); }
    bool One(std::uint32_t of) { return Below(of) == 0; }
    double Seconds()
    {
        const double steps[] = {0, 0.001, 1.0 / 120, 1.0 / 60, 1.0 / 30, 0.2, 3};
        return steps[Below(7)];
    }
    float Any()
    {
        const float strange[] = {0, -0.0f, 1, -1, 1e30f, -1e30f, 1e-40f, 30000, -0.002f, INFINITY, -INFINITY, NAN};
        return strange[Below(12)];
    }
};
bool Fine(float x) { return std::isfinite(x); }
} // namespace

TEST_CASE("strange: a million pictures of random keys")
{
    Dice dice;
    Player he;
    FillColumn(he.layout, PLAIN_PAD);
    he.layout[GRAB].of[MOUSE] = WHEEL_UP;
    Feet feet;
    StickTurn stickTurn;
    StrikeKey strike;
    Striker striker;
    ViewKey viewKey;
    Leads leads;
    Now now;
    std::array<int, ACTIONS> open{}; // How many presses are not let go yet.
    int hangs = 0, lost = 0, uneven = 0, drawn = 0, strokesOfTable = 0;
    for (int i = 0; i < 1000000; ++i)
    {
        for (int changes = static_cast<int>(dice.Below(4)); changes > 0; --changes)
        {
            const Buttons& of = he.layout[dice.Below(ACTIONS_OF_FILE)];
            const auto device = static_cast<Device>(dice.Below(3));
            const Device column = device == PAD && he.devices.pad == PLAIN_PAD ? PLAIN_PAD : device;
            Turned(he.devices, device, of.of[column], dice.One(2));
        }
        if (dice.One(4))
            he.devices.wheel = static_cast<float>(dice.Below(3)) * 120 - 120;
        if (dice.One(10))
            he.devices.cross = static_cast<int>(dice.Below(9)) - 1;
        if (dice.One(10))
            he.devices.triggers[dice.Below(2)] = static_cast<std::uint8_t>(dice.Below(256));
        if (dice.One(10))
            for (float& axis : he.devices.axes)
                axis = dice.One(3) ? static_cast<float>(dice.Below(201)) / 100 - 1 : 0;
        if (dice.One(500))
            he.devices.pad = static_cast<Device>(PAD + dice.Below(3));
        if (dice.One(200))
            he.devices.inFront = !he.devices.inFront;
        if (dice.One(100))
            now.menu = !now.menu;
        if (dice.One(100))
            now.off = !now.off;
        if (dice.One(100))
            now.seat = static_cast<Seat>(dice.Below(3));
        const double seconds = dice.Seconds();

        he.controls.Read(he.devices, he.layout, he.settings);
        const Walk walk = GoWalk(feet, he.controls, WalkTilt(he.devices, he.settings), now, he.settings);
        leads.Go(he.controls, he.devices, he.settings);
        const bool wheel = he.devices.inFront && he.devices.wheel > 0;
        for (int a = 0; a < ACTIONS; ++a)
        {
            const auto action = static_cast<Action>(a);
            const Answer one = he.controls.Ask(action);
            const bool byWheel = action == GRAB && wheel;
            uneven += one.pressed && !one.down;
            uneven += (one.letGo && !he.devices.inFront) || (one.takenBack && !one.dropped);
            // One of several buttons can go while another stays, so presses are counted.
            if (one.pressed && !byWheel)
                open[action] = 1;
            if ((one.letGo || one.dropped) && open[action] == 0 && action != GRAB)
                ++lost;
            if (!one.down)
                open[action] = 0;
        }
        // Nothing hangs on: what is down has a button that is down, or the game pressed it.
        if (!he.devices.inFront)
            for (int a = 0; a < ACTIONS; ++a)
                hangs += he.controls.AskPlayer(static_cast<Action>(a)).down;
        hangs += (now.menu || now.off) && walk.Any();
        for (const auto& [on, action] : {std::pair{walk.forward, FORWARD}, std::pair{walk.back, BACK},
                                         std::pair{walk.left, LEFT}, std::pair{walk.right, RIGHT}})
            hangs += on != he.controls.Down(action) && !now.menu && !now.off;

        const Turn turn = stickTurn.Go(LookTilt(he.devices, he.settings), seconds, he.settings);
        uneven += !Fine(turn.right) || !Fine(turn.down);
        const StrikeNow does = strike.Go(AskNow(he.controls, USE, now), striker, true, seconds, he.settings);
        // An arrow only goes when the bow was drawn.
        if (does.does == Does::Draws)
            uneven += drawn++ != 0;
        if (does.does == Does::LetsGo || does.does == Does::TakesArrowOff)
            uneven += --drawn != 0;
        uneven += strike.drawn != (drawn == 1);
        uneven += does.waits && !he.controls.Down(USE);
        striker.striking = dice.One(3) ? !striker.striking : striker.striking;
        if (drawn == 0 && dice.One(20))
            striker.kind = static_cast<WeaponKind>(dice.Below(3));
        uneven += viewKey.Go(AskNow(he.controls, VIEW, now), seconds, he.settings).around && !he.controls.Down(VIEW);
        if (dice.One(50))
        {
            const Buttons& of = he.layout[dice.Below(ACTIONS_OF_FILE)];
            const auto device = static_cast<Device>(dice.Below(4));
            he.controls.Take(device, of.of[device]);
            ++strokesOfTable;
        }
        he.devices.NextPicture();
    }
    CHECK_EQ(hangs, 0);
    CHECK_EQ(lost, 0);
    CHECK_EQ(uneven, 0);
    CHECK(strokesOfTable > 0);

    // Everything is let go: nothing is on any more, and nothing comes after that.
    he.devices = {};
    he.Picture();
    he.Picture();
    for (int a = 0; a < ACTIONS; ++a)
        CHECK_EQ(he.Says(static_cast<Action>(a)), "");
}

TEST_CASE("strange: numbers that are none")
{
    Dice dice;
    int wrong = 0;
    for (int i = 0; i < 100000; ++i)
    {
        Settings settings;
        for (const char* name : {"fMouseSensitivity",
                                 "bInvertYValues",
                                 "iConsoleKey",
                                 "iJoystickMoveLeftRight",
                                 "iJoystickLookUpDown",
                                 "fJoystickMoveFBMult",
                                 "fJoystickLookLRMult",
                                 "fJoystickLookSensitivity",
                                 "fJoystickLookAccelStart",
                                 "fJoystickLookAccelTime",
                                 "fKeyRepeatTime",
                                 "fKeyRepeatInterval",
                                 "fPowerAttackDelay",
                                 "fVanityModeDelay",
                                 "fVanityModeAutoDelay",
                                 "fVanityModeXMult",
                                 "fVanityModeWheelMult",
                                 "fVanityModeWheelMin",
                                 "fVanityModeWheelMax",
                                 "fVanityModeWheelDeadMin",
                                 "fVanityModeForceDefault",
                                 "fVanityModeAutoXSpeed",
                                 "fVanityModeAutoYSpeed",
                                 "fVanityModeAutoYDegrees",
                                 "fMountedMaxLookingDown",
                                 "iHorseTurnDegreesPerSecond",
                                 "iHorseTurnDegreesRampUpPerSecond"})
            if (dice.One(4))
                Set(settings, name, dice.Any());
        settings.up = dice.Any();
        settings.headAside = dice.Any();
        settings.thirdFrom = dice.Any();
        Devices devices;
        devices.pad = PAD;
        devices.right = dice.Any();
        devices.below = dice.Any();
        devices.wheel = dice.Any();
        for (float& axis : devices.axes)
            axis = dice.Any();
        const double seconds = dice.Any();
        Controls controls;
        controls.Read(devices, StartLayout(), settings);
        const Tilt walkTilt = WalkTilt(devices, settings), lookTilt = LookTilt(devices, settings);
        const Turn mouse = MouseTurn(devices, settings);
        StickTurn stick;
        stick.Go(lookTilt, seconds, settings);
        const Turn turn = stick.Go({dice.Any(), dice.Any()}, seconds, settings);
        View view;
        view.heading = dice.Any();
        view.down = dice.Any();
        for (const Seat seat : {Seat::Feet, Seat::Chair, Seat::Horse})
        {
            Look(view, mouse, turn, seat, false, settings);
            wrong += !Fine(view.heading) || !Fine(view.head) || !Fine(view.down) || std::fabs(view.down) > 1.5708f;
        }
        wrong += !(view.heading >= 0 && view.heading < 6.2832f);
        Camera camera;
        camera.distance = dice.Any();
        camera.untouched = dice.Any();
        camera.wentRound = dice.Any();
        for (int k = 0; k < 3; ++k)
        {
            Wheel(camera, devices.wheel, k == 1, settings);
            Around(camera, k == 2, devices, turn, settings);
            ByItself(camera, k == 0, seconds, settings);
            wrong += !std::isfinite(camera.untouched) || (camera.byItself && !std::isfinite(camera.wentRound));
        }
        SeatChanges(camera, settings);
        wrong += !Fine(camera.right) || !Fine(camera.down) ||
                 (devices.wheel == 1 && settings.wheel == 0.1f && !Fine(camera.distance));
        Feet feet;
        const Walk walk = GoWalk(feet, controls, walkTilt, {}, settings);
        GoWalk(feet, controls, {dice.Any(), dice.Any()}, {}, settings);
        HorseTurn horse;
        horse.Go(walk, walkTilt, seconds, settings);
        wrong += !Fine(horse.Go(walk, {dice.Any(), 0}, seconds, settings)) || !std::isfinite(horse.left) ||
                 !std::isfinite(horse.right);
        wrong +=
            !Fine(walk.speed) || !Fine(walk.toRight) || !Fine(walk.ahead) || !Fine(mouse.right) || !Fine(turn.down);
        wrong += !Fine(LegsOfTurn(dice.Any(), seconds, settings)) || !Fine(LegsOfTilt(dice.Any()));
        Strokes strokes;
        Stroke stroke;
        strokes.Add({KEY_LEFT, true});
        strokes.Go(seconds, settings);
        strokes.Go(seconds, settings);
        strokes.Next(stroke);
        Arrow arrow;
        arrow.Go(dice.Any(), dice.Any(), dice.Any(), dice.Any());
        arrow.Go(dice.Any(), dice.Any(), 1920, dice.Any());
        wrong += !std::isfinite(arrow.x) || !std::isfinite(arrow.y);
        wrong +=
            !Fine(MouseOfSlider(dice.Any())) || !Fine(SliderOfMouse(dice.Any())) || !Fine(SliderOfStick(dice.Any()));
        IniText ini("[Controls]\nfMouseSensitivity=1\n");
        if (i % 50 == 0)
        {
            settings.mouse = dice.Any();
            WriteSettings(ini, settings);
            ReadSettings(ini, settings);
            wrong += !Fine(settings.mouse); // One that is no number is not written.
        }
    }
    CHECK_EQ(wrong, 0);
}

TEST_CASE("strange: an ini of random bytes")
{
    Dice dice;
    const std::string pieces[] = {"[Controls]",
                                  "[",
                                  "]",
                                  "=",
                                  "\n",
                                  "\r\n",
                                  "\r",
                                  ";",
                                  " ",
                                  "fVersion",
                                  "1.8",
                                  "Jump",
                                  "0012FF03",
                                  "FF",
                                  "x",
                                  "-",
                                  "\t",
                                  ".",
                                  "[Interface]",
                                  "\xEF\xBB\xBF",
                                  "99999999999999999999999",
                                  std::string(1, '\0'),
                                  "\xFF"};
    for (int i = 0; i < 20000; ++i)
    {
        std::string text;
        for (std::uint32_t k = dice.Below(30); k > 0; --k)
            text += pieces[dice.Below(23)];
        IniText ini(text);
        Settings settings;
        ReadSettings(ini, settings);
        Layout layout = ReadLayout(ini);
        layout[JUMP].of[KEYS] = static_cast<std::uint8_t>(dice.Below(256));
        settings.mouse = 0.003f;
        WriteLayout(ini, layout);
        WriteSettings(ini, settings);
        Settings again;
        ReadSettings(ini, again);
        if (ReadLayout(ini) != layout || again.mouse != 0.003f)
            CHECK_EQ(text, "");
        const std::string once = ini.Text();
        WriteLayout(ini, layout);
        WriteSettings(ini, settings);
        if (ini.Text() != once)
            CHECK_EQ(text, "twice");
    }
}
