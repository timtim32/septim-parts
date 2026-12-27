#include "septim/rules/Steps.h"

#include "Sums.h"

namespace septim::rules
{
Step StepOf(int skill, const Settings& settings)
{
    const StepSettings& s = settings.steps;
    const float has = static_cast<float>(skill);
    return has >= s.master       ? Step::Master
           : has >= s.expert     ? Step::Expert
           : has >= s.journeyman ? Step::Journeyman
           : has >= s.apprentice ? Step::Apprentice
                                 : Step::Novice;
}
float Lucky(int skillNow, int luckNow, const Settings& settings)
{
    const StepSettings& s = settings.steps;
    return Held(static_cast<float>(skillNow) + s.luck * static_cast<float>(luckNow) + s.luckBase, 0, 100);
}
} // namespace septim::rules
