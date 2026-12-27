// How a skill grows with use, what a trainer asks, and how the player rises a level.
#ifndef SEPTIM_RULES_SKILLS_H
#define SEPTIM_RULES_SKILLS_H

#include "septim/rules/Steps.h"

#include <array>
#include <cstdint>
#include <vector>

namespace septim::rules
{
// ---- Practice ----

// The skill rises when the sum of its uses is more than this.
float UsesNeeded(int skill, bool ownSpecialization, bool mainSkill, const Settings& settings);

struct Practice
{
    int skill = 5; // Base.
    float uses = 0;
};
// One use, with the number from the record of the skill. True when the skill rose: by one, whatever is left over, which
// is kept.
bool Use(Practice& practice, float use, bool ownSpecialization, bool mainSkill, const Settings& settings);

int TrainingPrice(int skillNow, const Settings& settings);
// `taken`: steps from trainers since the last new level. `teaches`: up to where this trainer does.
bool MayTrain(int skillNow, int teaches, int taken, const Settings& settings);

// ---- Levels ----

constexpr std::size_t ATTRIBUTES = 8;

// What the steps of all skills did for the attributes since the levels that were taken. It has to be saved.
struct Rises
{
    using Counts = std::array<std::uint32_t, ATTRIBUTES>;
    // The oldest first. The last one is still open, all others are closed and each is good for one level.
    std::vector<Counts> blocks{Counts{}};
    std::uint32_t mainSteps = 0; // In the open one.
};
// A skill rose by one, by use, a book or a trainer. `attribute`: the one of that skill.
void Count(Rises& rises, std::size_t attribute, bool mainSkill, const Settings& settings);
// Then he may rise when he sleeps.
bool MayRise(const Rises& rises);
// Takes the oldest block for one level. All zeros when he may not.
Rises::Counts TakeLevel(Rises& rises);

// How much an attribute that he chooses gets, and what it becomes.
int MoreFor(std::uint32_t steps, const Settings& settings);
int AfterRise(int attribute, std::uint32_t steps, const Settings& settings);
// The stored part of his health after a level, with the base endurance after the rise.
float HealthOfLevel(float stored, int endurance, const Settings& settings);

} // namespace septim::rules

#endif
