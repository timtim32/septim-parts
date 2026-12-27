#include "Page.h"

#include "septim/rules/Walking.h"

using namespace septim::rules;

namespace
{
Walker Who(int speed, float worn, bool drawn, bool sneaks, int athletics = 0)
{
    Walker walker;
    walker.speed = speed;
    walker.worn = worn;
    walker.drawn = drawn;
    walker.sneaks = sneaks;
    walker.athletics = athletics;
    return walker;
}
} // namespace

TEST_CASE("rules walking: what one wears")
{
    CHECK_LIKE(WornWeightOf(40, Armour::Heavy, Step::Journeyman, GAME), 40);
    CHECK_LIKE(WornWeightOf(40, Armour::Heavy, Step::Expert, GAME), 20);
    CHECK_LIKE(WornWeightOf(40, Armour::Heavy, Step::Master, GAME), 0);
    CHECK_LIKE(WornWeightOf(40, Armour::Light, Step::Journeyman, GAME), 40);
    CHECK_LIKE(WornWeightOf(40, Armour::Light, Step::Expert, GAME), 0);
    CHECK_LIKE(WornWeightOf(40, Armour::Light, Step::Master, GAME), 0);
    CHECK_LIKE(WornWeightOf(40, Armour::None, Step::Master, GAME), 40);
    CHECK_LIKE(WornWeight(30, 100, 100), 30);
    CHECK_LIKE(WornWeight(30, 120, 100), 50); // A spell that adds 20 to the load.
    CHECK_LIKE(WornWeight(30, 71, 100), 1);
    CHECK_LIKE(WornWeight(30, 60, 100), 0);
}
TEST_CASE("rules walking: a person")
{
    CHECK_LIKE(WalkingSpeed(Who(50, 0, false, false), GAME), 121);
    CHECK_LIKE(WalkingSpeed(Who(50, 0, true, false), GAME), 110);
    CHECK_LIKE(WalkingSpeed(Who(50, 60, true, false), GAME), 92.4);
    CHECK_LIKE(WalkingSpeed(Who(100, 200, true, false), GAME), 78);
    CHECK_LIKE(WalkingSpeed(Who(40, 20, false, true), GAME), 67.162);
    CHECK_LIKE(WalkingSpeed(Who(100, 150, true, false), GAME), 78);
    CHECK_LIKE(WalkingSpeed(Who(100, 149, true, false), GAME), 78.347); // Held at 150.
    CHECK_LIKE(WalkingSpeed(Who(100, -10, true, false), GAME), 130);
    CHECK_LIKE(WalkingSpeed(Who(200, 0, true, false), GAME), 170); // Not held.
    CHECK_LIKE(WalkingSpeed(Who(0, 0, true, false), GAME), 90);
    CHECK_LIKE(WalkingSpeed(Who(-20, 0, true, false), GAME), 90);
}
TEST_CASE("rules walking: running")
{
    CHECK_LIKE(RunningSpeed(Who(50, 0, false, false, 0), GAME), 363);
    CHECK_LIKE(RunningSpeed(Who(50, 0, false, false, 50), GAME), 423.5);
    CHECK_LIKE(RunningSpeed(Who(50, 60, true, false, 50), GAME), 323.4);
    CHECK_LIKE(RunningSpeed(Who(100, 0, false, false, 100), GAME), 572);
    CHECK_LIKE(RunningSpeed(Who(40, 20, false, true, 30), GAME), 221.633);
    CHECK_LIKE(RunningSpeed(Who(50, 0, true, false, 200), GAME), 550); // Not held.
    CHECK_LIKE(RunningSpeed(Who(50, 0, true, false, -400), GAME), 0);
    Settings heavy;
    heavy.walk.drawnWeapon = 2;
    CHECK_LIKE(WalkingSpeed(Who(50, 150, true, false), heavy), 0);
}
TEST_CASE("rules walking: a creature, and what is in the air")
{
    CHECK_LIKE(CreatureSpeed(0, 0, GAME), 5);
    CHECK_LIKE(CreatureSpeed(10, 0, GAME), 34.5);
    CHECK_LIKE(CreatureSpeed(50, 0, GAME), 152.5);
    CHECK_LIKE(CreatureSpeed(50, 75, GAME), 122);
    CHECK_LIKE(CreatureSpeed(50, 300, GAME), 30.5); // Not held at 150.
    CHECK_LIKE(CreatureSpeed(50, 400, GAME), 0);

    CHECK_LIKE(FlyingSpeed(0, 0, GAME), 5);
    CHECK_LIKE(FlyingSpeed(50, 0, GAME), 152.5);
    CHECK_LIKE(FlyingSpeed(50, 1, GAME), 91.5);
    CHECK_LIKE(FlyingSpeed(50, 2.5f, GAME), 0);
    CHECK_LIKE(FlyingSpeed(50, 3, GAME), 0);
}
TEST_CASE("rules walking: in the water")
{
    CHECK_LIKE(SwimmingSpeed(Who(50, 0, false, false, 0), 0, false, GAME), 60.5);
    CHECK_LIKE(SwimmingSpeed(Who(50, 0, false, false, 100), 0, false, GAME), 62.92);
    CHECK_LIKE(SwimmingSpeed(Who(50, 0, false, false, 50), 0, true, GAME), 232.925);
    CHECK_LIKE(SwimmingSpeed(Who(50, 0, false, false, 50), 50, true, GAME), 349.388);
    CHECK_LIKE(SwimmingSpeed(Who(50, 0, false, true, 0), 0, false, GAME), 60.5); // Sneaking is not in it.
    CHECK_LIKE(SwimmingSpeed(Who(50, 0, false, false, 0), -200, false, GAME), 0);
}
TEST_CASE("rules walking: behind somebody, and far away")
{
    CHECK_LIKE(FollowingSpeed(300, 200, 150, GAME), 200);
    CHECK_LIKE(FollowingSpeed(300, 200, 149, GAME), 150);
    CHECK_LIKE(FollowingSpeed(100, 200, 149, GAME), 100); // A slow one gets no faster.
    CHECK_LIKE(FollowingSpeed(100, 200, 400, GAME), 100);
    CHECK_LIKE(FollowingSpeed(300, 51, 100, GAME), 1);
    CHECK_LIKE(FollowingSpeed(300, 50, 100, GAME), 300); // Nothing would be left: his own.
    CHECK_LIKE(FarAwaySpeed(110, false, GAME), 110);
    CHECK_LIKE(FarAwaySpeed(110, true, GAME), 220);
}
TEST_CASE("rules walking: what is seen of it")
{
    CHECK_LIKE(AnimationRate(121, 110, GAME), 1.1);
    CHECK_LIKE(AnimationRate(0.99f, 110, GAME), 0);
    CHECK_LIKE(AnimationRate(1, 100, GAME), 0.01);
    CHECK_LIKE(SpeedInSight(121, 110, 110, GAME), 121);
    CHECK_LIKE(SpeedInSight(121, 110, 80, GAME), 88);        // Sideways.
    CHECK_LIKE(SpeedInSight(152.5f, 100, 300, GAME), 457.5); // A creature that runs.
    CHECK_LIKE(SpeedInSight(121, 0, 80, GAME), 80);
}
TEST_CASE("rules walking: what one may carry")
{
    CHECK(!IsTooHeavy(200, 40, GAME));
    CHECK(!IsTooHeavy(200.9f, 40, GAME));
    CHECK(IsTooHeavy(201, 40, GAME));
    CHECK(IsTooHeavy(1, 0, GAME));
    CHECK(!IsTooHeavy(0.9f, 0, GAME));
    CHECK_LIKE(MostLoad(-3, GAME), 0);
    CHECK_LIKE(LoadOfOthers(199, 40, GAME), 199);
    CHECK_LIKE(LoadOfOthers(500, 40, GAME), 200);
    CHECK_LIKE(LoadOfOthers(-5, 40, GAME), 0);
}
TEST_CASE("rules walking: a jump")
{
    const int page[][2] = {{0, 64}, {5, 69}, {50, 114}, {100, 164}, {150, 214}};
    for (const auto& [acrobatics, height] : page)
        CHECK_LIKE(JumpHeight(acrobatics, GAME), height);
    CHECK_LIKE(JumpSpeed(64, 200), 160);
    CHECK_LIKE(JumpCost(Step::Journeyman, 1, GAME), 30);
    CHECK_LIKE(JumpCost(Step::Expert, 1, GAME), 15);
    CHECK_LIKE(JumpCost(Step::Master, 1, GAME), 15);
    CHECK_LIKE(JumpSteering(0, GAME), 0);
    CHECK_LIKE(JumpSteering(100, GAME), 0.3);
    CHECK_LIKE(JumpSteering(400, GAME), 1);
}
TEST_CASE("rules walking: who may jump")
{
    JumpWish wish;
    CHECK(LeapOf(wish, GAME) == Leap::Jump);
    for (bool JumpWish::*const hinders :
         {&JumpWish::rides, &JumpWish::tooHeavy, &JumpWish::inPowerBlow, &JumpWish::inDodge, &JumpWish::inBlow})
    {
        JumpWish hindered;
        hindered.*hinders = true;
        CHECK(LeapOf(hindered, GAME) == Leap::None);
        hindered.step = Step::Apprentice;
        CHECK(LeapOf(hindered, GAME) == (hinders == &JumpWish::inBlow ? Leap::Jump : Leap::None));
    }
    wish.blocks = true;
    wish.step = Step::Apprentice;
    CHECK(LeapOf(wish, GAME) == Leap::Jump);
    wish.step = Step::Journeyman;
    CHECK(LeapOf(wish, GAME) == Leap::Dodge);
    wish.blocks = false;
    wish.sinceGround = 0.05f;
    CHECK(LeapOf(wish, GAME) == Leap::Jump);
    wish.sinceGround = 0.051f;
    CHECK(LeapOf(wish, GAME) == Leap::None);
    wish.onWater = true;
    wish.acrobatics = 99;
    wish.step = Step::Master; // It goes by the skill now.
    CHECK(LeapOf(wish, GAME) == Leap::None);
    wish.acrobatics = 100;
    CHECK(LeapOf(wish, GAME) == Leap::Jump);
}
TEST_CASE("rules walking: a fall")
{
    CHECK_LIKE(FallDamage(0.19f, 0, GAME), 0);
    CHECK_LIKE(FallDamage(0.2f, 0, GAME), 20);
    CHECK_LIKE(FallDamage(0.5f, 0, GAME), 50);
    CHECK_LIKE(FallDamage(0.5f, 100, GAME), 49.6);
    CHECK_LIKE(FallDamage(1, 50, GAME), 99.6);
    const double page[][3] = {
        {480, 0.2, 20.026}, {500, 0.228, 22.842}, {700, 0.484, 48.372}, {1207, 1, 99.999}, {2100, 1.691, 169.071}};
    for (const auto& [units, seconds, damage] : page)
    {
        const float counts = FallSeconds(static_cast<float>(units), 515, GAME);
        CHECK_LIKE(counts, seconds);
        CHECK_LIKE(FallDamage(counts, 0, GAME), damage);
    }
    CHECK_LIKE(FallSeconds(349, 515, GAME), 0);
    CHECK(FallSeconds(350, 515, GAME) > 0);
    CHECK_LIKE(FallDamageOfRider(80, GAME), 0);
    CHECK_LIKE(FallDamage(1, 20000, GAME), 0); // Never below 0.
}
// From rest, 60 pictures a second. The game counts the picture in which he lands at some heights and not at others, and
// it shows health without the fraction: the damage lies between the two outcomes, or up to 1 above. [measured]
TEST_CASE("rules walking: falls that were measured")
{
    Settings tenTimes;
    tenTimes.walk.fallDamageTime = 800;
    const struct
    {
        int units, pictures, acrobatics;
        const Settings* settings;
        double without, with, measured;
    } falls[] = {
        {460, 10, 0, &GAME, 0, 0, 0},
        {470, 12, 0, &GAME, 20, 21.667, 20},
        {480, 12, 0, &GAME, 20, 21.667, 22},
        {500, 14, 0, &GAME, 23.333, 25, 25},
        {700, 29, 0, &GAME, 48.333, 50, 50},
        {700, 29, 0, &tenTimes, 483.333, 500, 501},
        {700, 29, 50, &tenTimes, 481.4, 498, 499},
        {700, 29, 100, &tenTimes, 479.467, 496, 497},
        {1000, 49, 100, &tenTimes, 810.133, 826.667, 811},
    };
    for (const auto& fall : falls)
    {
        const float seconds = static_cast<float>(fall.pictures) / 60;
        CHECK_LIKE(FallDamage(seconds, fall.acrobatics, *fall.settings), fall.without);
        CHECK_LIKE(FallDamage(seconds + 1.0f / 60, fall.acrobatics, *fall.settings), fall.with);
        CHECK(fall.measured >= fall.without - 0.001 && fall.measured <= fall.with + 1);
        CHECK(std::abs(FallSeconds(static_cast<float>(fall.units), 515, GAME) - seconds) < 1.0f / 60);
    }
}
TEST_CASE("rules walking: breath")
{
    CHECK_LIKE(BreathSeconds(0, GAME), 4);
    CHECK_LIKE(BreathSeconds(40, GAME), 16);
    CHECK_LIKE(BreathSeconds(100, GAME), 34);
    CHECK_LIKE(BreathSeconds(-100, GAME), 0);
    CHECK(!IsUnderWater(105, 120, GAME));
    CHECK(IsUnderWater(105.1f, 120, GAME));
    CHECK_LIKE(DrowningDamage(80, GAME), 16);
    CHECK(!MustSurface(3, 200, 100, GAME));
    CHECK(MustSurface(2.9f, 200, 100, GAME));
    CHECK(MustSurface(9, 200, 0, GAME));
    CHECK(!MustSurface(9, 0, 0, GAME));
    CHECK_LIKE(DrowningDamage(-80, GAME), 0);
}
