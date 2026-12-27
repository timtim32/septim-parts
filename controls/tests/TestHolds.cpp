#include "Made.h"

namespace
{
// Somebody whose strikes last a while.
struct Fighter : Player
{
    StrikeKey key;
    Striker he;
    bool may = true;
    double picture = 1.0 / 60;
    StrikeNow Go()
    {
        Picture();
        const StrikeNow now = key.Go(controls.Ask(USE), he, may, picture, settings);
        if (now.does == Does::Strikes || now.does == Does::StrikesHard)
            he.striking = true;
        return now;
    }
    // Holds that long, lets go, and gives the last thing that came of it.
    Does Hold(double seconds)
    {
        he.striking = false;
        Mouse(MOUSE_LEFT, true);
        Does last = Go().does;
        for (int i = 0; i < std::lround(seconds / picture); ++i)
            if (const Does one = Go().does; one != Does::Nothing)
                last = one;
        Mouse(MOUSE_LEFT, false);
        if (const Does one = Go().does; one != Does::Nothing)
            last = one;
        return last;
    }
};
} // namespace

TEST_CASE("strike: tap and hold")
{
    for (const int pictures : {30, 60, 120})
    {
        Fighter he;
        he.picture = 1.0 / pictures;
        CHECK(he.Hold(0) == Does::Strikes);
        CHECK(he.Hold(0.25) == Does::Strikes);
        CHECK(he.Hold(0.30) == Does::Strikes); // More than 0.3 s.
        CHECK(he.Hold(0.35) == Does::StrikesHard);
        CHECK(he.Hold(2) == Does::StrikesHard);
    }
    // It waits in its first picture as long as it can still become a strong one.
    Fighter he;
    he.Mouse(MOUSE_LEFT, true);
    StrikeNow now = he.Go();
    CHECK(now.does == Does::Strikes && now.waits);
    now = he.Go();
    CHECK(now.does == Does::Nothing && now.waits);
    he.Mouse(MOUSE_LEFT, false);
    CHECK(!he.Go().waits);
    he.settings.strikeRunsOn = 1; // Ours: it runs on.
    he.he.striking = false;
    he.Mouse(MOUSE_LEFT, true);
    now = he.Go();
    CHECK(now.does == Does::Strikes && !now.waits && !he.Go().waits);
    he.picture = 1;
    now = he.Go();
    CHECK(now.does == Does::StrikesHard && !now.waits);
    CHECK(he.Go().does == Does::Nothing); // Once.
}

TEST_CASE("strike: when a long hold gives an ordinary one")
{
    const auto hold = [](auto change)
    {
        Fighter he;
        change(he.he);
        return he.Hold(1);
    };
    CHECK(hold([](Striker&) {}) == Does::StrikesHard);
    CHECK(hold([](Striker& he) { he.swims = true; }) == Does::Strikes);
    CHECK(hold([](Striker& he) { he.tooHeavy = true; }) == Does::Strikes);
    CHECK(hold([](Striker& he) { he.kind = WeaponKind::Staff; }) == Does::Strikes);
    CHECK(hold([](Striker& he) { he.inAir = true, he.acrobatics = 49; }) == Does::Strikes);
    CHECK(hold([](Striker& he) { he.inAir = true, he.acrobatics = 50; }) == Does::StrikesHard);
    Fighter he;
    he.he.swims = true;
    he.Mouse(MOUSE_LEFT, true);
    CHECK(he.Go().waits);
    for (int i = 0; i < 30; ++i)
        he.Go();
    CHECK(!he.Go().waits); // Then it runs.
}

TEST_CASE("strike: the weapon is away")
{
    Fighter he;
    he.he.weapon = Weapon::Away;
    he.Mouse(MOUSE_LEFT, true);
    CHECK(he.Go().does == Does::TakesOut);
    he.he.weapon = Weapon::ComesOut;
    for (int i = 0; i < 60; ++i)
        CHECK(he.Go().does == Does::Nothing);
    he.he.weapon = Weapon::Out;
    // Only now the clock runs.
    int pictures = 0;
    StrikeNow now;
    while (now.does == Does::Nothing && pictures < 100)
        now = he.Go(), ++pictures;
    CHECK(now.does == Does::StrikesHard);
    CHECK_EQ(pictures, 20); // The one in which it is out, 18 for 0.3 s, and one more.

    Fighter tap;
    tap.he.weapon = Weapon::Away;
    CHECK(tap.Hold(0) == Does::TakesOut);
    tap.he.weapon = Weapon::Out;
    for (int i = 0; i < 60; ++i)
        CHECK(tap.Go().does == Does::Nothing); // That press does not strike.
    tap.Mouse(MOUSE_LEFT, true);
    CHECK(tap.Go().does == Does::Strikes);
}

TEST_CASE("strike: a press during a strike is kept")
{
    Fighter he;
    he.Hold(0);
    for (int i = 0; i < 3; ++i) // One is kept, never two.
    {
        he.Mouse(MOUSE_LEFT, true);
        CHECK(he.Go().does == Does::Nothing);
        he.Mouse(MOUSE_LEFT, false);
        CHECK(he.Go().does == Does::Nothing);
    }
    he.he.striking = false;
    StrikeNow now = he.Go();
    CHECK(now.does == Does::Strikes && !now.waits); // He let go already.
    he.he.striking = false;
    CHECK(he.Go().does == Does::Nothing);
    // Held into the next one it can become a strong one.
    he.Hold(0);
    he.Mouse(MOUSE_LEFT, true);
    he.Go();
    he.he.striking = false;
    now = he.Go();
    CHECK(now.does == Does::Strikes && now.waits);
    he.picture = 1;
    CHECK(he.Go().does == Does::StrikesHard);
    he.Mouse(MOUSE_LEFT, false);
    // Not when he sneaks.
    he.Hold(0);
    he.he.sneaks = true;
    he.Mouse(MOUSE_LEFT, true);
    he.Go();
    he.he.striking = false;
    CHECK(he.Go().does == Does::Nothing);
    he.he.sneaks = false;
    // Staggering drops it.
    he.Mouse(MOUSE_LEFT, false);
    he.Hold(0);
    he.Mouse(MOUSE_LEFT, true);
    he.Go();
    he.may = false;
    CHECK(he.Go().does == Does::Nothing);
    he.may = true;
    he.he.striking = false;
    CHECK(he.Go().does == Does::Nothing);
}

TEST_CASE("strike: the bow")
{
    Fighter he;
    he.he.kind = WeaponKind::Bow;
    he.Mouse(MOUSE_LEFT, true);
    CHECK(he.Go().does == Does::Draws);
    for (int i = 0; i < 100; ++i)
        CHECK(he.Go().does == Does::Nothing);
    he.Mouse(MOUSE_LEFT, false);
    CHECK(he.Go().does == Does::LetsGo);
    CHECK(he.Go().does == Does::Nothing);
    // Let go and pressed again within one picture.
    he.Mouse(MOUSE_LEFT, true);
    he.Go();
    he.Mouse(MOUSE_LEFT, false);
    he.Mouse(MOUSE_LEFT, true);
    CHECK(he.Go().does == Does::LetsGo);
    he.he.striking = true;
    CHECK(he.Go().does == Does::Nothing);
    he.he.striking = false;
    CHECK(he.Go().does == Does::Draws);
    // A menu opens.
    const StrikeNow now = he.key.Go({}, he.he, true, 0.01, GAME);
    CHECK(now.does == Does::TakesArrowOff);
    // Pressed and let go while the last arrow flies: nothing to draw any more.
    he.he.striking = true;
    he.Mouse(MOUSE_LEFT, false);
    he.Go();
    he.Mouse(MOUSE_LEFT, true);
    he.Go();
    he.Mouse(MOUSE_LEFT, false);
    he.Go();
    he.he.striking = false;
    CHECK(he.Go().does == Does::Nothing && !he.key.drawn);
}

TEST_CASE("another window in front: what was held is dropped")
{
    Fighter he;
    const auto away = [&]
    {
        he.Go();
        he.devices.inFront = false;
        const StrikeNow now = he.Go();
        CHECK(he.Go().does == Does::Nothing);
        he.devices.inFront = true;
        he.Mouse(MOUSE_LEFT, false);
        he.he.striking = false;
        CHECK(he.Go().does == Does::Nothing);
        return now;
    };
    he.he.kind = WeaponKind::Bow;
    he.Mouse(MOUSE_LEFT, true);
    CHECK(away().does == Does::TakesArrowOff);
    he.he.kind = WeaponKind::Hand;
    he.Mouse(MOUSE_LEFT, true);
    StrikeNow now = away();
    CHECK(now.does == Does::StopsStrike && !now.waits);
    he.settings.strikeRunsOn = 1; // That one is under way.
    he.Mouse(MOUSE_LEFT, true);
    CHECK(away().does == Does::Nothing);
    he.settings.strikeRunsOn = 0;
    // The next strike that he asked for with a held key is dropped too.
    he.Hold(0);
    he.Mouse(MOUSE_LEFT, true);
    CHECK(away().does == Does::Nothing);

    Player quick;
    ViewKey view;
    quick.Key(0x04, true);
    quick.Key(0x13, true);
    quick.Picture();
    view.Go(quick.controls.Ask(VIEW), 0.1, GAME);
    quick.devices.inFront = false;
    quick.Picture();
    const QuickNow none = QuickKeys(quick.controls, {});
    CHECK(none.shows == -1 && none.uses == -1);
    CHECK(!view.Go(quick.controls.Ask(VIEW), 0.1, GAME).otherView);
}

TEST_CASE("both sticks: only the console")
{
    for (const Device kind : {PAD, PLAIN_PAD})
        for (const bool leftFirst : {true, false})
        {
            Player he;
            he.devices.pad = kind;
            FillColumn(he.layout, PLAIN_PAD);
            const auto left = static_cast<std::uint8_t>(kind == PAD ? int(PAD_LEFT_STICK) : int(PLAIN_LEFT_STICK));
            const auto right = static_cast<std::uint8_t>(left + 1);
            SneakKey sneak;
            ViewKey view;
            bool sneaks = false;
            int views = 0, consoles = 0;
            const auto go = [&](std::uint8_t button, bool down)
            {
                he.Pad(button, down);
                for (int i = 0; i < 3; ++i)
                {
                    he.Picture();
                    if (sneak.Go(he.controls.Ask(SNEAK), false, false, false))
                        sneaks = !sneaks;
                    views += view.Go(he.controls.Ask(VIEW), 0.01, GAME).otherView;
                    consoles += he.controls.Pressed(CONSOLE);
                }
            };
            go(leftFirst ? left : right, true);
            CHECK_EQ(sneaks, leftFirst); // At once, without waiting.
            go(leftFirst ? right : left, true);
            CHECK(!sneaks && consoles == 1);
            go(right, false);
            go(left, false);
            CHECK(!sneaks && views == 0 && consoles == 1);
            go(right, true);
            go(right, false);
            go(left, true);
            go(left, false);
            CHECK(sneaks && views == 1 && consoles == 1);
        }
}

TEST_CASE("view: tap and hold")
{
    for (const int pictures : {20, 60, 125})
    {
        const auto hold = [&](double seconds)
        {
            Player he;
            ViewKey key;
            std::string all;
            he.Key(0x13, true);
            for (int i = 0; i < 2 * pictures; ++i)
            {
                if (i == std::lround(seconds * pictures))
                    he.Key(0x13, false);
                he.Picture();
                const auto now = key.Go(he.controls.Ask(VIEW), 1.0 / pictures, GAME);
                if (now.otherView)
                    all += 'v';
                if (now.around && (all.empty() || all.back() != 'a'))
                    all += 'a';
            }
            return all;
        };
        CHECK_EQ(hold(0.1), "v");
        CHECK_EQ(hold(0.45), "v");
        CHECK_EQ(hold(0.6), "a");
    }
    // A menu opens: neither.
    ViewKey key;
    key.Go({true, true, false}, 0.1, GAME);
    CHECK(!key.Go({}, 0.1, GAME).otherView);
}

TEST_CASE("cast: again and again, but not after one that failed")
{
    CastKey key;
    CHECK(!key.Go({}, true));
    CHECK(key.Go({true, true, false}, true));
    CHECK(!key.Go({true, false, false}, false)); // Still at the last one.
    CHECK(key.Go({true, false, false}, true));
    key.Failed();
    CHECK(!key.Go({true, false, false}, true));
    CHECK(!key.Go({false, false, true}, true));
    CHECK(key.Go({true, true, false}, true));
    key.Failed();
    CHECK(key.Go({true, true, true}, true)); // Let go and pressed again within one picture.
}

TEST_CASE("block with a bow, sneaking, quick keys")
{
    ZoomKey zoom;
    CHECK(!zoom.Go({true, true, false}, false));
    CHECK(!zoom.Go({true, false, false}, true)); // Not a new press.
    CHECK(zoom.Go({true, true, false}, true));
    CHECK(zoom.Go({true, false, false}, true));
    CHECK(!zoom.Go({true, false, false}, false));
    CHECK(!zoom.Go({true, false, false}, true));
    zoom.Go({true, true, false}, true);
    CHECK(!zoom.Go({false, false, true}, true));

    const Answer press{true, true, false}, holds{true, false, false}, back{false, false, false, true, true};
    SneakKey sneak;
    CHECK(sneak.Go(press, false, false, false) && !sneak.Go(holds, false, false, false));
    CHECK(sneak.Go(back, false, true, false)); // The second stick came in: as it was.
    CHECK(!sneak.Go(back, false, false, false));
    CHECK(!sneak.Go(press, true, false, false) && !sneak.Go(press, false, true, false));
    CHECK(!sneak.Go(press, false, false, true));
    CHECK(!sneak.Go(back, false, false, false)); // That press had done nothing.
    sneak.Go(press, false, false, false);
    CHECK(!sneak.Go({false, false, false, true, false}, false, false, false)); // Another window: he stays down.
    sneak.Go(press, false, false, false);
    sneak.Go({false, false, true}, false, false, false);
    CHECK(!sneak.Go(back, false, false, false));

    Player he;
    he.Key(0x04, true);
    he.Picture();
    QuickNow quick = QuickKeys(he.controls, {});
    CHECK(quick.shows == 2 && quick.uses == -1);
    he.Key(0x04, false);
    he.Picture();
    quick = QuickKeys(he.controls, {});
    CHECK(quick.shows == -1 && quick.uses == 2);
    Now off;
    off.off = true;
    CHECK(QuickKeys(he.controls, off).uses == -1);
    he.Picture();
    CHECK(QuickKeys(he.controls, {}).uses == -1);
}
