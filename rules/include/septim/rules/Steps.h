// The five steps of a skill, and luck.
#ifndef SEPTIM_RULES_STEPS_H
#define SEPTIM_RULES_STEPS_H

#include "septim/rules/Settings.h"

namespace septim::rules
{
enum class Step : unsigned char
{
    Novice,
    Apprentice,
    Journeyman,
    Expert,
    Master,
};

// Steps go by the base of the skill, so magic lifts nobody. Where a rule goes by the skill now, it says so.
Step StepOf(int skill, const Settings& settings);

// The skill that a sum uses: luck moves it by -20 to 20, and it is held at 0 to 100. Below, "lucky" means this one.
float Lucky(int skillNow, int luckNow, const Settings& settings);
} // namespace septim::rules

#endif
