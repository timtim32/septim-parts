#include "Page.h"

#include "septim/rules/Blows.h"
#include "septim/rules/Values.h"

using namespace septim::rules;

namespace
{
float Tired(float share) { return TiredFactor(share, 1, GAME); }
} // namespace

TEST_CASE("rules blows: what a weapon does")
{
    const float page[][8] = {{10, 50, 50, 50, 1, 1, 1, 4.75f},
                             {24, 100, 50, 100, 1, 1, 1, 25.5f},
                             {10, 5, 40, 40, 0.5f, 1, 1, 0.766f},
                             {10, 50, 50, 50, 1, 0.5f, 2.5f, 8.906f}};
    for (const auto& row : page)
    {
        WeaponUse use;
        use.damage = static_cast<int>(row[0]);
        use.skill = Lucky(static_cast<int>(row[1]), static_cast<int>(row[2]), GAME);
        use.strength = static_cast<int>(row[3]);
        use.tired = Tired(row[4]);
        use.condition = row[5];
        use.power = row[6];
        CHECK_LIKE(WeaponDamage(use, GAME), static_cast<double>(row[7]));
    }
    WeaponUse use;
    use.damage = 10;
    use.skill = 50.9f; // Cut.
    use.strength = 100;
    CHECK_LIKE(WeaponDamage(use, GAME), 5.9375);
    use.strength = 130; // Held.
    CHECK_LIKE(WeaponDamage(use, GAME), 5.9375);
    CHECK_LIKE(BowDamage(use, use, 0.5f, GAME), 5.9375);
    CHECK_LIKE(BowDamage(use, use, 2, GAME), 11.875);
    use.damage = -10;
    CHECK_LIKE(WeaponDamage(use, GAME), 0);
}
TEST_CASE("rules blows: power goes by the skill now")
{
    CHECK_LIKE(PowerOf(BlowKind::Normal, Step::Master, false, GAME), 1);
    CHECK_LIKE(PowerOf(BlowKind::Power, Step::Novice, false, GAME), 2.5);
    CHECK_LIKE(PowerOf(BlowKind::PowerStanding, Step::Novice, false, GAME), 2.5);
    CHECK_LIKE(PowerOf(BlowKind::PowerStanding, Step::Apprentice, false, GAME), 3);
    CHECK_LIKE(PowerOf(BlowKind::PowerStanding, Step::Apprentice, true, GAME), 1);
    Settings settings;
    settings.blows.powerSideways = 4;
    settings.blows.powerBack = 5;
    settings.blows.powerForward = 6;
    CHECK_LIKE(PowerOf(BlowKind::PowerSideways, Step::Apprentice, false, settings), 2.5);
    CHECK_LIKE(PowerOf(BlowKind::PowerSideways, Step::Journeyman, false, settings), 4);
    CHECK_LIKE(PowerOf(BlowKind::PowerBack, Step::Journeyman, false, settings), 2.5);
    CHECK_LIKE(PowerOf(BlowKind::PowerBack, Step::Expert, false, settings), 5);
    CHECK_LIKE(PowerOf(BlowKind::PowerForward, Step::Expert, false, settings), 2.5);
    CHECK_LIKE(PowerOf(BlowKind::PowerForward, Step::Master, false, settings), 6);
}
TEST_CASE("rules blows: bare hands")
{
    const double page[][5] = {
        {5, 40, 1, 1.21, 1.605}, {50, 50, 1, 3.625, 2.812}, {100, 100, 1, 11.5, 6.75}, {100, 100, 0.5, 8.875, 5.438}};
    for (const auto& [skill, strength, share, health, fatigue] : page)
    {
        const HandDamage did = HandsDamage(static_cast<float>(skill), static_cast<int>(strength),
                                           Tired(static_cast<float>(share)), 1, false, GAME);
        CHECK_LIKE(did.health, health);
        CHECK_LIKE(did.fatigue, fatigue);
    }
    CHECK_LIKE(HandsDamage(100, 300, 1, 1, false, GAME).health, 15); // At most 1.
    CHECK_LIKE(HandsDamage(100, 100, 1, 2.5f, false, GAME).health, 28.75);
    CHECK_LIKE(HandsDamage(100, 100, 1, 2.5f, false, GAME).fatigue, 16.875);
    CHECK_LIKE(HandsDamage(100, 100, 1, 1, true, GAME).fatigue, 0);
    CHECK_EQ(CreatureDamage(9, 0.75f), 6); // 6.75
    CHECK_EQ(CreatureDamage(8, 0.75f), 6);
}
TEST_CASE("rules blows: armour")
{
    CHECK_EQ(ArmourOf(1000, 5, 1, GAME), 3);
    CHECK_EQ(ArmourOf(1000, 50, 1, GAME), 6);
    CHECK_EQ(ArmourOf(825, 50, 0.5f, GAME), 3);
    CHECK_EQ(ArmourOf(1875, 100, 1, GAME), 18);
    CHECK_EQ(ArmourOf(899, 50, 0.5f, GAME), 3);  // 8 counts, 5.4, 5, 2.5.
    CHECK_EQ(ArmourOf(899, 50, 1, GAME), 5);     // And not 8.99 times 0.675.
    CHECK_EQ(ArmourOf(900, 50, 0.5f, GAME), 3);  // 9 counts, 6.075, 6, 3.
    CHECK_EQ(ArmourOf(900, 50, 0.51f, GAME), 4); // Up.
    CHECK_EQ(ArmourOf(100, 5, 1, GAME), 1);      // At least 1.
    CHECK_EQ(ArmourOf(100, 5, 0, GAME), 0);
    CHECK_LIKE(ArmourRating(60, 20, false, false, GAME), 80);
    CHECK_LIKE(ArmourRating(60, 30, false, false, GAME), 85);
    CHECK_LIKE(ArmourRating(60, 30, true, false, GAME), 30);
    CHECK_LIKE(ArmourRating(40, 0, false, true, GAME), 60);
}
// Tried in the game, with leather. [measured]
TEST_CASE("rules blows: a master of light armour")
{
    using Worn = std::array<bool, PIECES>;
    const Worn boots{0, 0, 0, 0, 1, 0}, more{0, 1, 0, 0, 1, 0}, none{}, helmet{1, 0, 0, 0, 0, 0},
        shield{0, 0, 0, 0, 0, 1};
    const auto rating =
        [&](Step step, const Worn& light, const Worn& heavy, float pieces, float magic, const Settings& s)
    { return ArmourRating(pieces, magic, false, IsLightMaster(step, light, heavy, s), s); };
    CHECK_LIKE(rating(Step::Expert, boots, none, 1, 0, GAME), 1);
    CHECK_LIKE(rating(Step::Master, boots, none, 2, 0, GAME), 3);
    CHECK_LIKE(rating(Step::Master, boots, none, 2, -10, GAME), -7);
    CHECK_LIKE(rating(Step::Expert, more, none, 6, 0, GAME), 6);
    CHECK_LIKE(rating(Step::Master, more, none, 8, 0, GAME), 12);
    CHECK_LIKE(rating(Step::Expert, more, helmet, 8, 0, GAME), 8);
    CHECK_LIKE(rating(Step::Master, more, helmet, 10, 0, GAME), 10);
    CHECK_LIKE(rating(Step::Master, more, shield, 10, 0, GAME), 10);
    CHECK_LIKE(rating(Step::Master, none, none, 0, 20, GAME), 20);
    Settings s;
    s.blows.lightMasterFrom = 10;
    CHECK_LIKE(rating(Step::Master, boots, none, 2, 0, s), 3);
    s.blows.lightMasterFrom = 11;
    CHECK_LIKE(rating(Step::Master, boots, none, 2, 0, s), 2);
    CHECK_LIKE(rating(Step::Master, more, none, 8, 0, s), 12);
}
TEST_CASE("rules blows: a block")
{
    CHECK_LIKE(BlockShare(20, 1, BlockWith::Shield, GAME), 0.2);
    CHECK_LIKE(BlockShare(50, 1, BlockWith::Weapon, GAME), 0.25);
    CHECK_LIKE(BlockShare(90, 1, BlockWith::Shield, GAME), 0.75);
    CHECK_LIKE(BlockShare(74, 1, BlockWith::Shield, GAME), 0.74);
    CHECK_LIKE(BlockShare(50, Tired(0.5f), BlockWith::Hands, GAME), 0.094);
    CHECK_LIKE(BlockCost(20, Step::Novice, 0.2f, GAME), 20.2);
    CHECK_LIKE(BlockCost(25, Step::Apprentice, 0.25f, GAME), 0);
}
TEST_CASE("rules blows: the order, by the cases of the page")
{
    const float page[][4] = {{10, 0, 0, 10}, {10, 40, 0, 6}, {10, 40, 0.5f, 3}, {30, 85, 0, 4.5f}};
    for (const auto& [damage, armour, blocks, comes] : page)
    {
        Strike strike;
        strike.damage = damage;
        Defence defence;
        defence.armour = armour;
        defence.blocks = blocks;
        const BlowOutcome out = Hit(strike, defence, GAME);
        CHECK(out.passed);
        CHECK_LIKE(out.damage, static_cast<double>(comes));
        CHECK_LIKE(out.beforeArmour, static_cast<double>(damage));
    }
}
TEST_CASE("rules blows: resistance to normal weapons")
{
    Strike strike;
    strike.damage = 10;
    strike.weaponDamage = 20;
    Defence defence;
    defence.resistsWeapons = 100;
    BlowOutcome out = Hit(strike, defence, GAME);
    CHECK(!out.passed && out.damage == 0 && out.weaponWear == 0);
    defence.resistsWeapons = 99;
    out = Hit(strike, defence, GAME);
    CHECK(out.passed);
    CHECK_LIKE(out.damage, 0.1);
    CHECK_LIKE(out.beforeArmour, 0.1);
    CHECK_LIKE(out.weaponWear, 1.2);
    defence.resistsWeapons = 100;
    strike.passesResistance = true;
    CHECK_LIKE(Hit(strike, defence, GAME).damage, 10);
    strike.passesResistance = false;
    strike.with = With::Hands;
    strike.step = Step::Apprentice;
    CHECK(!Hit(strike, defence, GAME).passed);
    strike.step = Step::Journeyman;
    CHECK_LIKE(Hit(strike, defence, GAME).damage, 10);
    CHECK_LIKE(Hit(strike, defence, GAME).weaponWear, 0);
    defence.resistsWeapons = -50; // Weak against them.
    strike.with = With::OneHanded;
    CHECK_LIKE(Hit(strike, defence, GAME).damage, 15);
}
TEST_CASE("rules blows: a sneak attack")
{
    const auto times = [](With with, Step step, bool creature = false)
    {
        Strike strike;
        strike.damage = 1;
        strike.with = with;
        strike.step = step;
        strike.byCreature = creature;
        strike.unseen = true;
        return Hit(strike, {}, GAME).damage;
    };
    CHECK_LIKE(times(With::OneHanded, Step::Novice), 4);
    CHECK_LIKE(times(With::OneHanded, Step::Apprentice), 6);
    CHECK_LIKE(times(With::Hands, Step::Novice), 4);
    CHECK_LIKE(times(With::Bow, Step::Novice), 2);
    CHECK_LIKE(times(With::Bow, Step::Apprentice), 3);
    CHECK_LIKE(times(With::TwoHanded, Step::Master), 1);
    CHECK_LIKE(times(With::Staff, Step::Master), 1);
    CHECK_LIKE(times(With::OneHanded, Step::Master, true), 1);
    // That of a master passes armour and block.
    Strike strike;
    strike.damage = 10;
    strike.unseen = true;
    strike.step = Step::Expert;
    Defence defence;
    defence.armour = 50;
    defence.blocks = 0.5f;
    CHECK_LIKE(Hit(strike, defence, GAME).damage, 15);
    strike.step = Step::Master;
    BlowOutcome out = Hit(strike, defence, GAME);
    CHECK_LIKE(out.damage, 60);
    CHECK(out.armourWear == 0 && out.blockWear == 0);
    strike.unseen = false;
    CHECK_LIKE(Hit(strike, defence, GAME).damage, 2.5);
}
TEST_CASE("rules blows: what is reflected, and what wears")
{
    Strike strike;
    strike.damage = 10;
    Defence defence;
    defence.reflects = 20;
    defence.armour = 50;
    BlowOutcome out = Hit(strike, defence, GAME);
    CHECK_LIKE(out.reflected, 2);
    CHECK_LIKE(out.damage, 4);
    CHECK_LIKE(out.armourWear, 36); // 8 × 0.5 × 9
    CHECK_LIKE(out.blockWear, 0);
    defence.blocks = 0.75f;
    out = Hit(strike, defence, GAME);
    CHECK_LIKE(out.damage, 1);
    CHECK_LIKE(out.blockWear, 3);
    CHECK_LIKE(out.armourWear, 27); // The fault: the better the block, the more it wears.
    defence.blockStep = Step::Apprentice;
    CHECK_LIKE(Hit(strike, defence, GAME).blockWear, 3);
    defence.blockStep = Step::Journeyman;
    CHECK_LIKE(Hit(strike, defence, GAME).blockWear, 0);
    strike.with = With::Bow;
    out = Hit(strike, defence, GAME);
    CHECK_LIKE(out.reflected, 0);
    CHECK_LIKE(out.damage, 1.25);
    strike.with = With::Hands;
    strike.fatigue = 8;
    out = Hit(strike, defence, GAME);
    CHECK_LIKE(out.damage, 1);
    CHECK_LIKE(out.fatigue, 0.8);
    CHECK_LIKE(out.armourWear, 0);
}
TEST_CASE("rules blows: no more than all is reflected, stopped or blocked")
{
    Strike strike;
    strike.damage = 10;
    Defence defence;
    defence.reflects = 150;
    CHECK_LIKE(Hit(strike, defence, GAME).reflected, 10);
    CHECK_LIKE(Hit(strike, defence, GAME).damage, 0);
    defence = {};
    defence.armour = 150;
    CHECK_LIKE(Hit(strike, defence, GAME).damage, 0);
    defence.armour = -50;
    CHECK_LIKE(Hit(strike, defence, GAME).damage, 10);
    defence = {};
    defence.blocks = 2;
    CHECK_LIKE(Hit(strike, defence, GAME).damage, 0);
    CHECK_LIKE(Hit(strike, defence, GAME).blockWear, 10);
    strike.damage = -10;
    CHECK_LIKE(Hit(strike, {}, GAME).beforeArmour, 0);
}
TEST_CASE("rules blows: difficulty")
{
    const double page[][2] = {{0, 1}, {0.5, 3.5}, {1, 6}, {-0.5, 0.286}, {-1, 0.167}};
    for (const auto& [slider, factor] : page)
        CHECK_LIKE(DifficultyFactor(static_cast<float>(slider), GAME), factor);
    CHECK_LIKE(DifficultyFactor(2, GAME), 6);
    CHECK_LIKE(DifficultyFactor(-2, GAME), 0.167);
    CHECK_LIKE(WithDifficulty(7, Hurt::Player, 0.5f, GAME), 24.5);
    CHECK_LIKE(WithDifficulty(7, Hurt::ByPlayer, 0.5f, GAME), 2);
    CHECK_LIKE(WithDifficulty(7, Hurt::Others, 0.5f, GAME), 7);
    CHECK_LIKE(WithDifficulty(7, Hurt::ByPlayer, -0.5f, GAME), 24.5);
}
TEST_CASE("rules blows: which piece wears")
{
    std::array<bool, PIECES> worn{{true, true, true, true, true, true}};
    const int borders[] = {0, 10, 35, 50, 60, 70, 100};
    for (int i = 0; i < 6; ++i)
    {
        CHECK(HitPiece(worn, borders[i], GAME) == static_cast<Piece>(i));
        CHECK(HitPiece(worn, borders[i + 1] - 1, GAME) == static_cast<Piece>(i));
    }
    worn = {{false, true, false, false, false, false}};
    CHECK(HitPiece(worn, 5, GAME) == Piece::Chest);
    CHECK(HitPiece(worn, 40, GAME) == Piece::Chest); // On past the shield and from the head again.
    CHECK(HitPiece(worn, 99, GAME) == Piece::Chest);
    CHECK(!HitPiece({}, 5, GAME));
    worn = {{false, true, false, true, false, false}};
    CHECK(HitPiece(worn, 40, GAME) == Piece::Hands); // From the legs to the next, not back.
    CHECK_LIKE(WearOfArmour(Step::Novice, false, GAME), 1.5);
    CHECK_LIKE(WearOfArmour(Step::Apprentice, false, GAME), 1);
    CHECK_LIKE(WearOfArmour(Step::Journeyman, false, GAME), 0.5);
    Settings s;
    s.blows.heavyWearNovice = 3;
    s.blows.heavyWearJourneyman = 0.25f;
    CHECK_LIKE(WearOfArmour(Step::Novice, true, s), 3);
    CHECK_LIKE(WearOfArmour(Step::Apprentice, true, s), 1);
    CHECK_LIKE(WearOfArmour(Step::Master, true, s), 0.25);
    CHECK_LIKE(WearOfArmour(Step::Novice, false, s), 1.5);
    CHECK(ShieldWearsAsPiece(true, Step::Apprentice));
    CHECK(!ShieldWearsAsPiece(true, Step::Journeyman));
    CHECK(!ShieldWearsAsPiece(false, Step::Novice));
}
TEST_CASE("rules blows: staggering")
{
    CHECK_LIKE(StaggerChance(10, 50, 1, GAME), 0.06);
    CHECK_LIKE(StaggerChance(30, 30, 1, GAME), 0.3);
    CHECK_LIKE(StaggerChance(0, 50, 1, GAME), 0);
    CHECK_LIKE(StaggerChance(20, 100, Tired(0.5f), GAME), 0.08);
    CHECK_LIKE(StaggerChance(10.9f, 50, 1, GAME), 0.06); // Cut.
    CHECK_LIKE(StaggerChance(11, 50, 1, GAME), 0.066);
    CHECK_LIKE(StaggerChance(10, 0, 1, GAME), 0.3);
    CHECK_LIKE(StaggerChance(0, 0, 1, GAME), 0);
    CHECK(Staggers(0, 0)); // Still 1 in 100.
    CHECK(!Staggers(0, 1));
    CHECK(Staggers(StaggerChance(10, 50, 1, GAME), 6)); // Not above it.
    CHECK(!Staggers(StaggerChance(10, 50, 1, GAME), 7));
    CHECK(!Staggers(0.298f, 30));
    CHECK_LIKE(StaggerChance(100, 50, 1, GAME), 0.3);

    CHECK(SpecialOf(true, BlowKind::Normal, Step::Journeyman, 0, GAME) == Special::None);
    CHECK(SpecialOf(true, BlowKind::Normal, Step::Expert, 4, GAME) == Special::ThrownDown);
    CHECK(SpecialOf(true, BlowKind::Normal, Step::Expert, 5, GAME) == Special::None);
    CHECK(SpecialOf(false, BlowKind::PowerBack, Step::Expert, 4, GAME) == Special::ThrownDown);
    CHECK(SpecialOf(false, BlowKind::PowerForward, Step::Expert, 4, GAME) == Special::None);
    CHECK(SpecialOf(false, BlowKind::PowerForward, Step::Master, 4, GAME) == Special::Stiff);
    CHECK(SpecialOf(true, BlowKind::Normal, Step::Master, 4, GAME) == Special::Stiff);
    CHECK(SpecialOf(true, BlowKind::Normal, Step::Master, 5, GAME) == Special::None);
    CHECK(SpecialOf(false, BlowKind::Normal, Step::Master, 0, GAME) == Special::None);
    // One number for both: it shows when a mod makes them differ.
    Settings mod;
    mod.blows.thrownDown = 10;
    CHECK(SpecialOf(true, BlowKind::Normal, Step::Master, 4, mod) == Special::Stiff);
    CHECK(SpecialOf(true, BlowKind::Normal, Step::Master, 5, mod) == Special::ThrownDown);
    CHECK(SpecialOf(true, BlowKind::Normal, Step::Master, 9, mod) == Special::ThrownDown);
    CHECK(SpecialOf(true, BlowKind::Normal, Step::Master, 10, mod) == Special::None);
}
TEST_CASE("rules blows: a push")
{
    CHECK_LIKE(Push(10, 50, 1, GAME), 90);
    CHECK_LIKE(Push(30, 30, 1, GAME), 266);
    CHECK_LIKE(Push(100, 50, 1, GAME), 512);
    CHECK_LIKE(Push(10, 50, Tired(0.5f), GAME), 70); // The fault: tired people are pushed less far.
    CHECK_LIKE(Push(10.9f, 50, 1, GAME), 90);        // Cut.
    CHECK_LIKE(Push(11, 50, 1, GAME), 96);
    CHECK_LIKE(Push(10, 100, 0.5f, GAME), 0); // Not toward the attacker.
}
TEST_CASE("rules blows: reach, effort and arrows")
{
    CHECK_LIKE(Reach(With::OneHanded, 1.2f, 1, GAME), 153.6);
    CHECK_LIKE(Reach(With::Hands, 1.2f, 1.1f, GAME), 84.48);
    CHECK_LIKE(Effort(With::OneHanded, 0, false, false, GAME), 7);
    CHECK_LIKE(Effort(With::OneHanded, 20, false, false, GAME), 9);
    CHECK_LIKE(Effort(With::TwoHanded, 48, false, false, GAME), 11.8);
    CHECK_LIKE(Effort(With::OneHanded, 20, true, false, GAME), 45);
    CHECK_LIKE(Effort(With::OneHanded, 20, true, true, GAME), 9);
    CHECK_LIKE(Effort(With::Hands, 20, false, false, GAME), 7);
    CHECK_LIKE(Effort(With::Staff, 20, false, false, GAME), 0);
    CHECK_LIKE(Effort(With::Bow, 20, true, false, GAME), 5);
    CHECK_LIKE(ArrowSpeed(1, 1, GAME), 1500);
    CHECK_LIKE(ArrowSpeed(1, 0.5f, GAME), 757.5);
    CHECK_LIKE(ArrowSpeed(1, 0, GAME), 15);
    CHECK_LIKE(ArrowGravity(5, 1, GAME), 0.29);
    CHECK_LIKE(ArrowGravity(50, 1, GAME), 0.2);
    CHECK_LIKE(ArrowGravity(100, 1, GAME), 0.1);
    CHECK_LIKE(ArrowGravity(50, 0.5f, GAME), 0.975);
    CHECK_LIKE(ArrowGravity(200, 1, GAME), 0);
    CHECK_LIKE(ArrowSpeed(2, 1, GAME), 3000);
    CHECK_LIKE(ArrowSpeed(1, 2, GAME), 1500);
    CHECK_LIKE(ArrowGravity(50, 2, GAME), 0.2);
}
