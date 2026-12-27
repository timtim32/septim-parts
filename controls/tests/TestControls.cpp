#include "Made.h"

namespace
{
std::uint8_t PadOr(Device device, std::uint8_t known, std::uint8_t plain) { return device == PAD ? known : plain; }
} // namespace

TEST_CASE("controls: the four questions")
{
    Player he;
    he.Picture();
    CHECK_EQ(he.Says(FORWARD), "");
    he.Key(0x11, true);
    he.Picture();
    CHECK_EQ(he.Says(FORWARD), "dp");
    CHECK(he.controls.Changed(FORWARD) && he.controls.Down(FORWARD) && he.controls.Pressed(FORWARD));
    CHECK_EQ(he.Says(FORWARD), "dp"); // The same all through the picture.
    he.Key(0x11, true);               // The system repeats it.
    he.Picture();
    CHECK_EQ(he.Says(FORWARD), "d");
    CHECK(!he.controls.Changed(FORWARD));
    he.Key(0x11, false);
    he.Picture();
    CHECK_EQ(he.Says(FORWARD), "l");
    CHECK(he.controls.Changed(FORWARD) && he.controls.LetGo(FORWARD));
    he.Picture();
    CHECK_EQ(he.Says(FORWARD), "");
    CHECK_EQ(he.Says(BACK), "");
}

TEST_CASE("controls: between two pictures nothing is lost")
{
    Player he;
    he.Key(0x12, true);
    he.Key(0x12, false);
    he.Picture();
    CHECK_EQ(he.Says(JUMP), "dp");
    he.Picture();
    CHECK_EQ(he.Says(JUMP), "l");
    he.Picture();
    CHECK_EQ(he.Says(JUMP), "");
    // Let go and pressed again.
    he.Key(0x12, true);
    he.Picture();
    he.Key(0x12, false);
    he.Key(0x12, true);
    he.Picture();
    CHECK_EQ(he.Says(JUMP), "dpl");
    he.Picture();
    CHECK_EQ(he.Says(JUMP), "d");
}

TEST_CASE("controls: two buttons for one action")
{
    Player he;
    he.Key(0x38, true); // BLOCK
    he.Picture();
    he.Mouse(MOUSE_RIGHT, true);
    he.Picture();
    CHECK_EQ(he.Says(BLOCK), "dp");
    he.Mouse(MOUSE_RIGHT, false);
    he.Picture();
    CHECK_EQ(he.Says(BLOCK), "dl");
    he.Key(0x38, false);
    he.Picture();
    CHECK_EQ(he.Says(BLOCK), "l");
}

TEST_CASE("controls: the wheel")
{
    Player he;
    he.layout[JUMP].of[MOUSE] = WHEEL_UP;
    he.layout[GRAB].of[MOUSE] = WHEEL_DOWN;
    for (int i = 0; i < 3; ++i)
    {
        he.devices.wheel = 120;
        he.Picture();
        CHECK_EQ(he.Says(JUMP), "dp");
        CHECK_EQ(he.Says(GRAB), "");
        CHECK(he.controls.Ask(MOUSE, WHEEL_UP).pressed && !he.controls.Ask(MOUSE, WHEEL_DOWN).down);
    }
    he.Picture();
    CHECK_EQ(he.Says(JUMP), ""); // Never let go.
    he.devices.wheel = -1;
    he.Picture();
    CHECK_EQ(he.Says(GRAB), "dp");
    he.controls.Take(MOUSE, WHEEL_DOWN);
    CHECK_EQ(he.Says(GRAB), "");
    he.devices.wheel = -1;
    he.Picture();
    CHECK_EQ(he.Says(GRAB), "dp");
}

TEST_CASE("controls: the pad")
{
    Player he;
    he.Pad(PAD_A, true);
    he.Picture();
    CHECK_EQ(he.Says(ACTIVATE), ""); // There is none.
    he.devices.pad = PAD;
    he.Picture();
    CHECK_EQ(he.Says(ACTIVATE), "dp");
    CHECK(he.controls.Ask(PAD, PAD_A).down && !he.controls.Ask(PLAIN_PAD, PAD_A).down);
    // The triggers.
    he.devices.triggers = {29, 30};
    he.Picture();
    CHECK(he.Says(BLOCK) == "" && he.Says(USE) == "dp");
    he.devices.triggers = {30, 29};
    he.Picture();
    CHECK(he.Says(BLOCK) == "dp" && he.Says(USE) == "l");
    // Only the exact direction of the cross.
    he.devices.cross = 0;
    he.Picture();
    CHECK_EQ(he.Says(QUICK_1), "dp");
    he.devices.cross = 1;
    he.Picture();
    CHECK(he.Says(QUICK_1) == "l" && he.Says(Action(QUICK_1 + 1)) == "dp");
    he.devices.cross = 7;
    he.Picture();
    CHECK_EQ(he.Says(QUICK_8), "dp");
    he.devices.cross = -1;
    he.Picture();
    CHECK_EQ(he.Says(QUICK_8), "l");
    // Both sticks: the console.
    he.Pad(PAD_LEFT_STICK, true);
    he.Picture();
    CHECK_EQ(he.Says(CONSOLE), "");
    he.Pad(PAD_RIGHT_STICK, true);
    he.Picture();
    CHECK_EQ(he.Says(CONSOLE), "dp");
    CHECK_EQ(he.Says(SNEAK), "xb"); // The first one did its own thing already.
    CHECK_EQ(he.Says(VIEW), "");
    he.Picture();
    CHECK(he.Says(CONSOLE) == "d" && he.Says(SNEAK) == "" && he.Says(VIEW) == "");
    he.Pad(PAD_LEFT_STICK, false);
    he.Picture();
    CHECK(he.Says(CONSOLE) == "l" && he.Says(SNEAK) == "" && he.Says(VIEW) == "");
    he.Pad(PAD_LEFT_STICK, true); // Again, with the other one still held.
    he.Picture();
    CHECK(he.Says(CONSOLE) == "dp" && he.Says(SNEAK) == "" && he.Says(VIEW) == "");
    he.Pad(PAD_LEFT_STICK, false);
    he.Pad(PAD_LEFT_STICK, true);
    he.Picture();
    CHECK_EQ(he.Says(CONSOLE), "dpl");
    he.Pad(PAD_LEFT_STICK, false);
    he.Pad(PAD_RIGHT_STICK, false);
    he.Picture();
    CHECK(he.Says(CONSOLE) == "l" && he.Says(SNEAK) == "" && he.Says(VIEW) == "");
    he.Pad(PAD_RIGHT_STICK, true); // Each by itself does its own thing again.
    he.Picture();
    CHECK_EQ(he.Says(VIEW), "dp");
    he.Pad(PAD_RIGHT_STICK, false);
    he.Pad(PAD_LEFT_STICK, true);
    he.Picture();
    CHECK(he.Says(VIEW) == "l" && he.Says(SNEAK) == "dp" && he.Says(CONSOLE) == "");
    he.Pad(PAD_LEFT_STICK, false);
    he.Picture();
    CHECK_EQ(he.Says(SNEAK), "l");
    he.Pad(PAD_START, true);
    he.Picture();
    CHECK_EQ(he.Says(PAUSE), "dp");
    // It goes away: all is let go.
    he.devices.pad = DEVICES;
    he.Picture();
    CHECK(he.Says(ACTIVATE) == "l" && he.Says(PAUSE) == "l" && he.Says(BLOCK) == "l");
    // And with the setting off it is as if there were none.
    he.devices.pad = PAD;
    he.settings.usePad = 0;
    he.Picture();
    CHECK_EQ(he.Says(ACTIVATE), "");
}

TEST_CASE("controls: a plain pad has its own column")
{
    Player he;
    he.devices.pad = PLAIN_PAD;
    he.Pad(PLAIN_LT, true); // 6, which is PAD_BACK of a known one.
    he.Picture();
    CHECK(he.Says(WAIT) == "" && he.Says(BLOCK) == "");
    CHECK(FillColumn(he.layout, PLAIN_PAD));
    he.Picture();
    CHECK(he.Says(WAIT) == "" && he.Says(BLOCK) == "dp");
    he.Pad(PLAIN_START, true);
    he.Pad(PLAIN_LEFT_STICK, true);
    he.Pad(PLAIN_RIGHT_STICK, true);
    he.devices.cross = 4;
    he.devices.triggers = {255, 255}; // It has none.
    he.Picture();
    CHECK(he.Says(PAUSE) == "dp" && he.Says(CONSOLE) == "dp" && he.Says(Action(QUICK_1 + 4)) == "dp");
    CHECK_EQ(he.Says(USE), "");
    // Another pad with the same button down: that is a new press.
    he.devices.pad = PAD;
    he.Picture();
    CHECK(he.controls.Ask(PAD, PAD_BACK).pressed && he.Says(WAIT) == "dp");
    // Its triggers stand at full, so LT blocks still.
    CHECK_EQ(he.Says(BLOCK), "d");
}

TEST_CASE("controls: the fixed keys")
{
    Player he;
    he.Key(KEY_ESCAPE, true);
    he.Key(KEY_LEFT_OF_1, true);
    he.Key(KEY_PRINT_SCREEN, true);
    he.Picture();
    CHECK(he.Says(PAUSE) == "dp" && he.Says(CONSOLE) == "dp" && he.Says(PICTURE) == "dp");
    he.settings.consoleKey = 0x2B;
    he.Picture();
    CHECK_EQ(he.Says(CONSOLE), "l");
    he.Key(0x2B, true);
    he.Picture();
    CHECK_EQ(he.Says(CONSOLE), "dp");
    CHECK(!he.controls.Ask(Action(40)).down && !he.controls.Ask(DEVICES, 1).down && !he.controls.Ask(KEYS, NONE).down);
}

TEST_CASE("controls: another window in front")
{
    Player he;
    he.Key(0x11, true);
    he.Picture();
    he.devices.inFront = false;
    he.devices.right = 50;
    he.devices.wheel = 120;
    he.layout[JUMP].of[MOUSE] = WHEEL_UP;
    CHECK(MouseTurn(he.devices, he.settings).right == 0);
    he.Picture();
    CHECK(he.Says(FORWARD) == "x" && he.Says(JUMP) == ""); // Dropped, not let go.
    CHECK(he.controls.Changed(FORWARD) && he.controls.Ask(KEYS, 0x11).dropped);
    he.Key(0x12, true);
    he.Picture();
    CHECK(he.Says(FORWARD) == "" && he.Says(JUMP) == "");
    he.devices.inFront = true;
    he.Picture();
    CHECK(he.Says(FORWARD) == "dp");
}

TEST_CASE("controls: the game presses an action")
{
    Player he;
    he.layout[FORWARD] = {}; // Also one without any button.
    he.Picture();
    he.controls.Press(FORWARD);
    CHECK_EQ(he.Says(FORWARD), "dp");
    CHECK(!he.controls.AskPlayer(FORWARD).down);
    he.Picture();
    he.controls.Press(FORWARD);
    CHECK_EQ(he.Says(FORWARD), "d");
    he.Picture();
    CHECK_EQ(he.Says(FORWARD), "l");
    he.Picture();
    CHECK_EQ(he.Says(FORWARD), "");
    he.controls.Press(ACTIONS);
}

TEST_CASE("controls: a button that a menu used")
{
    Player he;
    he.devices.pad = PAD;
    he.Pad(PAD_B, true);
    he.Picture();
    CHECK(he.controls.Ask(PAD, PAD_B).pressed);
    he.controls.Take(PAD, PAD_B); // It closed the menus,
    CHECK_EQ(he.Says(MENUS), ""); // and does not open them again.
    he.Picture();
    CHECK_EQ(he.Says(MENUS), "");
    he.Pad(PAD_B, false);
    he.Picture();
    CHECK_EQ(he.Says(MENUS), "");
    he.Pad(PAD_B, true);
    he.Picture();
    CHECK_EQ(he.Says(MENUS), "dp");
    // One that did something already is let go.
    he.Picture();
    he.controls.Take(PAD, PAD_B);
    CHECK_EQ(he.Says(MENUS), "l");
    he.Pad(PAD_B, false); // Tapped anew between two pictures.
    he.Pad(PAD_B, true);
    he.Picture();
    CHECK_EQ(he.Says(MENUS), "dp");
    he.controls.Take(DEVICES, 0);
    he.controls.Take(KEYS, NONE);
}

TEST_CASE("controls: buttons for lists of goods")
{
    Player he;
    he.Key(KEY_LEFT_SHIFT, true);
    he.Picture();
    CHECK(he.controls.Down(he.settings.giveAll) && !he.controls.Down(he.settings.giveOne));
    he.devices.pad = PAD;
    he.Key(KEY_LEFT_SHIFT, false);
    he.Pad(PAD_LB, true);
    he.Picture();
    CHECK(!he.controls.Down(he.settings.giveAll) && he.controls.Down(he.settings.giveOne));
    CHECK(!he.controls.Down(Buttons{}));
}

TEST_CASE("when: the table")
{
    Now world, menu, off, start;
    menu.menu = off.off = start.mainMenu = true;
    const Works no = Works::No, yes = Works::Yes;
    const struct
    {
        Action from, to;
        Works world, menu, off;
    } page[] = {
        {FORWARD, RIGHT, yes, no, no},
        {SNEAK, SNEAK, yes, no, yes},
        {RUN, RUN, yes, no, yes},
        {USE, USE, yes, no, no},
        {BLOCK, READY, yes, no, no},
        {JUMP, JUMP, yes, no, no},
        {QUICK_1, QUICK_8, yes, no, no},
        {ACTIVATE, ACTIVATE, yes, no, no},
        {WAIT, WAIT, yes, no, no},
        {GRAB, GRAB, yes, no, yes},
        {ALWAYS_RUN, AUTO_MOVE, yes, no, yes},
        {VIEW, VIEW, yes, no, yes},
        {MENUS, MENUS, yes, Works::Closes, no},
        {PAUSE, PAUSE, yes, Works::Escape, yes},
        {CONSOLE, CONSOLE, yes, yes, yes},
        {QUICK_SAVE, QUICK_LOAD, yes, Works::Text, yes},
        {PICTURE, PICTURE, yes, yes, yes},
        {QUICK_MENU, QUICK_MENU, no, no, no},
    };
    int rows = 0;
    for (const auto& row : page)
        for (int i = row.from; i <= row.to; ++i, ++rows)
        {
            const auto action = static_cast<Action>(i);
            CHECK(WorksNow(action, world) == row.world);
            CHECK(WorksNow(action, menu) == row.menu);
            CHECK(WorksNow(action, off) == row.off);
        }
    CHECK_EQ(rows, int(ACTIONS));
    CHECK(WorksNow(CONSOLE, start) == no && WorksNow(PICTURE, start) == yes && WorksNow(PAUSE, start) == Works::Escape);
    CHECK(WorksNow(ACTIONS, world) == no);
    Now both = off;
    both.menu = true;
    CHECK(WorksNow(MENUS, both) == Works::Closes);
    CHECK(LooksNow(world) && LooksNow(off) && !LooksNow(menu) && !LooksNow(start));
    CHECK(WheelWorksNow(off) && !WheelWorksNow(menu) && !WheelWorksNow(start));
}

TEST_CASE("when: sitting, helpless, holding a thing")
{
    Now chair, horse, helpless, holds;
    chair.seat = Seat::Chair;
    horse.seat = Seat::Horse;
    helpless.helpless = holds.holds = true;
    for (const Action action : {USE, BLOCK, CAST})
        for (const Now& now : {chair, horse, helpless, holds})
            CHECK(WorksNow(action, now) == Works::No);
    CHECK(WorksNow(JUMP, chair) == Works::No && WorksNow(JUMP, helpless) == Works::No);
    CHECK(WorksNow(JUMP, horse) == Works::Yes && WorksNow(JUMP, holds) == Works::Yes);
    CHECK(WorksNow(QUICK_1, chair) == Works::Yes && WorksNow(QUICK_8, helpless) == Works::No);
    CHECK(WorksNow(QUICK_1, holds) == Works::Yes);
    CHECK(WorksNow(READY, helpless) == Works::No && WorksNow(READY, chair) == Works::Yes);
    CHECK(WorksNow(GRAB, holds) == Works::Yes && WorksNow(VIEW, helpless) == Works::Yes);
    Player he;
    he.Mouse(MOUSE_LEFT, true);
    he.Picture();
    CHECK(AskNow(he.controls, USE, {}).pressed && !AskNow(he.controls, USE, chair).down);
}

TEST_CASE("when: Escape and the pages")
{
    CHECK(EscapeDoes(false, true, true, false) == EscapeIs::ClosesSaves);
    CHECK(EscapeDoes(false, false, true, false) == EscapeIs::ClosesPause);
    CHECK(EscapeDoes(false, false, false, false) == EscapeIs::OpensPause);
    CHECK(EscapeDoes(true, false, false, false) == EscapeIs::Nothing);
    CHECK(EscapeDoes(false, true, true, true) == EscapeIs::Nothing);

    Player he;
    he.Picture();
    CHECK(PageKey(he.controls) == NO_PAGE);
    for (int i = 0; i < 4; ++i)
    {
        he.Key(static_cast<std::uint8_t>(KEY_F1 + i), true);
        he.Picture();
        CHECK_EQ(int(PageKey(he.controls)), i);
        he.Picture();
        CHECK(PageKey(he.controls) == NO_PAGE);
    }
    Pages pages;
    pages.last = MAGIC;
    CHECK(PagesAfter(pages, NO_PAGE) == MAGIC && PagesAfter(pages, MAP) == MAP);
    pages.open = GOODS;
    CHECK(PagesAfter(pages, NO_PAGE) == NO_PAGE && PagesAfter(pages, GOODS) == NO_PAGE);
    CHECK(PagesAfter(pages, HIMSELF) == HIMSELF);
    pages.open = NO_PAGE;
    pages.otherMenu = true;
    CHECK(PagesAfter(pages, NO_PAGE) == NO_PAGE && PagesAfter(pages, MAP) == NO_PAGE);
    pages.otherMenu = false;
    pages.dead = true;
    CHECK(PagesAfter(pages, NO_PAGE) == NO_PAGE);
}

TEST_CASE("pads: which one, and who leads")
{
    const Device some[] = {PLAIN_PAD, PAD, PLAIN_PAD, PAD};
    CHECK_EQ(WhichPad(some, 4, -1), 1);
    CHECK_EQ(WhichPad(some, 4, 3), 3);
    CHECK_EQ(WhichPad(some, 3, 3), 1);
    CHECK_EQ(WhichPad(some, 4, 0), 1); // A known one goes before.
    CHECK_EQ(WhichPad(some, 1, -1), 0);
    const Device plain[] = {PLAIN_PAD, PLAIN_PAD};
    CHECK_EQ(WhichPad(plain, 2, 1), 0); // Only the first counts.
    CHECK_EQ(WhichPad(nullptr, 0, 2), -1);

    Player he;
    Leads leads;
    he.devices.pad = PAD;
    const auto goes = [&]
    {
        he.controls.Read(he.devices, he.layout, he.settings);
        leads.Go(he.controls, he.devices, he.settings);
        he.devices.NextPicture();
        return leads.pad;
    };
    CHECK(!goes());
    he.Pad(PAD_A, true);
    CHECK(goes());
    he.devices.right = 3;
    CHECK(goes()); // It only trembles.
    he.devices.below = -4;
    CHECK(!goes());
    he.devices.axes[AXIS_RIGHT_DOWN] = 0.09f; // In its rest.
    CHECK(!goes());
    he.devices.axes[AXIS_RIGHT_DOWN] = 0.2f;
    CHECK(goes());
    he.devices.right = 50; // Both at once.
    CHECK(goes());
    he.devices.axes = {};
    he.devices.wheel = 1;
    CHECK(!goes());
    he.devices.axes[AXIS_LEFT_RIGHT] = -1;
    CHECK(goes());
    he.devices.axes = {};
    he.Key(0x30, true);
    CHECK(!goes());
    he.devices.cross = 3;
    CHECK(goes());
    he.Mouse(4, true);
    CHECK(!goes());
    he.devices.pad = PLAIN_PAD;
    he.devices.cross = -1;
    CHECK(goes()); // The held button is a new one of this pad.
    he.Pad(9, true);
    he.Mouse(5, true);
    CHECK(goes());
    he.Mouse(6, true);
    CHECK(!goes());
    he.Pad(PLAIN_LEFT_STICK, true);
    he.Pad(PLAIN_RIGHT_STICK, true);
    CHECK(goes()); // Both at once are only the console, but it is the pad.
}

TEST_CASE("controls: a pad alone, and keys and mouse alone")
{
    const Layout start = StartLayout();
    // What the pad has no button for, as the page has it. Running it does with the stick.
    const Action withoutPad[] = {ALWAYS_RUN, AUTO_MOVE, QUICK_MENU, QUICK_SAVE, QUICK_LOAD, PICTURE};
    for (int i = 0; i < ACTIONS; ++i)
    {
        const auto action = static_cast<Action>(i);
        Player pad, plain, keys;
        pad.devices.pad = PAD;
        plain.devices.pad = PLAIN_PAD;
        FillColumn(plain.layout, PLAIN_PAD);
        for (Player* he : {&pad, &plain})
        {
            const Device device = he->devices.pad;
            Tilt stick;
            if (action <= RIGHT || action == RUN)
                stick = {action == LEFT ? -100.0f : action == RIGHT ? 100.0f : 0, action == BACK ? 100.0f : -100.0f};
            const std::uint8_t button = action < ACTIONS_OF_FILE ? he->layout[action].of[device] : NONE;
            if (button >= CROSS_UP && button != NONE)
                he->devices.cross = button - CROSS_UP;
            else if (device == PAD && (button == PAD_LT || button == PAD_RT))
                he->devices.triggers[button - PAD_LT] = 255;
            else if (button != NONE)
                he->Pad(button, true);
            if (action == PAUSE)
                he->Pad(PadOr(device, PAD_START, PLAIN_START), true);
            if (action == CONSOLE)
            {
                he->Pad(PadOr(device, PAD_LEFT_STICK, PLAIN_LEFT_STICK), true);
                he->Pad(PadOr(device, PAD_RIGHT_STICK, PLAIN_RIGHT_STICK), true);
            }
            he->Picture();
            Feet feet;
            GoWalk(feet, he->controls, stick, {}, he->settings);
            const bool none = std::find(std::begin(withoutPad), std::end(withoutPad), action) != std::end(withoutPad);
            CHECK_EQ(he->Says(action), none ? "" : "dp");
        }
        const Buttons& of = start[action < ACTIONS_OF_FILE ? action : 0];
        if (action >= ACTIONS_OF_FILE)
            keys.Key(action == PAUSE ? KEY_ESCAPE : action == CONSOLE ? KEY_LEFT_OF_1 : KEY_PRINT_SCREEN, true);
        else if (of.of[KEYS] != NONE)
            keys.Key(of.of[KEYS], true);
        else
            keys.Mouse(of.of[MOUSE], true);
        keys.Picture();
        CHECK_EQ(keys.Says(action), "dp");
    }
}
