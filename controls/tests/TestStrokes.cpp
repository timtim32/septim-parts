#include "Made.h"

TEST_CASE("strokes: in order, and at most 32")
{
    Strokes strokes;
    Stroke one;
    CHECK(!strokes.Next(one));
    for (int i = 0; i < 40; ++i)
        strokes.Add({static_cast<std::uint8_t>(0x10 + i), i % 2 == 0});
    CHECK_EQ(strokes.Count(), 32u);
    for (int i = 0; i < 32; ++i)
    {
        CHECK(strokes.Next(one));
        CHECK(one.key == 0x10 + i && one.down == (i % 2 == 0));
    }
    CHECK(!strokes.Next(one));
    strokes.Add({0x10, true});
    strokes.Empty();
    CHECK(!strokes.Next(one));
}

TEST_CASE("strokes: what repeats")
{
    // How often a key comes when it is held that long.
    const auto held = [](std::uint8_t key, double seconds, int pictures)
    {
        Strokes strokes;
        Stroke one;
        int times = 0;
        strokes.Add({key, true});
        for (int i = 0; i <= std::lround(seconds * pictures); ++i)
        {
            strokes.Go(1.0 / pictures, GAME);
            while (strokes.Next(one))
                times += one.down && one.key == key;
        }
        strokes.Add({key, false});
        strokes.Go(1, GAME);
        CHECK(strokes.Next(one) && !one.down && !strokes.Next(one));
        return times;
    };
    for (const int pictures : {25, 60, 144})
        for (const std::uint8_t key : {KEY_BACKSPACE, KEY_DELETE, KEY_LEFT, KEY_RIGHT})
        {
            CHECK_EQ(held(key, 0.45, pictures), 1);
            CHECK_EQ(held(key, 0.53, pictures), 2);
            CHECK_EQ(held(key, 1.03, pictures), 12); // At 0.5, 0.55 and so on up to 1.
        }
    for (const std::uint8_t key : {KEY_UP, KEY_DOWN, KEY_ENTER})
        CHECK_EQ(held(key, 2, 60), 1);
    CHECK_EQ(held(0x1E, 2, 60), 1);

    // They do not pile up when nobody takes them, or at 5 pictures a second.
    Strokes strokes;
    strokes.Add({KEY_BACKSPACE, true});
    for (int i = 0; i < 100; ++i)
        strokes.Go(0.2, GAME);
    CHECK_EQ(strokes.Count(), 1u);
    CHECK_EQ(held(KEY_BACKSPACE, 2, 5), 1 + 8); // At 0.6, 0.8 and so on.
    // The last one repeats; another key does not stop it, and another window does.
    Stroke one;
    strokes.Empty();
    strokes.Add({KEY_LEFT, true});
    strokes.Add({0x1E, true});
    strokes.Add({KEY_BACKSPACE, false});
    strokes.Empty();
    strokes.Go(0.1, GAME);
    strokes.Go(0.5, GAME);
    CHECK(strokes.Next(one) && one.key == KEY_LEFT && one.down);
    strokes.StopRepeating();
    strokes.Go(5, GAME);
    CHECK(!strokes.Next(one));
}

TEST_CASE("strokes: what they are to a menu")
{
    CHECK(MenuKeyOf({KEY_ENTER, true}, false, false) == MenuKey::Yes);
    CHECK(MenuKeyOf({KEY_ENTER, true}, false, true) == MenuKey::None); // The mouse moves.
    CHECK(MenuKeyOf({KEY_ENTER, false}, false, false) == MenuKey::None);
    CHECK(MenuKeyOf({KEY_UP, true}, true, true) == MenuKey::Up);
    CHECK(MenuKeyOf({KEY_DOWN, true}, false, false) == MenuKey::Down);
    CHECK(MenuKeyOf({KEY_LEFT, true}, false, false) == MenuKey::Left);
    CHECK(MenuKeyOf({KEY_RIGHT, true}, false, false) == MenuKey::Right);
    CHECK(MenuKeyOf({KEY_LEFT, true}, true, false) == MenuKey::PageLeft);
    CHECK(MenuKeyOf({KEY_RIGHT, true}, true, false) == MenuKey::PageRight);
    CHECK(MenuKeyOf({0x30, true}, false, false) == MenuKey::None);

    CHECK(MayType(0x1E, U'a', GAME) && !MayType(KEY_LEFT_OF_1, U'`', GAME) && !MayType(0x56, U'|', GAME));
    Settings other;
    other.consoleKey = 0x1E;
    CHECK(!MayType(0x1E, U'a', other) && MayType(KEY_LEFT_OF_1, U'`', other));
}

TEST_CASE("strokes: the arrow of the mouse")
{
    Arrow arrow;
    arrow.Go(10, 20, 1920, 1080);
    CHECK(arrow.x == 10 && arrow.y == 20);
    arrow.Go(-3, 0, 1024, 768);
    CHECK(arrow.x == 7);
    arrow.Go(1, 1, 3840, 2160);
    CHECK(arrow.x == 9 && arrow.y == 22);
    for (int i = 0; i < 3; ++i)
        arrow.Go(1, 0, 2560, 1440); // The fraction stays.
    CHECK_LIKE(arrow.x, 13);
    arrow.Go(1e9f, -1e9f, 1920, 1080);
    CHECK(arrow.x == 1919 && arrow.y == 0);
}
