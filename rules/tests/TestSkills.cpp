#include "Page.h"

#include "septim/rules/Skills.h"

using namespace septim::rules;

TEST_CASE("rules skills: practice")
{
    CHECK_LIKE(UsesNeeded(5, false, false, GAME), 2.894);
    CHECK_LIKE(UsesNeeded(25, true, true, GAME), 14.559);
    CHECK_LIKE(UsesNeeded(25, false, false, GAME), 32.354);
    CHECK_LIKE(UsesNeeded(50, true, true, GAME), 41.179);
    CHECK_LIKE(UsesNeeded(99, false, false, GAME), 254.956);
    CHECK_LIKE(UsesNeeded(0, false, false, GAME), 1);

    Practice practice{0, 0};
    CHECK(!Use(practice, 1, false, false, GAME)); // As many as needed is not more.
    CHECK(Use(practice, 0.5f, false, false, GAME));
    CHECK_EQ(practice.skill, 1);
    CHECK_LIKE(practice.uses, 0.5);
    practice = {5, 0};
    CHECK(Use(practice, 100, false, false, GAME)); // One step for one use, and the rest is kept.
    CHECK_EQ(practice.skill, 6);
    CHECK_LIKE(practice.uses, 100 - 2.8938);
    CHECK(Use(practice, 0, false, false, GAME));
    CHECK_EQ(practice.skill, 7);
    practice = {99, 254};
    CHECK(Use(practice, 1, false, false, GAME));
    practice.uses = 5;
    CHECK(!Use(practice, 1000, false, false, GAME));
    CHECK(practice.skill == 100 && practice.uses == 5);
}
TEST_CASE("rules skills: a trainer")
{
    CHECK_EQ(TrainingPrice(5, GAME), 50);
    CHECK_EQ(TrainingPrice(44, GAME), 440);
    CHECK_EQ(TrainingPrice(69, GAME), 690);
    Settings dearer;
    dearer.skills.training = 10.5f;
    CHECK_EQ(TrainingPrice(5, dearer), 52);
    CHECK(MayTrain(39, 40, 4, GAME));
    CHECK(!MayTrain(40, 40, 4, GAME));
    CHECK(!MayTrain(39, 40, 5, GAME));
}
TEST_CASE("rules skills: the counts for a level are kept in blocks")
{
    Rises rises;
    for (int i = 0; i < 9; ++i)
        Count(rises, 1, true, GAME);
    Count(rises, 2, false, GAME); // A step in another skill counts for its attribute, and not for the level.
    CHECK(!MayRise(rises));
    CHECK(TakeLevel(rises) == Rises::Counts{});
    Count(rises, 1, true, GAME); // The tenth still belongs to the block.
    CHECK(MayRise(rises));
    for (int i = 0; i < 12; ++i)
        Count(rises, 3, true, GAME);
    Rises::Counts first = TakeLevel(rises); // The oldest one.
    CHECK(first[1] == 10 && first[2] == 1 && first[3] == 0);
    CHECK(MayRise(rises));
    first = TakeLevel(rises);
    CHECK_EQ(first[3], 10u);
    CHECK(!MayRise(rises));
    CHECK_EQ(rises.mainSteps, 2u);
    CHECK_EQ(rises.blocks.back()[3], 2u);
    Count(rises, 99, true, GAME); // No such attribute.
    Count(rises, ATTRIBUTES, true, GAME);
    CHECK_EQ(rises.mainSteps, 4u);
}
TEST_CASE("rules skills: what a level gives")
{
    const int page[][2] = {{0, 1}, {1, 2}, {4, 2}, {5, 3}, {7, 3}, {8, 4}, {9, 4}, {10, 5}, {14, 5}};
    for (const auto& [steps, more] : page)
        CHECK_EQ(MoreFor(static_cast<unsigned>(steps), GAME), more);
    CHECK_EQ(AfterRise(94, 10, GAME), 99);
    CHECK_EQ(AfterRise(96, 10, GAME), 100);
    CHECK_LIKE(HealthOfLevel(0, 40, GAME), 4);
    CHECK_LIKE(HealthOfLevel(4, 45, GAME), 8);
    CHECK_LIKE(HealthOfLevel(4, 50, GAME), 9);
}
TEST_CASE("rules skills: the counts of the three specializations")
{
    const auto after = [](WayCounts counts)
    {
        TakeLevel(counts, GAME);
        return counts;
    };
    CHECK((after({10, 0, 0}) == WayCounts{7, 0, 0}));
    CHECK((after({4, 3, 3}) == WayCounts{1, 0, 1}));
    CHECK((after({0, 0, 10}) == WayCounts{0, 0, 8}));
    WayCounts counts{};
    CountWay(counts, ClassKind::Stealth);
    CountWay(counts, ClassKind::Stealth);
    CountWay(counts, ClassKind::Magic);
    CHECK((counts == WayCounts{0, 1, 2}));
    counts[0] = 255;
    CountWay(counts, ClassKind::Combat);
    CHECK_EQ(int(counts[0]), 255);
}
