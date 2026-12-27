#include "House.h"

using namespace house;

namespace
{
std::string In(const State& state, Id holder)
{
    std::vector<Held> all;
    std::string error, text;
    CHECK(state.Inside(holder, all, error));
    for (const Held& one : all)
        text += (text.empty() ? "" : "; ") + Said(one);
    return text;
}
// Two loaves, and at the second time a cup.
Draw Lot()
{
    return [first = true](Id list, std::int32_t times, std::vector<Drawn>& out) mutable
    {
        CHECK_EQ(list, LIST);
        out.push_back({first ? LOAF : CUP, {times, {}}});
        first = false;
    };
}
Pile Of(std::int32_t count, float condition, Id owner = 0)
{
    Pile pile;
    pile.count = count;
    if (condition > 0)
        pile.marks.condition = condition;
    pile.marks.owner = owner;
    return pile;
}
constexpr Where HERE{ROOM, {1, 2, 3}, {}};
constexpr std::int64_t DAY = 24;
} // namespace

TEST_CASE("bags: the table of piles")
{
    const Player player({MainFile()});
    std::string error;
    const auto after = [&](Id what, const std::vector<Pile>& in)
    {
        State state(*player);
        for (const Pile& pile : in)
            CHECK(state.Add(PLAYER, what, pile, error));
        return In(state, PLAYER);
    };
    CHECK_EQ(after(SWORD, {Of(1, 80), Of(1, 80)}), "a00 x2 (0) + 2 condition 80");
    CHECK_EQ(after(SWORD, {Of(1, 80), Of(1, 79.5f)}), "a00 x2 (0) + 1 condition 80 + 1 condition 79.5");
    CHECK_EQ(after(SWORD, {Of(1, 80), Of(1, 80, SOMEBODY)}), "a00 x2 (0) + 2 condition 80");
    Pile charged = Of(1, 80);
    charged.marks.charge = 30.0f;
    CHECK_EQ(after(SWORD, {Of(1, 80), charged}), "a00 x2 (0) + 2 condition 80");
    CHECK_EQ(after(SWORD, {Of(1, 80, SOMEBODY), Of(1, 80)}), "a00 x2 (0) + 1 condition 80 of a30 0 0 + 1 condition 80");
    CHECK_EQ(after(LOAF, {Of(5, 0), Of(3, 0)}), "a01 x8 (8)");
    CHECK_EQ(after(LOAF, {Of(5, 0), Of(3, 0, SOMEBODY)}), "a01 x8 (5) + 3 of a30 0 0");
    // Not more in one pile than 16 bits hold.
    CHECK_EQ(after(LOAF, {Of(32760, 1), Of(8, 1)}), "a01 x32768 (0) + 32760 condition 1 + 8 condition 1");
}

TEST_CASE("bags: the example of ten in a chest")
{
    const Player player({MainFile()});
    State state(*player);
    std::string error;
    CHECK_EQ(In(state, A_CHEST), "a03 x10 (10)");
    CHECK(state.Give(A_CHEST, PLAYER, ARROW, 4, State::ANY, Whose::His, error));
    CHECK_EQ(In(state, A_CHEST), "a03 x6 (6)");
    CHECK(state.Add(A_CHEST, ARROW, Of(3, 0, SOMEBODY), error));
    CHECK_EQ(In(state, A_CHEST), "a03 x9 (6) + 3 of a30 0 0");
    CHECK_EQ(state.HowMany(A_CHEST, ARROW), 9);
    // The ordinary ones go first.
    CHECK(state.TakeAway(A_CHEST, ARROW, 7, State::ANY, error));
    CHECK_EQ(In(state, A_CHEST), "a03 x2 (0) + 2 of a30 0 0");
    CHECK(!state.TakeAway(A_CHEST, ARROW, 3, State::ANY, error));
    CHECK(!state.TakeAway(A_CHEST, ARROW, 1, 1, error));
    CHECK(!state.TakeAway(A_CHEST, CUP, 1, State::ANY, error));
    CHECK(state.TakeAway(A_CHEST, ARROW, 2, 0, error));
    CHECK_EQ(In(state, A_CHEST), "");
    // All back in: nothing is known of it any more.
    CHECK(state.Add(A_CHEST, ARROW, Of(10, 0), error));
    CHECK_EQ(state.Known(), std::size_t{1}); // Only his bag.
    CHECK(!state.Add(A_CUP, ARROW, Of(1, 0), error));
}

TEST_CASE("bags: whose it is when he takes it")
{
    const Player player({MainFile()});
    State state(*player);
    std::string error;
    // Out of the shop of somebody, a cup and what is in the chest; arrows never get a mark.
    CHECK(state.PickUp(SHOP_CUP, PLAYER, Whose::Another, error));
    CHECK_EQ(In(state, PLAYER), "a02 x1 (0) + 1 of a30 0 0");
    CHECK(state.Add(SHOP_CHEST, LOAF, Of(2, 0), error));
    CHECK(state.Give(SHOP_CHEST, PLAYER, LOAF, 1, State::ANY, Whose::Another, error));
    CHECK(state.Give(SHOP_CHEST, PLAYER, LOAF, 1, State::ANY, Whose::His, error));
    CHECK(state.Give(SHOP_CHEST, PLAYER, ARROW, 1, State::ANY, Whose::Another, error));
    CHECK_EQ(In(state, PLAYER), "a02 x1 (0) + 1 of a30 0 0; a01 x2 (1) + 1 of a30 0 0; a03 x1 (1)");
    // What he puts down there is his, and he may take it back.
    std::vector<Id> down;
    const Where there{SHOP, {1, 2, 3}, {}};
    CHECK(state.PutDown(PLAYER, LOAF, 1, State::ANY, there, down, error));
    Now loaf;
    REQUIRE(down.size() == 1 && state.Ask(down[0], loaf, error));
    CHECK(loaf.thing.owner.who == PLAYER_BASE && loaf.maker == Maker::PutDown && loaf.moved);
    CHECK(state.PickUp(down[0], PLAYER, Whose::Another, error));
    CHECK_EQ(In(state, PLAYER), "a02 x1 (0) + 1 of a30 0 0; a01 x2 (1) + 1 of a30 0 0; a03 x1 (1)");
}

TEST_CASE("bags: into the world and back")
{
    const Player player({MainFile()});
    State state(*player);
    std::string error;
    std::vector<Id> down;
    // A heap stays a heap, with one number.
    CHECK(state.PickUp(A_HEAP, PLAYER, Whose::His, error));
    CHECK_EQ(In(state, PLAYER), "a03 x20 (0) + 20"); // The first heap of a kind is a pile.
    CHECK(!state.PickUp(A_HEAP, PLAYER, Whose::His, error));
    CHECK(state.PutDown(PLAYER, ARROW, 15, State::ANY, HERE, down, error));
    Now heap;
    REQUIRE(down.size() == 1 && state.Ask(down[0], heap, error));
    CHECK(heap.thing.count == 15 && heap.thing.id == FIRST_MADE && heap.thing.place == HERE.place &&
          heap.from == PLAYER);
    CHECK(state.TakeAway(PLAYER, ARROW, 5, State::ANY, error) && state.Add(PLAYER, ARROW, Of(5, 0), error));
    // Special ones lie beside the ordinary ones, with all that they are but the quick key.
    Pile special = Of(2, 7);
    special.marks.quickKey = std::uint8_t{3};
    special.marks.size = 2.0f;
    special.marks.variables = {{1, 5}};
    CHECK(state.Add(PLAYER, ARROW, special, error));
    CHECK(state.PutDown(PLAYER, ARROW, 7, State::ANY, HERE, down, error));
    REQUIRE(down.size() == 2);
    CHECK(state.Ask(down[1], heap, error));
    CHECK(heap.thing.count == 2 && heap.thing.size == 2 && heap.marks.condition == 7.0f && !heap.marks.quickKey);
    CHECK(heap.variables == special.marks.variables);
    CHECK_EQ(In(state, PLAYER), "");

    // A thing that is always there keeps its number, in his bag and out of it.
    CHECK(state.PickUp(A_KEEPSAKE, PLAYER, Whose::His, error) && state.PickUp(A_CUP, PLAYER, Whose::His, error));
    CHECK_EQ(In(state, PLAYER), "a02 x2 (1) + 1 forms 0 0 926");
    CHECK(state.PutDown(PLAYER, CUP, 1, 0, {SHOP, {4, 5, 6}, {}}, down, error));
    REQUIRE(down.size() == 1);
    CHECK_EQ(down[0], A_KEEPSAKE);
    CHECK(state.Ask(A_KEEPSAKE, heap, error) && heap.room == SHOP && !heap.gone && heap.thing.place[0] == 4);
    CHECK(!state.PutDown(PLAYER, CUP, 1, 0, HERE, down, error));                     // There is no such pile any more,
    CHECK(!state.PutDown(PLAYER, CUP, 1, State::ANY, {0x999, {}, {}}, down, error)); // and no such room.
    CHECK_EQ(state.HowMany(PLAYER, CUP), 1);
}

TEST_CASE("bags: what comes from a list is drawn once")
{
    const Player player({MainFile()});
    State state(*player);
    std::string error;
    const Draw lot = Lot();
    CHECK_EQ(In(state, A_BARREL), "a01 x3 (3)");
    CHECK(state.ReadyOne(A_BARREL, lot, error));
    CHECK_EQ(In(state, A_BARREL), "a01 x5 (3) + 2 forms 0 a05 0");
    CHECK(state.ReadyOne(A_BARREL, lot, error));
    CHECK_EQ(In(state, A_BARREL), "a01 x5 (3) + 2 forms 0 a05 0");
    // Also when nothing is left of it.
    CHECK(state.Give(A_BARREL, PLAYER, LOAF, 5, State::ANY, Whose::His, error));
    CHECK(state.ReadyOne(A_BARREL, lot, error));
    CHECK_EQ(In(state, A_BARREL), "");
    CHECK_EQ(In(state, PLAYER), "a01 x5 (5)"); // In his bag nobody sees where they came from.
    // Nobody drew for a chest without lists, so nothing is known of it.
    CHECK(state.Ready(SHOP, lot, error));
    Now now;
    CHECK(state.Ask(SHOP_CHEST, now, error));
    CHECK_EQ(state.Known(), std::size_t{2});
}

TEST_CASE("days: 72 hours are not enough, 73 are")
{
    const Player player({MainFile()});
    for (const std::int64_t away : {72, 73})
        for (const bool save : {false, true})
        {
            State state(*player);
            std::string error;
            const Draw lot = Lot();
            std::vector<Id> down;
            const Id lent = 0xFF000800;
            const Where far{ROOM, {100, 0, 0}, {}};
            CHECK(state.ReadyOne(A_BARREL, lot, error));
            CHECK(state.PickUp(A_LOAF, PLAYER, Whose::His, error) && state.PickUp(A_CUP, PLAYER, Whose::His, error));
            CHECK(state.PutDown(PLAYER, CUP, 1, State::ANY, HERE, down, error) && down[0] == lent);
            CHECK(state.Push(lent, far, error) && state.Push(A_HEAP, far, error));
            CHECK(state.MoveTo(A_PLANT, far, error) && state.SetEmpty(A_PLANT, true, error));
            CHECK(state.SetOpen(A_DOOR, true, error) && state.Unlock(A_CHEST, error) && state.Unlock(A_BARREL, error));
            CHECK(state.TakeAway(A_CHEST, ARROW, 4, State::ANY, error));
            CHECK(state.TakeAway(A_BARREL, LOAF, 4, State::ANY, error));
            CHECK(state.Switch(SWITCHED, false, error) && state.SetVariable(SWITCHED, 1, 1, error));
            const Id called = state.Make(SWORD, What::Creature, HERE, Maker::Spell, PLAYER, error);
            const Id drawn = state.Make(SWORD, What::Creature, HERE, Maker::List, PLAYER, error);
            const Id placed = state.Make(SWORD, What::Object, HERE, Maker::Script, 0, error);

            state.Leave(ROOM, 10 * DAY + 14);
            bool back = false;
            // The same outcome for a room that he comes to and for one that he does not.
            if (save)
                CHECK(state.BeforeSave(10 * DAY + 14 + away, error));
            else
                CHECK(state.ComeBack(ROOM, 10 * DAY + 14 + away, back, error) && back == (away == 73));
            const bool set = away == 73;
            Now now;
            const auto ask = [&](Id id) -> const Now&
            {
                CHECK(state.Ask(id, now, error));
                return now;
            };
            CHECK_EQ(ask(A_LOAF).gone, !set); // Food comes back,
            CHECK(ask(A_CUP).gone);           // and nothing else.
            CHECK_EQ(ask(A_HEAP).pushed, !set);
            CHECK(ask(lent).thing.place[0] == 100 && ask(A_PLANT).thing.place[0] == 100);
            CHECK_EQ(ask(A_PLANT).empty, !set);
            CHECK(ask(A_DOOR).IsOpen() && !ask(A_CHEST).locked && ask(SWITCHED).thing.off);
            CHECK_EQ(ask(SWITCHED).variables.size(), std::size_t{1});
            CHECK_EQ(ask(A_BARREL).locked, set);
            CHECK_EQ(In(state, A_CHEST), "a03 x6 (6)");
            CHECK_EQ(In(state, A_BARREL), set ? "a01 x3 (3)" : "a01 x1 (0) + 1 forms 0 a05 0");
            CHECK(state.ReadyOne(A_BARREL, lot, error));
            CHECK_EQ(In(state, A_BARREL),
                     set ? "a01 x3 (3); a02 x2 (0) + 2 forms 0 a05 0" : "a01 x1 (0) + 1 forms 0 a05 0");
            CHECK(state.Ask(called, now, error) != set);
            CHECK(state.Ask(drawn, now, error) != set);
            CHECK(state.Ask(placed, now, error));
        }
}

TEST_CASE("days: a chest with a thing for a quest, an order of a script, and what a person dropped")
{
    const Player player({MainFile()});
    State state(*player);
    std::string error;
    bool back = false;
    const Draw lot = Lot();
    CHECK(state.ReadyOne(A_SAFE, lot, error));
    CHECK(state.TakeAway(A_SAFE, CUP, 1, State::ANY, error));
    CHECK_EQ(In(state, A_SAFE), "a04 x1 (1); a02 x3 (3); a01 x1 (0) + 1 forms 0 a05 0");
    const Id mine = state.Make(CUP, What::Object, HERE, Maker::PutDown, PLAYER, error);
    const Id letter = state.Make(LETTER, What::Object, HERE, Maker::PutDown, PLAYER, error);
    const Id dropped = state.Make(CUP, What::Object, HERE, Maker::Dropped, SOMEBODY, error);
    state.Leave(ROOM, 0);
    CHECK(state.ComeBack(ROOM, 100, back, error) && back);
    CHECK_EQ(In(state, A_SAFE), "a04 x1 (1); a02 x3 (3)"); // Only what came from lists is drawn anew.
    CHECK(state.ReadyOne(A_SAFE, lot, error));
    CHECK_EQ(In(state, A_SAFE), "a04 x1 (1); a02 x4 (3) + 1 forms 0 a05 0");
    Now now;
    CHECK(state.Ask(mine, now, error) && state.Ask(dropped, now, error));
    state.ForgetDropped(SOMEBODY);
    CHECK(!state.Ask(dropped, now, error));

    state.OrderSetBack(ROOM);
    CHECK(state.BeforeSave(100, error)); // He is there still.
    CHECK(state.Ask(mine, now, error));
    state.Leave(ROOM, 100);
    CHECK(state.ComeBack(ROOM, 100, back, error) && back);
    CHECK(!state.Ask(mine, now, error) && state.Ask(letter, now, error));
    CHECK(state.ComeBack(ROOM, 1000, back, error) && !back); // Once.
}
