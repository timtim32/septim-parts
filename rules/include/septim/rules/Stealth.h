// Locks, pockets and being seen. Dice come from outside: the same number gives the same outcome.
#ifndef SEPTIM_RULES_STEALTH_H
#define SEPTIM_RULES_STEALTH_H

#include "septim/rules/Steps.h"

namespace septim::rules
{
// ---- Locks ----

// How many of the five tumblers have to be set, by the number of the lock.
int Tumblers(int lock, const Settings& settings);
bool NeedsKey(int lock, const Settings& settings);
// The button that tries by itself, in percent. `security` is the skill now, and is held at 0 to 100 here.
float LockChance(int security, int tumblersOpen, const Settings& settings);
// `dice`: 0 to 9999, hundredths of a percent. When it does not open, the pick breaks.
bool LockOpens(float chance, int dice);

// ---- Pockets ----

// In percent. Both skills are lucky.
int PocketChance(float sneakOfThief, float sneakOfVictim, float value, const Settings& settings);
// `dice`: 0 to 99.
bool PocketPicked(int chance, int dice);

// ---- Being seen ----

struct Look
{
    // Who looks.
    float watcherSneak = 0; // Lucky. It is cut here, like the other one.
    float watcherBlind = 0; // 0 to 100.
    bool watcherSleeps = false, watcherHasNightEye = false;
    // Whether the watcher is in deep water. A fault of the old game that stays: the one who hides was meant. So diving
    // does not help, and a watcher under water sees and hears hardly anything.
    bool watcherInDeepWater = false;

    // Who is looked at.
    float sneak = 0;          // Lucky.
    Step step = Step::Novice; // Of his base sneak.
    float light = 0;          // On him, 0 to 100.
    float boots = 0;          // Their weight.
    float chameleon = 0;      // In percent.
    bool invisible = false;
    bool moves = false, runs = false, sneaks = false, fights = false;
    bool attacks = false; // Just now.
    // The weight of what he has stolen in the last StealthSettings::theftLasts seconds. It can give away an invisible
    // one.
    float stole = 0;

    float distance = 0;
    bool freeSight = true; // Nothing stands between them.
    bool outside = false;
    bool fightEachOther = false;
};
// Above 0 he is seen, and the higher the clearer. From beyond the reach only who attacks is seen, and there the skill
// of the watcher counts against the watcher.
int Seen(const Look& look, const Settings& settings);

} // namespace septim::rules

#endif
