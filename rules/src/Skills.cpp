#include "septim/rules/Skills.h"

#include "Sums.h"

namespace septim::rules
{
float UsesNeeded(int skill, bool ownSpecialization, bool mainSkill, const Settings& settings)
{
    const SkillSettings& s = settings.skills;
    const float needed = Out(Power(static_cast<float>(skill) * s.use, s.useCurve) * (ownSpecialization ? s.useOwn : 1) *
                             (mainSkill ? s.useMain : s.useOther));
    return needed > 0 ? needed : 1;
}
bool Use(Practice& practice, float use, bool ownSpecialization, bool mainSkill, const Settings& settings)
{
    if (static_cast<float>(practice.skill) >= settings.skills.most)
        return false;
    practice.uses = Out(practice.uses + Out(use));
    const float needed = UsesNeeded(practice.skill, ownSpecialization, mainSkill, settings);
    if (!(practice.uses > needed))
        return false;
    practice.uses -= needed;
    ++practice.skill;
    return true;
}
int TrainingPrice(int skillNow, const Settings& settings)
{
    return Whole(static_cast<float>(skillNow) * settings.skills.training);
}
bool MayTrain(int skillNow, int teaches, int taken, const Settings& settings)
{
    return static_cast<float>(taken) < settings.skills.trainings && skillNow < teaches;
}

void Count(Rises& rises, std::size_t attribute, bool mainSkill, const Settings& settings)
{
    if (rises.blocks.empty())
        rises.blocks.emplace_back();
    if (attribute < ATTRIBUTES)
        ++rises.blocks.back()[attribute];
    if (!mainSkill)
        return;
    ++rises.mainSteps;
    if (static_cast<float>(rises.mainSteps) >= settings.skills.stepsForLevel)
    {
        rises.blocks.emplace_back();
        rises.mainSteps = 0;
    }
}
bool MayRise(const Rises& rises) { return rises.blocks.size() > 1; }
Rises::Counts TakeLevel(Rises& rises)
{
    if (!MayRise(rises))
        return {};
    const Rises::Counts oldest = rises.blocks.front();
    rises.blocks.erase(rises.blocks.begin());
    return oldest;
}

void CountWay(WayCounts& counts, ClassKind way)
{
    std::uint8_t& one = counts[static_cast<std::size_t>(way)];
    one = one < 255 ? static_cast<std::uint8_t>(one + 1) : one;
}
void TakeLevel(WayCounts& counts, const Settings& settings)
{
    constexpr int TURNS = 4;
    const int times = Whole(Held(settings.skills.stepsForLevel, 0, 255 * TURNS)); // Then nothing is left.
    for (int i = 0; i < times; ++i)
        if (const auto turn = static_cast<std::size_t>(i % TURNS); turn < counts.size() && counts[turn] > 0)
            --counts[turn];
}

int MoreFor(std::uint32_t steps, const Settings& settings)
{
    const auto& more = settings.skills.moreForSteps;
    return steps == 0 ? 1 : Whole(more[std::min<std::size_t>(steps, more.size()) - 1]);
}
int AfterRise(int attribute, std::uint32_t steps, const Settings& settings)
{
    const float after = static_cast<float>(attribute) + static_cast<float>(MoreFor(steps, settings));
    return Whole(Held(after, 0, settings.skills.most));
}
float HealthOfLevel(float stored, int endurance, const Settings& settings)
{
    return Cut(stored + settings.skills.healthOfLevel * static_cast<float>(endurance));
}
} // namespace septim::rules
