#include "Page.h"

#include "septim/rules/Values.h"

using namespace septim::rules;

TEST_CASE("rules values: four layers")
{
    Layers value{50, -80, 10, -5};
    CHECK_LIKE(Now(value), -25);
    // The sum is cut for the player. For others it is cut before magic too, and that can make a difference of 1.
    value = {50, 0.6f, 0.5f, 0};
    CHECK_EQ(WholeNow(value, true), 51);
    CHECK_EQ(WholeNow(value, false), 50);
    value = {50, 0.5f, 0.25f, 0};
    CHECK_EQ(WholeNow(value, true), 50);
    value = {50, 0, 0, -5};
    CHECK_EQ(WholeNow(value, false), 45);
    value = {0, -2.7f, 0, 0}; // Toward 0.
    CHECK_EQ(WholeNow(value, true), -2);
    CHECK_EQ(WholeNow(value, false), -2);
}
TEST_CASE("rules values: wounds")
{
    Layers health{100, 0, 0, 0};
    Wound(health, -30, {true});
    CHECK_LIKE(Now(health), 70);
    Wound(health, 29, {true});
    CHECK_LIKE(health.wounds, -1);
    Wound(health, 5, {true}); // Not above the full value.
    CHECK_LIKE(health.wounds, 0);
    Wound(health, -130, {true, true});
    CHECK_LIKE(Now(health), -30);
    Wound(health, -10, {true, false, true});
    CHECK_LIKE(Now(health), -30);
    Wound(health, 10, {true, false, true});
    CHECK_LIKE(Now(health), -20);
    Layers strength{50, 0, 0, 0};
    Wound(strength, -10, {false, true}); // Far away only the pools take them.
    CHECK_LIKE(strength.wounds, 0);
    Wound(strength, -10, {false, false, true}); // God mode is for the pools.
    CHECK_LIKE(strength.wounds, -10);

    Layers fatigue{20, 0, 0, 0};
    Spend(fatigue, 15);
    CHECK_LIKE(Now(fatigue), 5);
    Spend(fatigue, 15);
    CHECK_LIKE(Now(fatigue), 0);
    fatigue.wounds = -25;
    Spend(fatigue, 15);
    CHECK_LIKE(Now(fatigue), -5);
    Spend(fatigue, -15);
    CHECK_LIKE(Now(fatigue), -5);
}
TEST_CASE("rules values: the pools of the player")
{
    CHECK_LIKE(PlayerHealth(40, 0, GAME), 80);
    CHECK_LIKE(PlayerHealth(50, 0, GAME), 100);
    CHECK_LIKE(PlayerHealth(53, 21, GAME), 127);
    CHECK_LIKE(PlayerHealth(53.9f, 21, GAME), 127);
    CHECK_LIKE(PlayerHealth(54, 21, GAME), 129);
    CHECK_LIKE(PlayerMagicka(40, 0, GAME), 80);
    CHECK_LIKE(PlayerMagicka(50, 15, GAME), 150);
    CHECK_LIKE(PlayerMagicka(45, 20, GAME), 180);
    CHECK_LIKE(PlayerMagicka(45.9f, 20, GAME), 180);
    CHECK_LIKE(PlayerMagicka(46, 20, GAME), 184);
    CHECK_LIKE(MostFatigue(40, 30, 50, 60), 180);
}
TEST_CASE("rules values: others, by their level")
{
    CHECK_EQ(HealthByLevel(50, 40, 2, false, ClassKind::Magic, GAME), 26); // The page has one level less.
    CHECK_EQ(HealthByLevel(50, 40, 1, false, ClassKind::Magic, GAME), 18);
    CHECK_EQ(HealthByLevel(50, 40, -9, false, ClassKind::Magic, GAME), 18);
    CHECK_EQ(HealthByLevel(50, 40, 4, true, ClassKind::Combat, GAME), 53);
    CHECK_EQ(HealthByLevel(50, 50, 5, false, ClassKind::Stealth, GAME), 66);
    CHECK_EQ(HealthByLevel(75, 80, 21, true, ClassKind::Combat, GAME), 197);
    CHECK_EQ(HealthByLevel(76, 80, 21, true, ClassKind::Combat, GAME), 198);
    CHECK_EQ(HealthByLevel(50, 50, 4, false, ClassKind::Stealth, GAME), 52); // 62 × 0.85 is 52.7.
    CHECK_EQ(HealthByLevel(51, 50, 4, false, ClassKind::Stealth, GAME), 52); // 50.5 is cut first.
    CHECK_EQ(MagickaByLevel(41, GAME), 102);
    CHECK_EQ(MagickaByLevel(42, GAME), 105);

    AttributeCase attribute;
    attribute.level = 11;
    CHECK_EQ(AttributeByLevel(attribute, GAME), 40);
    attribute.first = true;
    CHECK_EQ(AttributeByLevel(attribute, GAME), 45);
    attribute.mainSkills = 2;
    attribute.otherSkills = 1;
    CHECK_EQ(AttributeByLevel(attribute, GAME), 67);
    attribute.second = true;
    CHECK_EQ(AttributeByLevel(attribute, GAME), 72);
    attribute.level = 24;
    CHECK_EQ(AttributeByLevel(attribute, GAME), 100);
    CHECK_EQ(SkillByLevel(11, true, false, 0, GAME), 35);
    CHECK_EQ(SkillByLevel(11, false, false, 5, GAME), 11);
    CHECK_EQ(SkillByLevel(11, true, true, 10, GAME), 55);
    CHECK_EQ(SkillByLevel(60, true, true, 10, GAME), 100);
    CHECK_EQ(SkillByLevel(1, true, false, 0, GAME), 25); // Nothing from the first level.
    // To the nearest, and a half to the even number.
    CHECK_EQ(SkillByLevel(6, false, false, 0, GAME), 6);  // 5.5
    CHECK_EQ(SkillByLevel(16, false, false, 0, GAME), 6); // 6.5
    CHECK_EQ(SkillByLevel(26, false, false, 0, GAME), 8); // 7.5
    CHECK_EQ(SkillByLevel(15, false, false, 0, GAME), 6); // 6.4
    AttributeCase other;
    other.otherSkills = 1;
    other.level = 4;
    CHECK_EQ(AttributeByLevel(other, GAME), 41); // 40.6
    other.level = 3;
    CHECK_EQ(AttributeByLevel(other, GAME), 40); // 40.4
}
TEST_CASE("rules values: getting it back")
{
    CHECK_LIKE(FatigueBack(50, GAME), 10);
    CHECK_LIKE(MagickaBack(50, 100, false, false, GAME), 1.75);
    CHECK_LIKE(MagickaBack(100, 200, false, false, GAME), 5.5);
    CHECK_LIKE(MagickaBack(30, 80, false, false, GAME), 1.08);
    CHECK_LIKE(MagickaBack(30, 80, true, false, GAME), 0);
    CHECK_LIKE(MagickaBack(30, 80, false, true, GAME), 0);

    CHECK(!AfterHours(Passing::Journey, 0.9f, GAME).allHealth);
    CHECK_LIKE(AfterHours(Passing::Journey, 0.9f, GAME).seconds, 0);
    CHECK(AfterHours(Passing::Journey, 1, GAME).allHealth);
    CHECK_LIKE(AfterHours(Passing::Journey, 3.5f, GAME).seconds, 6);
    CHECK(AfterHours(Passing::Rest, 1, GAME).allHealth);
    CHECK_LIKE(AfterHours(Passing::Rest, -2, GAME).seconds, 0);
    CHECK_LIKE(AfterHours(Passing::Rest, 2, GAME).seconds, 7200);
}
TEST_CASE("rules values: running, and being tired")
{
    const int page[][2] = {{24, 8}, {25, 6}, {50, 4}, {75, 2}, {100, 0}};
    for (const auto& [athletics, cost] : page)
        CHECK_LIKE(RunningCost(StepOf(athletics, GAME), 0.5f, GAME), cost);
    CHECK_LIKE(DrawnBowCost(Step::Novice, GAME), 15);
    CHECK_LIKE(DrawnBowCost(Step::Apprentice, GAME), 0);
    CHECK_LIKE(TiredFactor(200, 200, GAME), 1);
    CHECK_LIKE(TiredFactor(100, 200, GAME), 0.75);
    CHECK_LIKE(TiredFactor(0, 200, GAME), 0.5);
    CHECK_LIKE(TiredFactor(240, 200, GAME), 1.1);
    CHECK_LIKE(TiredFactor(-100, 200, GAME), 0.25);
    CHECK_LIKE(TiredFactor(0, 0, GAME), 1);
}
