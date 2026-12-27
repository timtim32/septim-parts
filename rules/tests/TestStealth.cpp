#include "Page.h"

#include "septim/rules/Stealth.h"

using namespace septim::rules;

TEST_CASE("rules stealth: locks")
{
    const int page[][2] = {{0, 1}, {7, 1}, {8, 2}, {20, 2}, {21, 3}, {40, 3}, {41, 4}, {80, 4}, {81, 5}, {100, 5}};
    for (const auto& [lock, tumblers] : page)
        CHECK_EQ(Tumblers(lock, GAME), tumblers);
    CHECK(!NeedsKey(99, GAME));
    CHECK(NeedsKey(100, GAME));
    CHECK_LIKE(LockChance(0, 1, GAME), 41);
    CHECK_LIKE(LockChance(50, 1, GAME), 56);
    CHECK_LIKE(LockChance(50, 3, GAME), 17.6);
    CHECK_LIKE(LockChance(50, 5, GAME), 3.776);
    CHECK_LIKE(LockChance(100, 5, GAME), 19.73);
    CHECK_LIKE(LockChance(150, 1, GAME), 71); // Held at 100.
    CHECK(LockChance(0, 5, GAME) < 0);        // Never.
    CHECK(!LockOpens(LockChance(0, 5, GAME), 0));
    CHECK(LockOpens(41, 4099));
    CHECK(!LockOpens(41, 4100));
}
TEST_CASE("rules stealth: pockets")
{
    CHECK_EQ(PocketChance(20, 10, 10, GAME), 45);
    CHECK_EQ(PocketChance(50, 10, 100, GAME), 54);
    CHECK_EQ(PocketChance(100, 5, 1, GAME), 85);
    CHECK_EQ(PocketChance(10, 60, 200, GAME), 5);
    CHECK_EQ(PocketChance(20, 10, 11, GAME), 44); // 44.9
    CHECK_EQ(PocketChance(20, 10, 19, GAME), 44); // 44.1
    CHECK_EQ(PocketChance(20, 10, 21, GAME), 43);
    CHECK_EQ(PocketChance(0, 2, 168, GAME), 21); // 22 with exact numbers. [measured]
    CHECK(PocketPicked(45, 44));
    CHECK(!PocketPicked(45, 45));
}

namespace
{
Look Case(float watcher, float sneak, float distance, float light, float boots)
{
    Look look;
    look.watcherSneak = watcher;
    look.sneak = sneak;
    look.distance = distance;
    look.light = light;
    look.boots = boots;
    look.moves = true;
    return look;
}
} // namespace

TEST_CASE("rules stealth: the cases of the page")
{
    Look look = Case(20, 20, 500, 50, 9);
    CHECK_EQ(Seen(look, GAME), 48);
    look.sneak = 50;
    look.sneaks = true;
    CHECK_EQ(Seen(look, GAME), 23);
    look.freeSight = false;
    CHECK_EQ(Seen(look, GAME), -18);
    look = Case(60, 50, 1000, 20, 0);
    look.moves = false;
    look.sneaks = look.outside = true;
    CHECK_EQ(Seen(look, GAME), -16);
    look = Case(20, 20, 1600, 90, 9);
    look.runs = true;
    CHECK_EQ(Seen(look, GAME), 0);
}
TEST_CASE("rules stealth: what else changes it")
{
    const auto with = [](auto change)
    {
        Look look = Case(20, 50, 500, 50, 9);
        look.sneaks = true;
        change(look);
        return Seen(look, GAME);
    };
    // Sound 24.53, light 42, skill -18.33, and 25 less.
    CHECK_EQ(with([](Look&) {}), 23);
    CHECK_EQ(with([](Look& l) { l.runs = true; }), 30);           // Sound 31.89
    CHECK_EQ(with([](Look& l) { l.fights = true; }), 49);         // 51.2
    CHECK_EQ(with([](Look& l) { l.fightEachOther = true; }), 48); // His sneaking does not count.
    CHECK_EQ(with([](Look& l) { l.step = Step::Apprentice; }), 23);
    CHECK_EQ(with([](Look& l) { l.step = Step::Journeyman; }), 13); // 14.93: the boots weigh nothing.
    CHECK_EQ(with([](Look& l) { l.step = Step::Expert; }), -1);     // No sound of steps.
    CHECK_EQ(with([](Look& l) { l.sneaks = false, l.step = Step::Expert; }), 48);
    CHECK_EQ(with([](Look& l) { l.watcherSleeps = true; }), -28); // Light -10
    CHECK_EQ(with([](Look& l) { l.watcherBlind = 100; }), -18);
    CHECK_EQ(with([](Look& l) { l.chameleon = 50; }), 2); // Light 21
    CHECK_EQ(with([](Look& l) { l.chameleon = 100; }), -100);
    CHECK_EQ(with([](Look& l) { l.invisible = true; }), -100);
    CHECK_EQ(with([](Look& l) { l.invisible = l.attacks = true; }), -100); // Not even then.
    CHECK_EQ(with([](Look& l) { l.watcherHasNightEye = true; }), 69);      // Light 100: 88.67
    CHECK_EQ(with([](Look& l) { l.light = 5; }), -18);
    CHECK_EQ(with([](Look& l) { l.light = 2; }), -18);                 // Not below 0.
    CHECK_EQ(with([](Look& l) { l.watcherInDeepWater = true; }), -22); // No sound, and light 21.
    CHECK_EQ(with([](Look& l) { l.attacks = true; }), 123);
    CHECK_EQ(with([](Look& l) { l.sneak = 50.9f; }), 23);        // Both are cut.
    CHECK_EQ(with([](Look& l) { l.watcherSneak = 22.9f; }), 23); // 24.2 if it were not.
    CHECK_EQ(with([](Look& l) { l.watcherBlind = l.chameleon = -50; }), 23);
}
TEST_CASE("rules stealth: at the edges")
{
    Look look = Case(0, 0, 1500, 0, 0);
    CHECK_EQ(Seen(look, GAME), -25); // Within reach.
    look.distance = 1500.5f;
    CHECK_EQ(Seen(look, GAME), 0);
    look.attacks = true;
    CHECK_EQ(Seen(look, GAME), 75);
    // At twice the reach the skill counts against the watcher, and there is neither sound nor light.
    look = Case(60, 0, 3000, 100, 20);
    CHECK_EQ(Seen(look, GAME), 0);
    look.attacks = true;
    CHECK_EQ(Seen(look, GAME), 45);
    look.light = 0;
    CHECK_EQ(Seen(look, GAME), 45);
    // A theft just now, near by.
    look = Case(0, 0, 900, 0, 0);
    look.invisible = true;
    look.stole = 100.5f;
    CHECK_EQ(Seen(look, GAME), 1);
    look.stole = 110;
    CHECK_EQ(Seen(look, GAME), 10);
    look.distance = 901;
    CHECK_EQ(Seen(look, GAME), -100);
    look = Case(0, 0, 0, 0, 0);
    Settings settings;
    settings.stealth.seen = -22; // Sound 22.4
    CHECK_EQ(Seen(look, settings), 1);
    settings.stealth.seen = -23;
    CHECK_EQ(Seen(look, settings), 0);
    settings.stealth.seen = -21; // 1.4
    CHECK_EQ(Seen(look, settings), 1);
    settings.stealth.seen = -20.3f;
    CHECK_EQ(Seen(look, settings), 2);
    look.moves = false;
    settings.stealth.seen = 0; // Exactly 0 is not seen.
    CHECK_EQ(Seen(look, settings), 0);
}
