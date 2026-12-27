#include "House.h"

using namespace house;

TEST_CASE("rules: a lock that goes with his level")
{
    const Rules rules;
    const auto now = [&](int field, bool with, int his) {
        return LevelNow({static_cast<std::uint8_t>(field), 0, with}, his, rules);
    };
    CHECK_EQ(now(20, false, 10), 20);
    CHECK_EQ(now(20, true, 1), 21);
    CHECK_EQ(now(20, true, 10), 35);
    CHECK_EQ(now(7, true, 25), 44);
    CHECK_EQ(now(80, true, 20), 99);
    CHECK_EQ(now(100, false, 1), ONLY_WITH_KEY);
    CHECK_EQ(now(100, true, 1), 99);
}

TEST_CASE("rules: which pile takes a new one in")
{
    Marks eighty;
    eighty.condition = 80.0f;
    Marks other = eighty, stolen = eighty, charged = eighty, plain;
    other.condition = 79.5f;
    stolen.owner = SOMEBODY;
    charged.charge = 30.0f;
    CHECK(Joins(eighty, eighty));
    CHECK(!Joins(eighty, other));
    CHECK(Joins(eighty, stolen)); // What only the new one has is lost.
    CHECK(Joins(eighty, charged));
    CHECK(!Joins(charged, eighty)); // The other way round it is seen.
    CHECK(!Joins(stolen, eighty));
    CHECK(!Joins(stolen, stolen));
    CHECK(!Joins(eighty, plain));

    Marks scripted = eighty;
    scripted.variables = {{1, 2}};
    CHECK(!Joins(scripted, scripted));
    CHECK(Joins(eighty, scripted));
    // Each of the others counts when the pile has it.
    const auto both = [](const auto& set)
    {
        Marks with;
        set(with);
        return Joins(with, with) && !Joins(with, Marks());
    };
    CHECK(both([](Marks& m) { m.soul = std::uint8_t{3}; }));
    CHECK(both([](Marks& m) { m.uses = std::uint8_t{3}; }));
    CHECK(both([](Marks& m) { m.quickKey = std::uint8_t{3}; }));
    CHECK(both([](Marks& m) { m.time = 3.0f; }));
    CHECK(both([](Marks& m) { m.size = 3.0f; }));
    CHECK(both([](Marks& m) { m.poison = 3; }));
    CHECK(both([](Marks& m) { m.list = 3; }));
    CHECK(both([](Marks& m) { m.ownerRank = 3; }));
    CHECK(both([](Marks& m) { m.worn = true; }));
    CHECK(both([](Marks& m) { m.wornLeft = true; }));
    CHECK(both([](Marks& m) { m.fixed = true; }));
    CHECK(both([](Marks& m) { m.bySpell = true; }));
    // One that is always there stays alone.
    Marks itself = eighty;
    itself.thing = 0x900;
    CHECK(Joins(plain, eighty));  // A pile with nothing but a count takes in everything,
    CHECK(!Joins(plain, itself)); // but not this.
    CHECK(!Joins(itself, itself) && !Joins(eighty, itself) && !Joins(itself, eighty));
}

// The two tables of the page. A line: what he has as text, what he takes from the world, and what comes out.
TEST_CASE("rules: taken from the world, one piece or a heap")
{
    const auto pile = [](std::int32_t count, float condition = 0, Id owner = 0, float charge = 0)
    {
        Pile one;
        one.count = count;
        if (condition > 0)
            one.marks.condition = condition;
        if (charge > 0)
            one.marks.charge = charge;
        one.marks.owner = owner;
        return one;
    };
    struct Case
    {
        bool known; // He has a line for the kind.
        std::int32_t many;
        std::vector<Pile> has;
        Pile gets;
        std::vector<Pile> out; // The rest is ordinary.
    };
    const Id his = SOMEBODY;
    const std::vector<Case> table{
        {true, 1, {pile(1, 80)}, pile(1, 80), {pile(2, 80)}},
        {true, 1, {pile(1, 80)}, pile(1, 79.5f), {pile(1, 80), pile(1, 79.5f)}},
        {true, 1, {pile(1, 80)}, pile(1, 80, his), {pile(2, 80)}},
        {true, 1, {pile(1, 80)}, pile(1, 80, 0, 30), {pile(2, 80)}},
        {true, 1, {pile(1, 80, his)}, pile(1, 80), {pile(1, 80, his), pile(1, 80)}},
        {true, 1, {pile(1, 80, his)}, pile(1, 80, his), {pile(1, 80, his), pile(1, 80, his)}},
        {true, 1, {}, pile(1, 0, his), {pile(1, 0, his)}},
        {true, 1, {pile(1, 0, his)}, pile(1), {pile(1, 0, his)}},
        // Heaps.
        {false, 0, {}, pile(5), {pile(5)}},
        {true, 5, {pile(5)}, pile(3, 0, his), {pile(8)}},
        {true, 5, {pile(5)}, pile(3), {pile(8)}},
        {true, 2, {pile(2)}, pile(1, 80), {pile(3)}},
        {true, 5, {}, pile(3), {}},
        {true, 5, {}, pile(3, 0, his), {pile(1, 0, his)}},
        {true, 1, {pile(1, 80)}, pile(2), {pile(1, 80)}},
        {false, 0, {}, pile(1), {}},
    };
    for (const Case& one : table)
    {
        std::vector<Pile> piles = one.has;
        Lay(piles, one.known, one.gets, Source::World);
        const auto text = [&](const std::vector<Pile>& all) {
            return Said(Held{SWORD, one.many + one.gets.count, 0, all});
        };
        CHECK_EQ(text(piles), text(one.out));
    }
    // From a chest none of them is lost.
    std::vector<Pile> piles;
    Lay(piles, true, pile(3, 0, his), Source::Bag);
    CHECK(piles.size() == 1 && piles[0].count == 3);
    Lay(piles, true, pile(3), Source::Bag);
    CHECK(piles.size() == 1 && piles[0].count == 3);
}

TEST_CASE("rules: how many")
{
    CHECK_EQ(HowMany(10, -4, 0), 6);
    CHECK_EQ(HowMany(20, -4, 0), 16);
    CHECK_EQ(HowMany(20, -10, 0), 10);
    CHECK_EQ(HowMany(5, -10, 0), 0);
    CHECK_EQ(HowMany(std::nullopt, 3, 0), 3);
    CHECK_EQ(HowMany(std::nullopt, 0, 0), 1); // A fault that stays.
    CHECK_EQ(HowMany(0, 0, 0), 0);
    CHECK_EQ(HowMany(0, -1, 3), 3); // Those in piles stay.
    CHECK_EQ(HowMany(INT32_MAX, 5, 0), INT32_MAX);
}

TEST_CASE("rules: whole hours")
{
    const Rules rules;
    const auto hours = [](std::int64_t day, int hour, int minute)
    { return WholeHours(day, static_cast<float>(hour) + static_cast<float>(minute) / 60); };
    CHECK(!IsDue(hours(10, 14, 50), hours(13, 14, 5), rules));
    CHECK(!IsDue(hours(10, 14, 5), hours(13, 14, 55), rules));
    CHECK(IsDue(hours(10, 14, 50), hours(13, 15, 5), rules));
    CHECK(IsDue(hours(10, 23, 59), hours(14, 0, 1), rules));
    CHECK(!IsDue(hours(10, 0, 0), hours(9, 0, 0), rules)); // The clock went back.
}

TEST_CASE("rules: from the settings of the data files")
{
    const auto one = [](std::uint32_t id, const std::string& name, const Bytes& value) {
        return Record("GMST", id, Join({Field("EDID", name), Field("DATA", value)}));
    };
    const Player with({{G, 0,
                        Join({HeadOf(0), Top("GMST", {one(0x900, "iHoursToRespawnCell", Numbers(5u)),
                                                      one(0x901, "fLeveledLockMult", Numbers(2.0f))})})}});
    REQUIRE(with.Good());
    CHECK(RulesOf(*with).hoursAway == 5 && RulesOf(*with).lockTimes == 2);
    const Player without({{G, 0, HeadOf(0)}});
    CHECK(RulesOf(*without).hoursAway == 72 && RulesOf(*without).lockTimes == 1.5f);
}
