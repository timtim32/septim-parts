#include "Made.h"

TEST_CASE("layout: the start list")
{
    const struct
    {
        Action action;
        const char* name;
        std::uint32_t line;
    } page[] = {
        {FORWARD, "Forward", 0x0011FFFF},      {BACK, "Back", 0x001FFFFF},      {LEFT, "SlideLeft", 0x001EFFFF},
        {RIGHT, "SlideRight", 0x0020FFFF},     {USE, "Use", 0x00FF000B},        {ACTIVATE, "Activate", 0x0039FF00},
        {BLOCK, "Block", 0x0038010A},          {CAST, "Cast", 0x002EFF05},      {READY, "Ready Item", 0x0021FF02},
        {SNEAK, "Crouch/Sneak", 0x001DFF08},   {RUN, "Run", 0x002AFFFF},        {ALWAYS_RUN, "Always Run", 0x003AFFFF},
        {AUTO_MOVE, "Auto Move", 0x0010FFFF},  {JUMP, "Jump", 0x0012FF03},      {VIEW, "Toggle POV", 0x00130209},
        {MENUS, "Menu Mode", 0x000FFF01},      {WAIT, "Rest", 0x0014FF06},      {QUICK_MENU, "Quick Menu", 0x003BFFFF},
        {QUICK_1, "Quick1", 0x0002FF20},       {QUICK_8, "Quick8", 0x0009FF27}, {QUICK_SAVE, "QuickSave", 0x003FFFFF},
        {QUICK_LOAD, "QuickLoad", 0x0043FFFF}, {GRAB, "Grab", 0x002CFF04},
    };
    const Layout start = StartLayout();
    CHECK_EQ(start.size(), 29u);
    CHECK(QUICK_8 == 25 && GRAB == 28 && PAUSE == 29 && CONSOLE == 30 && PICTURE == 31 && ACTIONS == 32);
    for (const auto& row : page)
    {
        CHECK_EQ(std::string(NameOf(row.action)), row.name);
        CHECK_EQ(ToNumber(start[row.action]), row.line);
        CHECK(ToButtons(row.line) == start[row.action]);
    }
    for (int i = 0; i < 8; ++i)
    {
        CHECK_EQ(NameOf(static_cast<Action>(QUICK_1 + i)), "Quick" + std::to_string(i + 1));
        CHECK_EQ(int(start[QUICK_1 + i].of[KEYS]), 2 + i);
        CHECK_EQ(int(start[QUICK_1 + i].of[PAD]), 0x20 + i);
    }
    CHECK_EQ(std::string(NameOf(PAUSE)), "");
}

TEST_CASE("layout: eight digits")
{
    CHECK(ToButtons(0x003801FF).of == (std::array<std::uint8_t, 4>{0x38, 1, NONE, NONE}));
    CHECK(ToButtons(0x00FF00FF).of == (std::array<std::uint8_t, 4>{NONE, 0, NONE, NONE}));
    CHECK(ToButtons(0x00390000).of == (std::array<std::uint8_t, 4>{0x39, 0, 0, NONE})); // Zero is a button.
    CHECK(ToButtons(0x0100FFFF).of == (std::array<std::uint8_t, 4>{0, NONE, NONE, 0})); // The first of a plain pad.
    for (const std::uint32_t number : {0u, 0xFFFFFFFFu, 0x12345678u, 0x00FFFFFFu})
        CHECK_EQ(ToNumber(ToButtons(number)), number);
}

TEST_CASE("layout: a pad without a button gets the start column")
{
    Layout layout = StartLayout();
    CHECK(!FillColumn(layout, PAD)); // It has one.
    CHECK(!FillColumn(layout, KEYS) && !FillColumn(layout, DEVICES));
    CHECK(FillColumn(layout, PLAIN_PAD));
    CHECK_EQ(int(layout[USE].of[PLAIN_PAD]), int(PLAIN_RT));
    CHECK_EQ(int(layout[BLOCK].of[PLAIN_PAD]), int(PLAIN_LT));
    CHECK_EQ(int(layout[WAIT].of[PLAIN_PAD]), int(PLAIN_BACK));
    CHECK_EQ(int(layout[SNEAK].of[PLAIN_PAD]), int(PLAIN_LEFT_STICK));
    CHECK_EQ(int(layout[VIEW].of[PLAIN_PAD]), int(PLAIN_RIGHT_STICK));
    CHECK_EQ(int(layout[ACTIVATE].of[PLAIN_PAD]), int(PLAIN_A));
    CHECK_EQ(int(layout[GRAB].of[PLAIN_PAD]), int(PLAIN_LB));
    CHECK_EQ(int(layout[QUICK_1].of[PLAIN_PAD]), 0x20);
    CHECK_EQ(int(layout[RUN].of[PLAIN_PAD]), int(NONE));
    CHECK(!FillColumn(layout, PLAIN_PAD));
    for (Buttons& one : layout)
        one.of[PAD] = NONE;
    layout[JUMP].of[PAD] = PAD_X; // One that the player chose is enough.
    CHECK(!FillColumn(layout, PAD));
    layout[JUMP].of[PAD] = NONE;
    CHECK(FillColumn(layout, PAD));
    for (std::size_t i = 0; i < layout.size(); ++i)
        CHECK_EQ(int(layout[i].of[PAD]), int(StartLayout()[i].of[PAD]));
}

TEST_CASE("ini: the lines of the actions")
{
    const auto read = [](const std::string& text) { return ReadLayout(IniText(text)); };
    CHECK(read("") == StartLayout());
    const std::string lines = "Block=003801FF\r\nUse=00FF00FF\r\nActivate=00390000\r\n";
    const Layout good = read("[Controls]\r\nfVersion=1.8000\r\n" + lines);
    CHECK_EQ(ToNumber(good[BLOCK]), 0x003801FFu);
    CHECK_EQ(ToNumber(good[USE]), 0x00FF00FFu);
    CHECK_EQ(ToNumber(good[ACTIVATE]), 0x00390000u);
    CHECK(good[JUMP] == StartLayout()[JUMP]); // A line that is missing.
    // Any other version: not one line.
    for (const char* version : {"fVersion=1.7000\r\n", "", "fVersion=1.81\r\n", "fVersion=\r\n", "fVersion=x\r\n",
                                "fVersion=1.8x\r\n", "fVersion=1e9\r\n", "fVersion=-1.8\r\n"})
        CHECK(read(std::string("[Controls]\r\n") + version + lines) == StartLayout());
    for (const char* version : {"FVERSION = 1.8 ; as it is", "fVersion=+1.80", "fVersion=01.8\nfVersion=1.7"})
        CHECK(read(std::string("[controls]\n") + version + "\n" + lines) == good);
    // The old name with a space does not count, and neither does another section or a remark.
    CHECK(read("[Controls]\nfVersion=1.8\nSlide Left=00300000\n;SlideRight=00300000\n[Other]\nJump=00300000\n") ==
          StartLayout());
    CHECK_EQ(int(read("[Controls]\nfVersion=1.8\nSlide Left=00300000\nSlideLeft=0031FFFF\n")[LEFT].of[KEYS]), 0x31);
    // All without a button is good. What is no such number is passed over.
    CHECK(read("[Controls]\nfVersion=1.8\nJump=00ffffff ; none\n")[JUMP] == Buttons{});
    CHECK(read("[Controls]\nfVersion=1.8;x\nJump=00FFFFFF;x\nGrab=00FFFFFF\tx\n")[JUMP] == Buttons{});
    CHECK(read("[Controls]\nfVersion=1.8\tx\nJump=00FFFFFF;x\nGrab=00FFFFFF\tx\n")[GRAB] == Buttons{});
    for (const char* bad : {"Jump=", "Jump=0012", "Jump=0012FF030", "Jump=0012FG03", "Jump", "Jump 0012FF04"})
        CHECK(read(std::string("[Controls]\nfVersion=1.8\n") + bad) == StartLayout());
}

TEST_CASE("ini: written again")
{
    const std::string file = "\xEF\xBB\xBF; mine\r\n[General]\r\nSome=thing ; else\r\n\r\n[Controls]\r\n"
                             "fVersion=1.7000\r\nSlide Left=001EFFFF\r\n  Jump = 00300000\r\nUnknown=5\r\n"
                             "bBackground Mouse=0\r\n\r\n[Display]\r\niSize=3";
    IniText ini(file);
    Layout layout = ReadLayout(ini);
    CHECK(layout == StartLayout()); // 1.7.
    layout[JUMP].of[KEYS] = 0x30;
    WriteLayout(ini, layout);
    const std::string once = ini.Text();
    CHECK(ReadLayout(IniText(once)) == layout);
    CHECK_EQ(std::string(*ini.Get("Controls", "fVersion")), "1.8000");
    CHECK_EQ(std::string(*ini.Get("Controls", "Jump")), "0030FF03");
    for (std::size_t i = 0; i < layout.size(); ++i)
        CHECK(ini.Get("Controls", NameOf(static_cast<Action>(i))).has_value());
    // Every line that is not ours is there, in its place; ours are new behind the last one of the section.
    CHECK_EQ(once.rfind("\xEF\xBB\xBF; mine\r\n[General]\r\nSome=thing ; else\r\n\r\n[Controls]\r\nfVersion=1.8000\r\n"
                        "Slide Left=001EFFFF\r\n  Jump =0030FF03\r\nUnknown=5\r\nbBackground Mouse=0\r\nForward=",
                        0),
             0u);
    const std::string end = "\r\n\r\n[Display]\r\niSize=3";
    CHECK(once.size() > end.size() && once.compare(once.size() - end.size(), end.size(), end) == 0);
    WriteLayout(ini, layout);
    CHECK_EQ(ini.Text(), once);
    // A line that says it already keeps its form.
    IniText same("[Controls]\nfVersion = 1.8 ; mine\nJump = 0030ff03 ; mine\n");
    WriteLayout(same, layout);
    CHECK_EQ(same.Text().rfind("[Controls]\nfVersion = 1.8 ; mine\nJump = 0030ff03 ; mine\nForward=0011FFFF\n", 0), 0u);
}

TEST_CASE("ini: new sections and ends of lines")
{
    IniText none;
    none.Set("Controls", "a", "1");
    none.Set("Controls", "b", "2");
    none.Set("Other", "a", "3");
    none.Set("controls", "A", "4");
    CHECK_EQ(none.Text(), "[Controls]\r\na=4\r\nb=2\r\n[Other]\r\na=3\r\n");
    IniText open("[Controls]\nx=1");
    open.Set("Controls", "y", "2");
    CHECK_EQ(open.Text(), "[Controls]\nx=1\ny=2\n");
    IniText mark("\xEF\xBB\xBF");
    mark.Set("Controls", "y", "2");
    CHECK_EQ(mark.Text(), "\xEF\xBB\xBF[Controls]\r\ny=2\r\n");
    // Two sections of one name: both are read, and new lines go into the first.
    IniText two("[Controls]\nx=1\n[B]\nx=7\n[ Controls ]\nx=2\nz=3\n");
    CHECK(*two.Get("Controls", "x") == "1" && *two.Get("Controls", "z") == "3" && !two.Get("B", "z"));
    two.Set("Controls", "y", "2");
    CHECK_EQ(two.Text(), "[Controls]\nx=1\ny=2\n[B]\nx=7\n[ Controls ]\nx=2\nz=3\n");
}

TEST_CASE("ini: the other settings")
{
    const std::string file = "[Controls]\nfMouseSensitivity=0.0030\nbInvertYValues=1\nbUse Joystick=0\niConsoleKey=43\n"
                             "iJoystickLookUpDown=5\nfJoystickMoveFBMult=.5\nMenuDropAll=0001FFFF\niLanguage=two\n"
                             "iHorseTurnDegreesPerSecond=9\n[Interface]\nfKeyRepeatTime=250.0000\n";
    IniText ini(file);
    Settings settings;
    ReadSettings(ini, settings);
    CHECK_EQ(settings.mouse, 0.003f);
    CHECK(settings.invert == 1 && settings.usePad == 0 && settings.consoleKey == 43 && settings.lookAxisDown == 5);
    CHECK_EQ(int(ConsoleKey(settings)), 43);
    CHECK_EQ(settings.walkTimesBack, 0.5f);
    CHECK_EQ(settings.repeatAfter, 250.0f);
    CHECK_EQ(settings.letters, 0.0f);     // No number.
    CHECK_EQ(settings.horseTurns, 45.0f); // Of the game, not of the ini.
    CHECK_EQ(int(settings.dropAll.of[KEYS]), 1);

    WriteSettings(ini, settings); // Nothing new.
    CHECK_EQ(ini.Text(), file);
    settings.mouse = MouseOfSlider(37);
    settings.stick = 0.004f;
    settings.repeatEvery = 60;
    settings.giveOne = {};
    settings.lookAxisDown = 6;
    WriteSettings(ini, settings);
    Settings again;
    ReadSettings(ini, again);
    CHECK_EQ(again.mouse, settings.mouse); // To the last digit.
    CHECK(again.stick == 0.004f && again.repeatEvery == 60 && again.giveOne == Buttons{} && again.lookAxisDown == 6);
    CHECK_EQ(std::string(*ini.Get("Controls", "fJoystickLookSensitivity")), "0.0040");
    CHECK_EQ(std::string(*ini.Get("Controls", "MenuTransferOne")), "00FFFFFF");
    CHECK_EQ(std::string(*ini.Get("Controls", "iJoystickLookUpDown")), "6");
    CHECK_EQ(std::string(*ini.Get("Interface", "fKeyRepeatInterval")), "60.0000");
    CHECK(!ini.Get("Controls", "bAnalogMovement"));

    // The start values of the page.
    CHECK(GAME.mouse == 0.002f && GAME.invert == 0 && GAME.usePad == 1 && GAME.consoleKey == 41 && GAME.letters == 0);
    CHECK_EQ(ToNumber(GAME.giveOne), 0x001DFF04u);
    CHECK_EQ(ToNumber(GAME.giveAll), 0x002AFF05u);
    CHECK_EQ(ToNumber(GAME.dropOne), 0x001DFF08u);
    CHECK_EQ(ToNumber(GAME.dropAll), 0x0038FF05u);

    // By name, as for a mod.
    CHECK(Set(settings, "FPOWERATTACKDELAY", 0.4f) && settings.strongStrikeAfter == 0.4f);
    CHECK(Set(settings, "iHorseTurnDegreesPerSecond", 50.7f) && settings.horseTurns == 50);
    CHECK(!Set(settings, "fNothing", 1) && !Set(settings, "fPowerAttackDelay", NAN));
    settings.consoleKey = 0;
    CHECK_EQ(int(ConsoleKey(settings)), int(NONE));
}

TEST_CASE("ini: the sliders")
{
    CHECK_NEAR(MouseOfSlider(0), 0.0005, 1e-7);
    CHECK_NEAR(MouseOfSlider(100), 0.01, 1e-7);
    CHECK_EQ(std::lround(SliderOfMouse(0.002f)), 46);
    CHECK_NEAR(StickOfSlider(0), 0.0005, 1e-7);
    CHECK_NEAR(StickOfSlider(50), 0.002, 1e-7);
    CHECK_NEAR(StickOfSlider(100), 0.008, 1e-7);
    for (float slider = 0; slider <= 100; slider += 7)
    {
        CHECK_NEAR(SliderOfMouse(MouseOfSlider(slider)), slider, 0.001);
        CHECK_NEAR(SliderOfStick(StickOfSlider(slider)), slider, 0.001);
    }
    CHECK(SliderOfMouse(0) == 0 && SliderOfMouse(1) > 99.99f && MouseOfSlider(-5) == MouseOfSlider(0));
}

TEST_CASE("choose: what can be chosen, and what is refused")
{
    int may = 0;
    for (int i = 0; i < ACTIONS; ++i)
        may += MayChoose(static_cast<Action>(i), KEYS);
    CHECK_EQ(may, 20); // 0 to 16, and 26 to 28.
    CHECK(MayChoose(WAIT, KEYS) && !MayChoose(QUICK_MENU, KEYS) && !MayChoose(QUICK_8, KEYS));
    CHECK(MayChoose(QUICK_SAVE, KEYS) && MayChoose(GRAB, PLAIN_PAD) && !MayChoose(PAUSE, KEYS));
    CHECK(!MayChoose(RIGHT, PAD) && MayChoose(RIGHT, MOUSE) && MayChoose(USE, PAD) && !MayChoose(USE, DEVICES));

    const Layout start = StartLayout();
    int refused = 0;
    for (int key = 1; key < 256; ++key)
        refused += IsRefused(start, KEYS, static_cast<std::uint8_t>(key), GAME);
    CHECK_EQ(refused, 15); // Escape, the console, Print Screen, 1 to 8, F1 to F4.
    for (const int key : {0x01, 0x29, 0xB7, 0x02, 0x09, 0x3B, 0x3E})
        CHECK(IsRefused(start, KEYS, static_cast<std::uint8_t>(key), GAME));
    CHECK(IsRefused(start, PAD, PAD_START, GAME) && IsRefused(start, PLAIN_PAD, PLAIN_START, GAME));
    CHECK(!IsRefused(start, PAD, PAD_LEFT_STICK, GAME) && IsRefused(start, PAD, CROSS_UP + 3, GAME));
    CHECK(!IsRefused(start, MOUSE, WHEEL_UP, GAME) && IsRefused(start, MOUSE, 10, GAME));
    // Without any quick key it is only what is fixed.
    const Layout empty{};
    for (const int key : {0x02, 0x03, 0x09, 0x3B, 0x3C, 0x3E})
        CHECK(IsRefused(empty, KEYS, static_cast<std::uint8_t>(key), GAME));
    CHECK(!IsRefused(empty, KEYS, 0x0A, GAME) && !IsRefused(empty, KEYS, 0x3F, GAME));
    for (const Device pad : {PAD, PLAIN_PAD})
        CHECK(!IsRefused(empty, pad, 0x20, GAME) && !IsRefused(empty, pad, 0x27, GAME) &&
              IsRefused(empty, pad, 0x28, GAME));
    CHECK(!IsRefused(empty, PAD, PAD_RT, GAME) && IsRefused(empty, PAD, 12, GAME) && IsRefused(empty, PAD, 0x1F, GAME));
    CHECK(!IsRefused(empty, PLAIN_PAD, 0x1F, GAME));
    Settings other;
    other.consoleKey = 0x2B;
    CHECK(IsRefused(start, KEYS, 0x2B, other) && !IsRefused(start, KEYS, 0x29, other));
}

TEST_CASE("choose: two actions swap")
{
    Layout layout = StartLayout();
    CHECK(Choose(layout, JUMP, KEYS, 0x39, GAME)); // That of ACTIVATE.
    CHECK_EQ(int(layout[JUMP].of[KEYS]), 0x39);
    CHECK_EQ(int(layout[ACTIVATE].of[KEYS]), 0x12);
    CHECK_EQ(int(layout[ACTIVATE].of[PAD]), int(PAD_A)); // Another device.
    CHECK(Choose(layout, JUMP, MOUSE, MOUSE_LEFT, GAME));
    CHECK(layout[JUMP].of[MOUSE] == MOUSE_LEFT && layout[USE].of[MOUSE] == NONE);
    CHECK(Choose(layout, JUMP, KEYS, 0x39, GAME)); // It has it already.
    CHECK_EQ(int(layout[ACTIVATE].of[KEYS]), 0x12);
    const Layout before = layout;
    CHECK(!Choose(layout, JUMP, KEYS, 0x02, GAME) && !Choose(layout, QUICK_1, KEYS, 0x30, GAME));
    CHECK(layout == before);
    // One button for two actions, as an old file can have it: one of them gets the old one.
    layout = StartLayout();
    layout[ACTIVATE].of[MOUSE] = MOUSE_LEFT;
    CHECK(Choose(layout, BLOCK, MOUSE, MOUSE_LEFT, GAME));
    CHECK(layout[USE].of[MOUSE] == MOUSE_RIGHT && layout[ACTIVATE].of[MOUSE] == NONE);
    for (int i = 0; i < 2000; ++i) // Whatever he chooses, a button has one action.
        Choose(layout, static_cast<Action>(i * 7 % 29), static_cast<Device>(i % 4),
               static_cast<std::uint8_t>(i * 31 % 251), GAME);
    for (int device = 0; device < DEVICES; ++device)
        for (std::size_t a = 0; a < layout.size(); ++a)
            for (std::size_t b = 0; b < a; ++b)
                CHECK(layout[a].of[std::size_t(device)] == NONE ||
                      layout[a].of[std::size_t(device)] != layout[b].of[std::size_t(device)]);
}

TEST_CASE("choose: waiting for a button")
{
    Player he;
    he.devices.pad = PAD;
    he.Mouse(MOUSE_LEFT, true); // The click that asked for it.
    he.Picture();
    const auto wait = [&](Action action, Device device)
    {
        he.Picture();
        return Wait(he.controls, he.layout, action, device, he.settings);
    };
    CHECK(wait(JUMP, MOUSE) == Chosen::StillWaits);
    he.Key(KEY_F1, true);
    CHECK(wait(JUMP, KEYS) == Chosen::Refused);
    CHECK(wait(JUMP, KEYS) == Chosen::StillWaits);
    he.Key(0x22, true);
    CHECK(wait(JUMP, KEYS) == Chosen::Done);
    CHECK_EQ(int(he.layout[JUMP].of[KEYS]), 0x22);
    // The press does not jump, and neither does letting go.
    CHECK_EQ(he.Says(JUMP), "");
    he.Picture();
    CHECK_EQ(he.Says(JUMP), "");
    he.Key(0x22, false);
    he.Picture();
    CHECK_EQ(he.Says(JUMP), "");
    he.Key(0x22, true);
    he.Picture();
    CHECK_EQ(he.Says(JUMP), "dp");

    he.devices.wheel = -120;
    CHECK(wait(JUMP, MOUSE) == Chosen::Done);
    CHECK_EQ(int(he.layout[JUMP].of[MOUSE]), int(WHEEL_DOWN));
    he.devices.triggers[1] = 200;
    CHECK(wait(JUMP, PAD) == Chosen::Done);
    CHECK(he.layout[JUMP].of[PAD] == PAD_RT && he.layout[USE].of[PAD] == PAD_Y);

    he.Key(KEY_ESCAPE, true);
    CHECK(wait(JUMP, KEYS) == Chosen::GivenUp);
    CHECK_EQ(int(he.layout[JUMP].of[KEYS]), 0x22);
    CHECK_EQ(he.Says(PAUSE), "");
    he.Key(KEY_ESCAPE, false);
    he.Picture();
    he.Key(KEY_ESCAPE, true);
    CHECK(wait(JUMP, PAD) == Chosen::GivenUp);
    CHECK_EQ(int(he.layout[JUMP].of[PAD]), int(NONE));
    CHECK(wait(FORWARD, PAD) == Chosen::GivenUp);
}
