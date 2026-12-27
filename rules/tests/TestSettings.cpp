#include "Page.h"

#include "septim/rules/Steps.h"

#include <limits>
#include <set>
#include <string>

using namespace septim::rules;

TEST_CASE("rules settings: a list with a name, a kind and the value of the page")
{
    std::size_t count = 0;
    const Setting* const all = AllSettings(count);
    CHECK_EQ(count, 272u);
    std::set<std::string> names;
    std::set<const float*> places;
    Settings settings;
    for (std::size_t i = 0; i < count; ++i)
    {
        names.insert(all[i].name);
        places.insert(&all[i].of(settings));
        CHECK_EQ(all[i].kind == Setting::Kind::WholeNumber, all[i].name[0] == 'i');
        CHECK_EQ(Get(GAME, all[i].name), all[i].of(settings));
    }
    CHECK_EQ(names.size(), count);
    CHECK_EQ(places.size(), count); // No two names for one number.
}
TEST_CASE("rules settings: those of the player's files are laid over them")
{
    Settings settings;
    CHECK(Set(settings, "fJumpHeightMax", 200));
    CHECK_EQ(settings.walk.highestJump, 200.0f);
    CHECK(Set(settings, "FJUMPheightmax", 210));
    CHECK_EQ(Get(settings, "fjumpHeightMax"), 210.0f);
    CHECK(Set(settings, "iTrainingSkills", 7.9f)); // A whole number.
    CHECK_EQ(settings.skills.trainings, 7.0f);
    CHECK(Set(settings, "iActorLuckSkillBase", -7.9f));
    CHECK_EQ(settings.steps.luckBase, -7.0f);
    CHECK(Set(settings, "iLevelUp10Mult", 9));
    CHECK_EQ(settings.skills.moreForSteps[9], 9.0f);
    CHECK(!Set(settings, "fJumpHeight", 1));
    CHECK(!Set(settings, "", 1));
    CHECK(!Set(settings, "fJumpHeightMax", std::nanf("")));
    CHECK(!Set(settings, "fJumpHeightMax", std::numeric_limits<float>::infinity()));
    CHECK_EQ(settings.walk.highestJump, 210.0f);
    CHECK_EQ(Get(settings, "nothing"), 0.0f);
}
TEST_CASE("rules steps: at each border")
{
    const Step steps[] = {Step::Novice, Step::Apprentice, Step::Journeyman, Step::Expert, Step::Master};
    for (int i = 0; i < 4; ++i)
    {
        CHECK(StepOf(25 * (i + 1) - 1, GAME) == steps[i]);
        CHECK(StepOf(25 * (i + 1), GAME) == steps[i + 1]);
    }
    CHECK(StepOf(-5, GAME) == Step::Novice);
    CHECK(StepOf(300, GAME) == Step::Master);
}
TEST_CASE("rules steps: luck")
{
    const int page[][3] = {{50, 50, 50}, {50, 100, 70}, {50, 0, 30}, {95, 80, 100}, {5, 30, 0}};
    for (const auto& [skill, luck, comes] : page)
        CHECK_LIKE(Lucky(skill, luck, GAME), comes);
    CHECK_LIKE(Lucky(8, 30, GAME), 0);
    CHECK_LIKE(Lucky(9, 30, GAME), 1);
    CHECK_LIKE(Lucky(87, 80, GAME), 99);
    CHECK_LIKE(Lucky(89, 80, GAME), 100);
    CHECK_LIKE(Lucky(50, 51, GAME), 50.4);
}
