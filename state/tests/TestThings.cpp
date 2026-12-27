#include "House.h"

using namespace house;

namespace
{
Now Ask(const State& state, Id thing)
{
    Now now;
    std::string error;
    CHECK(state.Ask(thing, now, error));
    CHECK_EQ(error, "");
    return now;
}
bool Has(const State& state, Id room, Id thing)
{
    std::vector<Now> all;
    std::string error;
    CHECK(state.InRoom(room, all, error));
    return std::count_if(all.begin(), all.end(), [&](const Now& now) { return now.thing.id == thing; }) == 1;
}
const Where THERE{ROOM, {50, 60, 70}, {0, 0, 1}};
} // namespace

TEST_CASE("things: nothing is known, so all is as at the start")
{
    const Player player({MainFile()});
    const State state(*player);
    CHECK_EQ(state.Known(), std::size_t{0});
    for (const Id room : {ROOM, SHOP})
    {
        std::vector<Thing> start;
        std::vector<Now> all;
        std::string error;
        REQUIRE(player.ReadRoom(room, start, error));
        REQUIRE(state.InRoom(room, all, error));
        REQUIRE(all.size() == start.size());
        for (std::size_t i = 0; i < all.size(); ++i)
        {
            Now now;
            now.thing = start[i];
            now.room = room;
            now.locked = now.thing.lock.has_value();
            if (now.thing.id == A_DOOR) // From the other side.
            {
                now.locked = true;
                now.thing.lock = septim::state::Lock{60, 0, false};
                now.thing.owner.who = SOMEBODY;
            }
            CHECK_EQ(Said(all[i]), Said(now));
            CHECK_EQ(Said(Ask(state, now.thing.id)), Said(now));
        }
    }
    Now now;
    std::string error;
    for (const Id none : {0u, 0x999u, ROOM, FIRST_MADE, 0x05000920u})
    {
        CHECK(!state.Ask(none, now, error));
        CHECK(!error.empty());
    }
}

TEST_CASE("things: moved, pushed, and gone")
{
    const Player player({MainFile()});
    State state(*player);
    std::string error;
    CHECK(state.Push(A_CUP, THERE, error));
    Now cup = Ask(state, A_CUP);
    CHECK(cup.pushed && !cup.moved && cup.thing.place == THERE.place && cup.thing.turn == THERE.turn);
    // Back to where it was: nothing is known any more.
    CHECK(state.Push(A_CUP, {ROOM, {1, 0, 0}, {}}, error));
    CHECK_EQ(state.Known(), std::size_t{0});

    CHECK(state.MoveTo(A_CUP, {SHOP, {5, 5, 5}, {}}, error));
    CHECK(Ask(state, A_CUP).room == SHOP && Has(state, SHOP, A_CUP) && !Has(state, ROOM, A_CUP));
    CHECK(state.Push(A_CUP, {SHOP, {6, 5, 5}, {}}, error));
    cup = Ask(state, A_CUP);
    CHECK(cup.moved && !cup.pushed && cup.thing.place[0] == 6);

    CHECK(state.Remove(A_CUP, error));
    CHECK(Ask(state, A_CUP).gone && !Ask(state, A_CUP).There() && !Has(state, SHOP, A_CUP) && !Has(state, ROOM, A_CUP));
    CHECK(!state.Push(A_CUP, {0x999, {}, {}}, error));
    CHECK(!state.Push(0x999, THERE, error));
    CHECK(!state.MoveTo(A_CUP, {ROOM, {NAN, 0, 0}, {}}, error));
    CHECK_EQ(state.Known(), std::size_t{1});
}

TEST_CASE("things: on and off, up and down a row of parents")
{
    const Player player({MainFile()});
    State state(*player);
    std::string error;
    const auto off = [&]
    {
        std::string all;
        for (const Id id : {SWITCHED, CHILD, AGAINST, GRANDCHILD})
            all += Ask(state, id).thing.off ? '0' : '1';
        return all;
    };
    CHECK_EQ(off(), "1100");
    CHECK(state.Switch(SWITCHED, false, error));
    CHECK_EQ(off(), "0011");
    // One that follows another cannot be switched, by nobody.
    for (const Id id : {CHILD, AGAINST, GRANDCHILD})
        CHECK(!state.Switch(id, true, error));
    CHECK_EQ(off(), "0011");
    CHECK_EQ(state.Known(), std::size_t{1});
    CHECK(state.Switch(SWITCHED, true, error));
    CHECK_EQ(off(), "1100");
    CHECK_EQ(state.Known(), std::size_t{0});
    // Off is not gone: it is in the room still.
    CHECK(state.Switch(SWITCHED, false, error));
    CHECK(Has(state, ROOM, SWITCHED));
}

TEST_CASE("things: a lock, and two doors that share it")
{
    const Player player({MainFile()});
    State state(*player);
    std::string error;
    CHECK(Ask(state, A_CHEST).locked);
    CHECK(state.Unlock(A_CHEST, error));
    CHECK(!Ask(state, A_CHEST).locked && Ask(state, A_CHEST).thing.lock->level == 20);
    CHECK(state.Lock(A_CHEST, std::nullopt, error));
    CHECK_EQ(state.Known(), std::size_t{0});

    CHECK(state.Unlock(A_DOOR, error)); // The lock is on the other side.
    CHECK(!Ask(state, A_DOOR).locked && !Ask(state, OTHER_DOOR).locked);
    CHECK(state.SetOpen(A_DOOR, true, error) && Ask(state, A_DOOR).IsOpen());
    CHECK(state.Lock(A_DOOR, septim::state::Lock{70, 0, true}, error)); // This shuts it.
    CHECK(Ask(state, OTHER_DOOR).locked && Ask(state, OTHER_DOOR).thing.lock->level == 70);
    CHECK(!Ask(state, A_DOOR).IsOpen());

    CHECK(state.SetOwner(A_DOOR, {PLAYER_BASE, 0, 0}, error));
    CHECK(Ask(state, A_DOOR).thing.owner.who == PLAYER_BASE && Ask(state, OTHER_DOOR).thing.owner.who == PLAYER_BASE);
    CHECK(state.SetOwner(OTHER_DOOR, {SOMEBODY, 0, 2}, error));
    CHECK(Ask(state, A_DOOR).thing.owner.who == SOMEBODY && Ask(state, A_DOOR).thing.owner.rank == 2);
}

TEST_CASE("things: all the other things that can be known of one")
{
    const Player player({MainFile()});
    State state(*player);
    std::string error;
    CHECK(state.SetSize(A_CUP, 2, error) && Ask(state, A_CUP).thing.size == 2);
    CHECK(!state.SetSize(A_CUP, 0, error));
    CHECK(state.SetSize(A_CUP, 1, error));
    CHECK_EQ(state.Known(), std::size_t{0});
    CHECK(state.SetEmpty(A_PLANT, true, error) && Ask(state, A_PLANT).empty);
    CHECK(state.SetBroken(A_PLANT, true, error) && Ask(state, A_PLANT).broken);
    CHECK(state.SetMapMark(A_PLANT, 3, error) && Ask(state, A_PLANT).mapMark == 3);
    CHECK(state.SetMovement(A_PLANT, {"Open", "Close", 0.5f}, error));
    CHECK(Ask(state, A_PLANT).movement == (Movement{"Open", "Close", 0.5f}));
    CHECK(state.SetVariable(A_PLANT, 7, 2.5, error) && state.SetVariable(A_PLANT, 3, -1, error));
    CHECK(Ask(state, A_PLANT).variables == (std::vector<Variable>{{3, -1}, {7, 2.5}}));
    CHECK(state.SetVariable(A_PLANT, 3, 0, error));
    CHECK_EQ(Ask(state, A_PLANT).variables.size(), std::size_t{1});
}

TEST_CASE("things: the numbers of what is made while playing")
{
    const Player player({MainFile()});
    State state(*player);
    std::string error;
    const auto make = [&] { return state.Make(CUP, What::Object, THERE, Maker::Script, 0, error); };
    CHECK(make() == 0xFF000800u);
    CHECK(make() == 0xFF000801u);
    CHECK(state.TakeNumber() == 0xFF000802u); // A potion takes one from the same row.
    CHECK(make() == 0xFF000803u);
    CHECK(Ask(state, 0xFF000801).maker == Maker::Script && Has(state, ROOM, 0xFF000801));
    // Only the last one is given again, and only when it is thrown away.
    CHECK(state.ThrowAway(0xFF000800, error));
    CHECK_EQ(state.NextNumber(), 0xFF000804u);
    CHECK(state.ThrowAway(0xFF000803, error));
    CHECK(make() == 0xFF000803u);
    CHECK(state.PickUp(0xFF000803, PLAYER, Whose::His, error));
    CHECK(!state.Ask(0xFF000803, *std::make_unique<Now>(), error)); // Nobody misses it.
    CHECK(make() == 0xFF000804u);
    CHECK(!state.ThrowAway(A_CUP, error));
    CHECK(!state.GiveNumberBack(0xFF000801));
    CHECK(state.GiveNumberBack(0xFF000802));
    CHECK_EQ(state.Make(0x999, What::Object, THERE, Maker::Script, 0, error), 0u);
    CHECK_EQ(state.Make(CUP, What::Object, {0x999, {}, {}}, Maker::Script, 0, error), 0u);
}

TEST_CASE("things: numbers begin again behind the last one, and skip those in use")
{
    const Player player({MainFile()});
    State state(*player);
    std::string error;
    const auto make = [&] { return state.Make(CUP, What::Object, THERE, Maker::Script, 0, error); };
    CHECK(make() == FIRST_MADE);
    // A save whose next number is the last one there is.
    Bytes bytes = Saved(state);
    const std::uint32_t next = FIRST_MADE + 1, last = 0xFFFFFFFF;
    const auto* const from = reinterpret_cast<const std::uint8_t*>(&next);
    const auto at = std::search(bytes.begin(), bytes.end(), from, from + 4);
    REQUIRE(at != bytes.end());
    std::memcpy(&*at, &last, 4);
    septim::common::Seal(bytes);
    Files files;
    REQUIRE(state.Load(bytes.data(), bytes.size(), files, error));
    CHECK(make() == 0xFFFFFFFFu);
    CHECK(make() == FIRST_MADE + 1);
}
