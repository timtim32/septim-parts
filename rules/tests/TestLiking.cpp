#include "Page.h"

#include "septim/rules/Liking.h"

using namespace septim::rules;

TEST_CASE("rules liking: the cases of the page")
{
    Acquaintance of;
    CHECK_EQ(LikingOf(of, GAME), 40);
    of.fame = 30;
    of.race = 5;
    of.groups = {{20, 1}};
    CHECK_EQ(LikingOf(of, GAME), 94);
    of = {};
    of.responsibility = 80;
    of.infamy = 40;
    CHECK_EQ(LikingOf(of, GAME), 24);
    of.infamy = 0;
    of.bounty = 1000;
    of.weaponDrawn = true;
    CHECK_EQ(LikingOf(of, GAME), 29);
    of = {};
    of.personality = 60;
    of.othersPersonality = 100;
    of.responsibility = 20;
    of.fame = 100;
    of.race = -10;
    of.own = 5;
    CHECK_EQ(LikingOf(of, GAME), 85);
}
TEST_CASE("rules liking: each part is cut on its own, but for infamy")
{
    const auto with = [](auto change)
    {
        Acquaintance of;
        change(of);
        return LikingOf(of, GAME);
    };
    CHECK_EQ(with([](Acquaintance& a) { a.personality = 41; }), 40); // 40.75
    CHECK_EQ(with([](Acquaintance& a) { a.personality = 42; }), 41); // 41.5
    CHECK_EQ(with([](Acquaintance& a) { a.fame = 9; }), 42);         // 2.7
    CHECK_EQ(with([](Acquaintance& a) { a.fame = 9, a.own = 0.9f; }), 42);
    CHECK_EQ(with([](Acquaintance& a) { a.fame = -9; }), 38);
    CHECK_EQ(with([](Acquaintance& a) { a.fame = 66; }), 59);
    CHECK_EQ(with([](Acquaintance& a) { a.fame = 70; }), 60); // Held at 20.
    // Infamy: (1 - 0.3) times -0.3 of it. The fault: at a responsibility of 50 it should not count.
    CHECK_EQ(with([](Acquaintance& a) { a.infamy = 1; }), 39);
    CHECK_EQ(with([](Acquaintance& a) { a.infamy = 100; }), 20); // Held at 21.
    CHECK_EQ(with([](Acquaintance& a) { a.infamy = 100, a.responsibility = 15; }), 40);
    CHECK_EQ(with([](Acquaintance& a) { a.infamy = 100, a.responsibility = 10; }), 43);
    CHECK_EQ(with([](Acquaintance& a) { a.bounty = 1000, a.responsibility = 100; }), 37);
    CHECK_EQ(with([](Acquaintance& a) { a.bounty = 1000, a.responsibility = 80; }), 39); // -1.8
    CHECK_EQ(with([](Acquaintance& a) { a.bounty = 1000000, a.responsibility = 0; }), 60);
    CHECK_EQ(with([](Acquaintance& a) { a.fame = a.infamy = a.bounty = 1000, a.creature = true; }), 40);
    // A group: what it thinks times (1 + the rank).
    CHECK_EQ(with([](Acquaintance& a) { a.groups = {{10, -1}}; }), 40);
    CHECK_EQ(with([](Acquaintance& a) { a.groups = {{10, 0}, {-5, 2}}; }), 35);
    CHECK_EQ(with([](Acquaintance& a) { a.ill = true; }), 30);
    CHECK_EQ(with([](Acquaintance& a) { a.own = 500; }), 100);
    CHECK_EQ(with([](Acquaintance& a) { a.own = -500; }), 0);
}
TEST_CASE("rules liking: what is behind the point is thrown away part by part")
{
    const auto with = [](auto change)
    {
        Acquaintance of;
        of.responsibility = 10;
        of.infamy = 10; // 0.3, which stays.
        Settings settings;
        change(of, settings);
        return LikingOf(of, settings);
    };
    CHECK_EQ(with([](Acquaintance&, Settings&) {}), 40);
    CHECK_EQ(with([](Acquaintance& a, Settings&) { a.personality = 41; }), 40);
    CHECK_EQ(with([](Acquaintance& a, Settings&) { a.fame = 3; }), 40);
    CHECK_EQ(with([](Acquaintance& a, Settings&) { a.bounty = 333; }), 40);
    CHECK_EQ(with([](Acquaintance& a, Settings&) { a.race = 0.8f; }), 40);
    CHECK_EQ(with([](Acquaintance& a, Settings&) { a.groups = {{0.4f, 1}}; }), 40);
    CHECK_EQ(with([](Acquaintance& a, Settings&) { a.own = 0.8f; }), 40);
    CHECK_EQ(with([](Acquaintance& a, Settings& s) { a.weaponDrawn = true, s.liking.weaponDrawn = -9.8f; }), 31);
    CHECK_EQ(with([](Acquaintance& a, Settings& s) { a.ill = true, s.liking.ill = -9.8f; }), 31);
}
TEST_CASE("rules liking: talking somebody round")
{
    CHECK_EQ(MostFromTalking(50, 40, 40, GAME), 12);
    CHECK_EQ(MostFromTalking(50, 80, 20, GAME), 19);
    CHECK_EQ(MostFromTalking(90, 100, 10, GAME), 2);
    CHECK_EQ(MostFromTalking(0, 5, 50, GAME), 16);
    CHECK_EQ(MostFromTalking(1, 5, 50, GAME), 16); // 0 counts as 1.
    CHECK_EQ(MostFromTalking(100, 100, 0, GAME), 0);
    Settings strong;
    strong.liking.talk = 3;
    CHECK_EQ(MostFromTalking(50, 40, 40, strong), 50); // Not above 100 in all.
    CHECK_LIKE(ShareOfTalking(Reaction::Loves, Step::Novice, GAME), 100);
    CHECK_LIKE(ShareOfTalking(Reaction::Likes, Step::Novice, GAME), 50);
    CHECK_LIKE(ShareOfTalking(Reaction::Dislikes, Step::Master, GAME), -50);
    CHECK_LIKE(ShareOfTalking(Reaction::Hates, Step::Journeyman, GAME), -150);
    CHECK_LIKE(ShareOfTalking(Reaction::Hates, Step::Expert, GAME), -100);
}
TEST_CASE("rules liking: bribes")
{
    CHECK_EQ(BribeCost(1, 1, 5, 20, false, GAME), 9);
    CHECK_EQ(BribeCost(10, 5, 50, 30, false, GAME), 46);
    CHECK_EQ(BribeCost(30, 20, 100, 40, false, GAME), 191);
    CHECK_EQ(BribeCost(30, 20, 100, 40, true, GAME), 95);
    CHECK_EQ(BribeCost(400, 700, 100, 40, false, GAME), 10000);
    CHECK_EQ(BribeCost(400, 700, 100, 40, true, GAME), 5000);
    CHECK_EQ(BribeGives(50, 50, 40, 40, GAME), 13);
    CHECK_EQ(BribeGives(90, 80, 20, 60, GAME), 0);
    CHECK_EQ(BribeGives(20, 10, 100, 10, GAME), 34);
}
TEST_CASE("rules liking: crimes")
{
    const auto costs = [](Crime crime, float value, double gold, double liking)
    {
        const CrimeCosts got = CostsOf(crime, value, GAME);
        CHECK_LIKE(got.gold, gold);
        CHECK_LIKE(got.liking, liking);
    };
    costs(Crime::Steal, 100, 50, -50);
    costs(Crime::Steal, 0, 0.5, 0);
    costs(Crime::Steal, 1, 0.5, 0); // The gold is not cut, and the liking is, towards 0.
    costs(Crime::Steal, 7, 3.5, -3);
    costs(Crime::PickPocket, 100, 25, -25);
    costs(Crime::Trespass, 0, 5, -20);
    costs(Crime::Attack, 0, 40, -10);
    costs(Crime::StealHorse, 0, 250, -125);
    costs(Crime::Murder, 0, 1000, -50);
    CHECK(RaisesAlarm(99, 50, GAME));
    CHECK(!RaisesAlarm(100, 50, GAME));
    CHECK_LIKE(LikingOfWitness(-50, 40), -20);
    CHECK_LIKE(LikingBackWhenPaid(-50, 40, false), 20);
    CHECK_LIKE(LikingBackWhenPaid(-50, 40, true), 40); // A grudge stays.
    CHECK_LIKE(LikingBackWhenPaid(-50, 50, true), 50);
    CHECK_LIKE(LikingBackWhenPaid(-50, 80, true), 80); // The fault: more than he lost.
}
TEST_CASE("rules liking: starting a fight")
{
    CHECK_EQ(WishToFight(0, 0, 0, {}, GAME), 0);
    CHECK_EQ(WishToFight(5, 0, 0, {}, GAME), 0);
    CHECK_EQ(WishToFight(6, 0, 0, {}, GAME), 1);
    CHECK_EQ(WishToFight(6, 0, 200, {}, GAME), 1); // Nothing off up to 200.
    CHECK_EQ(WishToFight(6, 0, 300, {}, GAME), 0); // 0.5
    CHECK_EQ(WishToFight(6, 0, 1000, {}, GAME), -3);
    CHECK_EQ(WishToFight(5, 30, 0, 60, GAME), 5);
    CHECK_EQ(WishToFight(35, 30, 0, 30, GAME), 0); // Not better liked, so it does not count.
    CHECK_EQ(WishToFight(35, 30, 0, 31, GAME), 6);
    CHECK_EQ(WishToFight(300, 0, 0, {}, GAME), 100);
}
