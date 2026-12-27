#include "Made.h"

#include <vector>

namespace
{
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
};
// Somebody whose strikes last a while, with the times of one sword: it hits 0.35 s after it began to run, and the next
// one may follow at 0.45 s; a strong one hits at 0.33 s and is over at 0.9 s.
struct Swordsman : Fighter
{
    struct Seen
    {
        char what; // o: ordinary, S: strong, h: one hits.
        double at;
    };
    std::vector<Seen> seen;
    double time = 0, ran = 0;
    bool strong = false;

    void For(double seconds)
    {
        for (long i = std::lround(seconds / picture); i > 0; --i)
        {
            const StrikeNow now = Go();
            if (now.does == Does::Strikes || now.does == Does::StrikesHard)
            {
                strong = now.does == Does::StrikesHard;
                seen.push_back({strong ? 'S' : 'o', time});
                ran = 0;
                he.pastHit = false;
            }
            time += picture;
            if (!he.striking || now.waits)
                continue;
            ran += picture;
            if (!he.pastHit && ran >= (strong ? 0.33 : 0.35))
            {
                he.pastHit = true;
                seen.push_back({'h', time});
            }
            he.striking = ran < (strong ? 0.9 : 0.45);
        }
    }
    void Hold(double seconds)
    {
        Mouse(MOUSE_LEFT, true);
        For(seconds);
        Mouse(MOUSE_LEFT, false);
    }
    std::string All() const
    {
        std::string all;
        for (const Seen& one : seen)
            all += one.what;
        return all;
    }
};
} // namespace

TEST_CASE("strike: tap and hold")
{
    for (const int pictures : {30, 60, 120})
    {
        const auto hold = [&](double seconds)
        {
            Swordsman he;
            he.picture = 1.0 / pictures;
            he.Hold(seconds);
            he.For(3);
            return he.All();
        };
        CHECK_EQ(hold(0.034), "oh");
        CHECK_EQ(hold(0.20), "oh");
        CHECK_EQ(hold(0.30), "oh");   // More than 0.3 s.
        CHECK_EQ(hold(0.37), "ohSh"); // Both hit, also when he lets go before the strong one begins.
        CHECK_EQ(hold(1), "ohSh");

        Swordsman he;
        he.picture = 1.0 / pictures;
        he.Hold(1);
        he.For(2);
        CHECK_EQ(he.seen.size(), std::size_t{4});
        if (he.seen.size() != 4)
            continue;
        CHECK(he.seen[1].at >= 0.5 && he.seen[1].at <= 0.6 + he.picture);
        CHECK(he.seen[2].at >= 0.6 && he.seen[2].at <= 0.7 + he.picture);
        CHECK_NEAR(he.seen[3].at - he.seen[2].at, 0.33, 1.01 * he.picture);
    }
}

TEST_CASE("strike: held after a strong one, the next strong one follows")
{
    for (const int pictures : {30, 60, 120})
    {
        Swordsman he;
        he.picture = 1.0 / pictures;
        he.Hold(6);
        he.For(3);
        const std::string all = he.All();
        CHECK(all.size() >= 10 && all.substr(0, 4) == "ohSh");
        double before = 0;
        for (std::size_t i = 2; i < all.size(); i += 2)
        {
            CHECK(all[i] == 'S' && all[i + 1] == 'h');
            if (i > 2)
                CHECK_NEAR(he.seen[i].at - before, 0.9 + 0.3, 2.01 * he.picture);
            before = he.seen[i].at;
        }
    }
    // Something forbids it before it begins: nothing follows. [own]
    Swordsman wet;
    wet.Hold(0.4);
    wet.he.swims = true;
    wet.For(3);
    CHECK_EQ(wet.All(), "oh");
    // Let go during the strong one: no more. Something forbids it: neither.
    Swordsman he;
    he.Hold(0.8);
    he.For(3);
    CHECK_EQ(he.All(), "ohSh");
    he.seen.clear();
    he.Mouse(MOUSE_LEFT, true);
    he.For(0.8);
    he.he.swims = true;
    he.For(3);
    CHECK_EQ(he.All(), "ohSh");
}

TEST_CASE("strike: the first picture, and how long it waits")
{
    Fighter he;
    he.Mouse(MOUSE_LEFT, true);
    StrikeNow now = he.Go();
    CHECK(now.does == Does::Strikes && now.waits);
    int pictures = 1;
    while (he.Go().waits)
        ++pictures;
    CHECK(pictures == 12 || pictures == 13); // 0.2 s: before the clock is over, so it always runs on by itself.
    he.Mouse(MOUSE_LEFT, false);
    he.Go();
    he.he.striking = false;
    he.Mouse(MOUSE_LEFT, true);
    CHECK(he.Go().waits && he.Go().waits);
    he.Mouse(MOUSE_LEFT, false);
    CHECK(!he.Go().waits);
    // Ours: it runs on at once, and until it hits the strong one takes its place.
    he.settings.strikeRunsOn = 1;
    he.he.striking = false;
    he.Mouse(MOUSE_LEFT, true);
    now = he.Go();
    CHECK(now.does == Does::Strikes && !now.waits && !he.Go().waits);
    he.picture = 1;
    now = he.Go();
    CHECK(now.does == Does::StrikesHard && !now.waits);
    CHECK(he.Go().does == Does::Nothing); // Once.

    Swordsman sword;
    sword.settings.strikeRunsOn = 1;
    sword.Hold(0.5);
    sword.For(2);
    CHECK_EQ(sword.All(), "oSh");
    CHECK_NEAR(sword.seen[1].at, 0.3, 0.034);
    // Past the hit it comes after it.
    sword.seen.clear();
    sword.settings.strongStrikeAfter = 0.4f;
    sword.Hold(0.5);
    sword.For(2);
    CHECK_EQ(sword.All(), "ohSh");
}

TEST_CASE("strike: when a long hold gives an ordinary one")
{
    const auto hold = [](auto change)
    {
        Swordsman he;
        change(he.he);
        he.Hold(1);
        he.For(1);
        return he.All();
    };
    CHECK(hold([](Striker&) {}) == "ohSh");
    CHECK(hold([](Striker& he) { he.swims = true; }) == "oh");
    CHECK(hold([](Striker& he) { he.tooHeavy = true; }) == "oh");
    CHECK(hold([](Striker& he) { he.kind = WeaponKind::Staff; }) == "oh");
    CHECK(hold([](Striker& he) { he.inAir = true, he.acrobatics = 49; }) == "oh");
    CHECK(hold([](Striker& he) { he.inAir = true, he.acrobatics = 50; }) == "ohSh");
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

    // The same for a press while it comes out; a tap is lost.
    Fighter later;
    later.he.weapon = Weapon::ComesOut;
    later.Go();
    later.Mouse(MOUSE_LEFT, true);
    CHECK(later.Go().does == Does::Nothing);
    later.he.weapon = Weapon::Out;
    pictures = 0;
    now = {};
    while (now.does == Does::Nothing && pictures < 100)
        now = later.Go(), ++pictures;
    CHECK(now.does == Does::StrikesHard);
    CHECK_EQ(pictures, 20);
    // A bow is drawn at once.
    Fighter archer;
    archer.he.kind = WeaponKind::Bow;
    archer.he.weapon = Weapon::Away;
    archer.Mouse(MOUSE_LEFT, true);
    CHECK(archer.Go().does == Does::TakesOut);
    archer.he.weapon = Weapon::ComesOut;
    CHECK(archer.Go().does == Does::Nothing);
    archer.he.weapon = Weapon::Out;
    CHECK(archer.Go().does == Does::Draws);

    Fighter tap;
    tap.he.weapon = Weapon::Away;
    tap.Mouse(MOUSE_LEFT, true);
    CHECK(tap.Go().does == Does::TakesOut);
    tap.Mouse(MOUSE_LEFT, false);
    tap.he.weapon = Weapon::ComesOut;
    CHECK(tap.Go().does == Does::Nothing);
    tap.Mouse(MOUSE_LEFT, true);
    CHECK(tap.Go().does == Does::Nothing);
    tap.Mouse(MOUSE_LEFT, false);
    CHECK(tap.Go().does == Does::Nothing);
    tap.he.weapon = Weapon::Out;
    for (int i = 0; i < 60; ++i)
        CHECK(tap.Go().does == Does::Nothing); // That press does not strike.
    tap.Mouse(MOUSE_LEFT, true);
    CHECK(tap.Go().does == Does::Strikes);
}

TEST_CASE("strike: a press during a strike is kept")
{
    Swordsman he;
    he.Hold(0.05);
    for (int i = 0; i < 3; ++i) // One is kept, never two.
    {
        he.Hold(0.05);
        he.For(0.05);
    }
    he.For(3);
    CHECK_EQ(he.All(), "ohoh"); // He let go already.
    // Held into the next one: the clock runs from the beginning of that, however long he holds before.
    he.seen.clear();
    he.Hold(0.05);
    he.For(0.05);
    he.Hold(2);
    he.For(3);
    CHECK_EQ(he.All().substr(0, 6), "ohohSh");
    CHECK(he.seen[4].at - he.seen[2].at >= 0.45 && he.seen[4].at - he.seen[2].at <= 0.7);
    // During a strong one too: it comes when that is over, as an ordinary one.
    he.seen.clear();
    he.Hold(0.8);
    he.For(0.1);
    he.Hold(0.05);
    he.For(3);
    CHECK_EQ(he.All(), "ohShoh");
    CHECK_NEAR(he.seen[4].at - he.seen[2].at, 0.9, 0.034);
    // Pressed once more while the strong one is kept: that changes nothing.
    he.seen.clear();
    he.Hold(0.4);
    he.For(0.05);
    he.Hold(0.05);
    he.For(3);
    CHECK_EQ(he.All(), "ohSh");
    // Not when he sneaks. A strong one does come. [own]
    he.seen.clear();
    he.he.sneaks = true;
    he.Hold(0.05);
    he.For(0.05);
    he.Hold(1);
    he.For(3);
    CHECK_EQ(he.All(), "oh");
    he.seen.clear();
    he.Hold(1);
    he.For(3);
    CHECK_EQ(he.All(), "ohSh");
    he.he.sneaks = false;
    // Staggering drops it, a kept strong one as well.
    for (const double seconds : {0.05, 0.4})
    {
        he.seen.clear();
        he.Hold(0.05);
        he.For(0.05);
        he.Hold(seconds);
        he.may = false;
        he.For(0.05);
        he.may = true;
        he.For(3);
        CHECK_EQ(he.All(), "oh");
    }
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
    // He still holds when it closes: nothing, until he let go and his arms do nothing.
    CHECK(he.Go().does == Does::Nothing);
    he.he.striking = true;
    he.Mouse(MOUSE_LEFT, false);
    CHECK(he.Go().does == Does::Nothing);
    he.Mouse(MOUSE_LEFT, true);
    CHECK(he.Go().does == Does::Nothing);
    he.he.striking = false;
    CHECK(he.Go().does == Does::Draws);
    he.may = false; // Staggering is the same.
    CHECK(he.Go().does == Does::Nothing);
    he.may = true;
    CHECK(he.Go().does == Does::Nothing);
    he.Mouse(MOUSE_LEFT, false);
    he.Go();
    he.Mouse(MOUSE_LEFT, true);
    CHECK(he.Go().does == Does::Draws);
    he.Mouse(MOUSE_LEFT, false);
    CHECK(he.Go().does == Does::LetsGo);
    // Without an arrow nothing happens.
    he.he.arrows = false;
    he.Mouse(MOUSE_LEFT, true);
    CHECK(he.Go().does == Does::Nothing);
    he.he.arrows = true;
    CHECK(he.Go().does == Does::Draws);
    he.Mouse(MOUSE_LEFT, false);
    CHECK(he.Go().does == Does::LetsGo);
    // Pressed and let go while the last arrow flies: a tap is lost.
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
    for (int i = 0; i < 2; ++i)
    {
        he.Mouse(MOUSE_LEFT, true);
        if (i == 0)
            he.Go();
        he.Mouse(MOUSE_LEFT, false);
        if (i == 0)
            he.Go();
    }
    he.Mouse(MOUSE_LEFT, true);
    CHECK(away().does == Does::Nothing);
    // So is a strong one that was chosen, but an ordinary strike that runs goes on.
    he.Mouse(MOUSE_LEFT, true);
    CHECK(he.Go().does == Does::Strikes);
    for (int i = 0; i < 30; ++i)
        he.Go();
    CHECK(he.key.next == StrikeKey::Next::Strong);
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
