// What a blow does: the damage of weapons and hands, armour, the block, the order in which they count, and staggering.
// Dice come from outside. "Tired" is the factor of TiredFactor for who does it. Skills named lucky went through Lucky.
#ifndef SEPTIM_RULES_BLOWS_H
#define SEPTIM_RULES_BLOWS_H

#include "septim/rules/Steps.h"

#include <array>
#include <optional>

namespace septim::rules
{
enum class With : unsigned char
{
    Hands,
    OneHanded,
    TwoHanded,
    Bow, // And its arrow.
    Staff,
};
enum class BlowKind : unsigned char
{
    Normal,
    Power, // Any other than these:
    PowerStanding,
    PowerSideways,
    PowerBack,
    PowerForward,
};

// ---- Damage ----

// The step is that of the skill now, not of its base.
float PowerOf(BlowKind kind, Step now, bool sneaks, const Settings& settings);

struct WeaponUse
{
    int damage = 0;      // As the file has it.
    float skill = 0;     // Lucky.
    int strength = 50;   // Agility for a bow and its arrow. Held at 100.
    float condition = 1; // 0 to 1, and to 1.25 after an expert. 1 for an arrow.
    float tired = 1;     // 1 for the number that the player sees among his things.
    float power = 1;
};
// What magic adds comes after this.
float WeaponDamage(const WeaponUse& use, const Settings& settings);
// `draw`: how far the bow is drawn, 0 to 1.
float BowDamage(const WeaponUse& bow, const WeaponUse& arrow, float draw, const Settings& settings);

struct HandDamage
{
    float health = 0, fatigue = 0;
};
HandDamage HandsDamage(float lucky, int strength, float tired, float power, bool otherLiesStunned,
                       const Settings& settings);
// Of a creature without a weapon.
int CreatureDamage(int damage, float tired);

// ---- Armour and block ----

// `number`: as the file has it, a hundred times what counts.
int ArmourOf(int number, float lucky, float condition, const Settings& settings);
// `pieces`: the sum of those. A creature has only what magic gives it. `lightMaster`: see IsLightMaster. Magic can take
// it below 0.
float ArmourRating(float pieces, float magic, bool creature, bool lightMaster, const Settings& settings);

enum class BlockWith : unsigned char
{
    Shield,
    Weapon,
    Hands, // Stop only bare hands.
};
// The share that is stopped. Only of what comes from the front.
float BlockShare(float lucky, float tired, BlockWith with, const Settings& settings);
// In fatigue.
float BlockCost(int block, Step step, float share, const Settings& settings);

// ---- The order ----

struct Strike
{
    float damage = 0;  // From the above, on health.
    float fatigue = 0; // Of bare hands.
    With with = With::OneHanded;
    int weaponDamage = 0;          // As the file has it, for its wear.
    bool passesResistance = false; // A weapon with magic in it, or with the flag for that.
    bool byCreature = false;
    bool unseen = false;      // He sneaks, and is not seen.
    Step step = Step::Novice; // Of the base skill with this weapon.
};
struct Defence
{
    float resistsWeapons = 0; // To normal ones, in percent.
    float reflects = 0;       // Damage, in percent.
    float armour = 0;         // From ArmourRating.
    float blocks = 0;         // The share from BlockShare. 0 without a block.
    Step blockStep = Step::Novice;
};
struct BlowOutcome
{
    bool passed = false; // False when resistance stopped all of it. Then all else is 0.
    float damage = 0;    // Off the health. FromDifficulty comes after this.
    float fatigue = 0;   // Off the fatigue.
    // After the sneak attack and the resistance, before armour: it decides about staggering and pushing.
    float beforeArmour = 0;
    float reflected = 0;  // Off the health of the attacker.
    float weaponWear = 0; // Off the condition of the weapon of the attacker.
    float armourWear = 0; // Off that of one piece of armour, see HitPiece. Before WearOfArmour.
    float blockWear = 0;  // Off that of the shield or the weapon that blocked.
};
BlowOutcome Hit(const Strike& strike, const Defence& defence, const Settings& settings);

// `slider` from -1 to 1. Damage to the player is times this, and damage by the player to others is divided by it. Not
// between others, and not when nobody did it.
float DifficultyFactor(float slider, const Settings& settings);
enum class Hurt : unsigned char
{
    Others, // Neither is the player.
    Player,
    ByPlayer,
};
float WithDifficulty(float damage, Hurt who, float slider, const Settings& settings);

enum class Piece : unsigned char
{
    Head,
    Chest,
    Legs,
    Hands,
    Feet,
    Shield,
};
constexpr std::size_t PIECES = 6;
// Which piece wears. `worn`: what there is, in the order of Piece. `dice`: 0 to 99. Nothing when nothing is worn.
std::optional<Piece> HitPiece(const std::array<bool, PIECES>& worn, int dice, const Settings& settings);
// Whether his armour counts for more: a master in light armour, nothing heavy on him, the shield included, and enough
// of his body covered. That is by the numbers of HitPiece, and not by what the pieces are worth: any one piece is
// enough.
bool IsLightMaster(Step lightArmour, const std::array<bool, PIECES>& light, const std::array<bool, PIECES>& heavy,
                   const Settings& settings);
// How fast armour wears for him who wears it, by his skill in that kind.
float WearOfArmour(Step step, bool heavy, const Settings& settings);
// A fault of the old game that stays: when the shield is the piece, it goes by the one who strikes. It wears only when
// he is blocking and below journeyman, which is nearly never. What BlowOutcome::blockWear takes is not touched by this.
bool ShieldWearsAsPiece(bool attackerBlocks, Step attackerBlock);

// ---- Staggering and pushing ----
// `damage` is BlowOutcome::beforeArmour. Agility is lucky, and that of who is hit, as is `tired`.

float StaggerChance(float damage, float agility, float tired, const Settings& settings);
// `dice`: 0 to 99. With a chance of 0 it still happens at 0. When bare hands take his fatigue to 0 he always does.
bool Staggers(float chance, int dice);

enum class Special : unsigned char
{
    None,
    ThrownDown,
    Stiff,
};
// What an arrow or a power blow of an expert or a master can do. `step` is that of his base skill. `dice`: 0 to 99, one
// for both: stiff goes first, so with the numbers of the game a master's arrow never throws anybody down. It does
// nothing to who has a base speed of 0.
Special SpecialOf(bool arrow, BlowKind kind, Step step, int dice, const Settings& settings);

// Units a second, away from the attacker, for Settings::blows.pushTime. Not when he staggered or blocked. A fault of
// the old game that stays: tired people are pushed less far.
float Push(float damage, float agility, float tired, const Settings& settings);

// ---- Reach, effort and arrows ----

// `reach`: of the weapon, not asked for bare hands. `size`: of the attacker.
float Reach(With with, float reach, float size, const Settings& settings);
// In fatigue. For a bow this is the shot.
float Effort(With with, float weight, bool powerBlow, bool creature, const Settings& settings);
float ArrowSpeed(float speed, float draw, const Settings& settings);
// As a share of the gravity.
float ArrowGravity(float luckyMarksman, float draw, const Settings& settings);

} // namespace septim::rules

#endif
