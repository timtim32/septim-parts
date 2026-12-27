// The layers of a value, the three pools and how they come back, and being tired.
#ifndef SEPTIM_RULES_VALUES_H
#define SEPTIM_RULES_VALUES_H

#include "septim/rules/Steps.h"

namespace septim::rules
{
// ---- Layers ----

// An attribute, a skill, a pool, the load or anything else that somebody has. For the load, `base` is what he carries.
struct Layers
{
    float base = 0;
    float magic = 0;   // Effects that end, and worn things.
    float scripts = 0; // What a script added and took.
    float wounds = 0;  // What blows, spells and effort took: never above 0.
};
// Can be below 0 and above 100. Each rule says whether it holds it.
float Now(const Layers& value);
// As a whole number. For the player the sum is cut; for anybody else it is cut before magic is added, and again after.
int WholeNow(const Layers& value, bool player);

struct WoundCase
{
    bool pool = false;    // Health, magicka or fatigue.
    bool farAway = false; // From the player: then only the pools take wounds.
    bool godMode = false; // The player with that switched on: his pools do not go down.
};
// `change` below 0 wounds, above 0 heals, at most to the full value.
void Wound(Layers& value, float change, const WoundCase& on);
// Effort, such as running: never takes the value below 0, but leaves it there when it is.
void Spend(Layers& value, float cost);

// ---- The pools of the player ----

// From the attributes now, whenever it is asked. `stored` grows with levels: see HealthOfLevel.
float PlayerHealth(float endurance, float stored, const Settings& settings);
// `multiplier` is a value of its own, from races and birth signs. 0 counts as 10.
float PlayerMagicka(float intelligence, float multiplier, const Settings& settings);
// Of anybody.
float MostFatigue(float strength, float willpower, float agility, float endurance);

// ---- Others, when their numbers go by their level ----
// `level` is his own, from 1. The sums go by one less.

enum class ClassKind : unsigned char
{
    Combat,
    Magic,
    Stealth,
};
int HealthByLevel(int strength, int endurance, int level, bool enduranceIsMain, ClassKind kind,
                  const Settings& settings);
int MagickaByLevel(int intelligence, const Settings& settings);

struct AttributeCase
{
    int ofRace = 40; // And sex.
    int level = 1;
    bool first = false, second = false;  // Whether it is one of the two of the class.
    int mainSkills = 0, otherSkills = 0; // How many of the skills under it are main skills of the class, or not.
};
// All but personality. Rounded to the nearest, and a half to the even number. So are the skills.
int AttributeByLevel(const AttributeCase& of, const Settings& settings);
int SkillByLevel(int level, bool mainSkill, bool ownSpecialization, int ofRace, const Settings& settings);

// ---- Getting it back, a second ----

float FatigueBack(int endurance, const Settings& settings);
// Nothing while he casts, or with the value "stunted" above 0.
float MagickaBack(int willpower, float mostMagicka, bool casts, bool stunted, const Settings& settings);

enum class Passing : unsigned char
{
    Rest, // Sleeping and waiting.
    Journey,
};
struct Restored
{
    bool allHealth = false;
    float seconds = 0; // Of magicka and fatigue.
};
// After so many hours. Everybody near the player gets the same.
Restored AfterHours(Passing how, float hours, const Settings& settings);

// Fatigue a second. FatigueBack goes on meanwhile. The step is that of the base skill, `load` the share of what he may
// carry.
float RunningCost(Step athletics, float load, const Settings& settings);
// For the player, who holds a bow drawn.
float DrawnBowCost(Step marksman, const Settings& settings);

// ---- Being tired ----

// 1 when rested, 0.5 with nothing left, and above 1 with more than the base.
float TiredFactor(float fatigue, float base, const Settings& settings);

} // namespace septim::rules

#endif
