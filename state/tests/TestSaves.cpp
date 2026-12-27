#include "House.h"

using namespace house;

namespace
{
constexpr std::uint32_t OWN = 0x01000000;
const std::vector<Id> KINDS{SWORD, LOAF, CUP, ARROW, LETTER};

// A plug-in with a chest, a cup and a kind of its own.
Bytes Mod(const std::string& name)
{
    return PlugIn({Top("MISC", {Record("MISC", OWN | 0x800, Field("EDID", name))}),
                   Top("CONT", {ChestOf(OWN | 0x801, 0, In(CUP, 3))}),
                   Rooms({Room1(OWN | 0x810, name),
                          Group(OWN | 0x810, 6,
                                {Loose(OWN | 0x810, {Ref(OWN | 0x820, CUP, 1), Ref(OWN | 0x821, OWN | 0x801, 2)})})})});
}
// Over the main file: twenty arrows in the chest, the cup elsewhere, a harder lock, and the lamp off.
Bytes Harder()
{
    return PlugIn(
        {Top("CONT", {ChestOf(CHEST, 0, In(ARROW, 20))}),
         Rooms({Room1(ROOM, "One"), Group(ROOM, 6,
                                          {Loose(ROOM, {Ref(A_CUP, CUP, 77), Ref(A_CHEST, CHEST, 3, LockOf(60, 0)),
                                                        Ref(SWITCHED, LAMP, 10, {}, 0x800)})})})});
}
Now Ask(const State& state, Id thing)
{
    Now now;
    std::string error;
    CHECK(state.Ask(thing, now, error));
    return now;
}
Files Load(State& state, const Bytes& bytes)
{
    Files files;
    std::string error;
    CHECK(state.Load(bytes.data(), bytes.size(), files, error));
    CHECK_EQ(error, "");
    return files;
}
} // namespace

TEST_CASE("saves: a mod changes what he touched, and what he did not")
{
    const Player before({MainFile()});
    const Player after({MainFile(), {"Change.esp", 1, Harder()}});
    std::string error;
    const auto with = [&](const std::function<void(State&)>& work)
    {
        State first(*before), second(*after);
        work(first);
        const Files files = Load(second, Saved(first));
        CHECK(files.missing.empty() && files.added == std::vector<std::string>{"Change.esp"});
        return second;
    };
    const auto takes = [&](std::int32_t count)
    {
        return with([&](State& s) { CHECK(s.TakeAway(A_CHEST, ARROW, count, State::ANY, error)); })
            .HowMany(A_CHEST, ARROW);
    };
    CHECK_EQ(takes(4), 16);
    CHECK_EQ(takes(10), 10);
    const State nothing = with([](State&) {});
    CHECK_EQ(Ask(nothing, A_CUP).thing.place[0], 77.0f);
    CHECK(Ask(nothing, A_CHEST).locked && Ask(nothing, A_CHEST).thing.lock->level == 60);
    CHECK(Ask(nothing, SWITCHED).thing.off);
    const State pushed = with([&](State& s) { CHECK(s.Push(A_CUP, {ROOM, {5, 5, 5}, {}}, error)); });
    CHECK_EQ(Ask(pushed, A_CUP).thing.place[0], 5.0f);
    const State picked = with([&](State& s) { CHECK(s.Unlock(A_CHEST, error)); });
    CHECK(!Ask(picked, A_CHEST).locked && Ask(picked, A_CHEST).thing.lock->level == 20);
    const State off = with([&](State& s) { CHECK(s.Switch(SWITCHED, false, error)); });
    CHECK(Ask(off, SWITCHED).thing.off);
}

TEST_CASE("saves: a mod that is off, and on again")
{
    const Player with({MainFile(), {"Mine.esp", 1, Mod("Mine")}}), without({MainFile()});
    const Player other({MainFile(), {"Other.esp", 1, Mod("Other")}, {"MINE.ESP", 2, Mod("Mine")}});
    REQUIRE(with.Good() && other.Good());
    State state(*with), off(*without), again(*with), moved(*other);
    std::string error;
    constexpr Id ITS_KIND = 0x01000800, ITS_ROOM = 0x01000810, ITS_CUP = 0x01000820, ITS_CHEST = 0x01000821;
    const Where there{ITS_ROOM, {9, 9, 9}, {}}, here{ROOM, {8, 8, 8}, {}};
    CHECK(state.Push(ITS_CUP, there, error) && state.TakeAway(ITS_CHEST, CUP, 1, State::ANY, error));
    CHECK(state.MoveTo(A_CUP, there, error));                // A thing of the game in its room,
    CHECK(state.Add(PLAYER, ITS_KIND, {4, {}}, error));      // its things in his bag
    CHECK(state.Add(A_CHEST, ITS_KIND, {2, {}}, error));     // and in a chest,
    CHECK(state.SetOwner(A_PLANT, {ITS_KIND, 0, 0}, error)); // it owns something,
    const Id made = state.Make(ITS_KIND, What::Object, here, Maker::Script, 0, error); // and one lies about.
    const Bytes first = Saved(state);

    const Files files = Load(off, first);
    CHECK(files.missing == std::vector<std::string>{"Mine.esp"} && files.added.empty());
    Now now;
    CHECK(!off.Ask(ITS_CUP, now, error) && !off.Ask(made, now, error));
    std::vector<Held> held;
    CHECK(off.Inside(PLAYER, held, error) && held.empty());
    CHECK(off.Inside(A_CHEST, held, error) && held.size() == 1 && held[0].what == ARROW);
    CHECK_EQ(Ask(off, A_PLANT).thing.owner, 0u);
    CHECK_EQ(Ask(off, A_CUP).room, 0u); // It is in a room that is not there now.
    CHECK_EQ(off.Waiting(), std::size_t{3});
    std::vector<Now> all;
    CHECK(off.InRoom(ROOM, all, error));
    CHECK(
        std::none_of(all.begin(), all.end(), [&](const Now& n) { return n.thing.id == made || n.thing.id == A_CUP; }));
    // He goes on without it, and a new thing does not get the number of one that waits.
    CHECK(off.TakeAway(A_CHEST, ARROW, 4, State::ANY, error));
    CHECK(off.Make(CUP, What::Object, here, Maker::Script, 0, error) != made);

    CHECK(Load(again, Saved(off)).added == std::vector<std::string>{"Mine.esp"});
    CHECK_EQ(Ask(again, ITS_CUP).thing.place[0], 9.0f);
    CHECK_EQ(again.HowMany(ITS_CHEST, CUP), 2);
    CHECK_EQ(again.HowMany(PLAYER, ITS_KIND), 4);
    CHECK(again.HowMany(A_CHEST, ITS_KIND) == 2 && again.HowMany(A_CHEST, ARROW) == 6);
    CHECK_EQ(Ask(again, A_PLANT).thing.owner, ITS_KIND);
    CHECK(Ask(again, A_CUP).room == ITS_ROOM && Ask(again, made).thing.base == ITS_KIND);

    // Another place in the order, and other capitals.
    CHECK(Load(moved, first).added == std::vector<std::string>{"Other.esp"});
    CHECK_EQ(Ask(moved, 0x02000820).thing.place[0], 9.0f);
    CHECK_EQ(Ask(moved, 0x01000820).thing.place[0], 1.0f);
    CHECK_EQ(moved.HowMany(PLAYER, 0x02000800), 4);
}

TEST_CASE("saves: anything at random comes back to the last bit, also through another order of files")
{
    const auto files = [](std::int64_t one, std::int64_t two) {
        return std::vector<File>{MainFile(), {"One.esp", one, Mod("One")}, {"Two.esp", two, Mod("Two")}};
    };
    const Player player(files(1, 2)), turned(files(2, 1));
    REQUIRE(player.Order() == "G One Two" && turned.Order() == "G Two One");
    std::vector<Id> things, holders{A_CHEST, A_BARREL, A_SAFE, SHOP_CHEST, 0x01000821, 0x02000821};
    for (Id id = A_CUP; id <= GRANDCHILD; ++id)
        things.push_back(id);
    things.insert(things.end(), {0x01000820, 0x01000821, 0x02000820, 0x02000821});
    std::vector<Id> kinds = KINDS;
    kinds.insert(kinds.end(), {0x01000800, 0x02000800});
    for (std::uint32_t seed = 0; seed < 40; ++seed)
    {
        State state(*player), same(*player), other(*turned), back(*player);
        Anybody who(*player, things, holders, kinds, {ROOM, SHOP, 0x01000810, 0x02000810}, seed);
        for (int i = 0; i < 300; ++i)
            who.Does(state);
        const Bytes bytes = Saved(state);
        Load(same, bytes);
        CHECK(Saved(same) == bytes);
        const Files changes = Load(other, bytes);
        CHECK(changes.missing.empty() && changes.added.empty());
        CHECK(Saved(other) == bytes);
        Load(back, Saved(other));
        CHECK(Saved(back) == bytes);
        who.things.insert(who.things.end(), who.holders.begin(), who.holders.end());
        for (const Id id : who.things)
        {
            const std::string its = All(state, id);
            if (its != All(same, id) || its != All(back, id))
                CHECK_EQ(All(same, id), its);
        }
        for (const Id room : {ROOM, SHOP, Id{0x01000810}, Id{0x02000810}})
        {
            std::vector<Now> all, others;
            std::string error;
            CHECK(state.InRoom(room, all, error) && same.InRoom(room, others, error));
            CHECK_EQ(all.size(), others.size());
        }
        // Both go on in the same way.
        CHECK_EQ(state.NextNumber(), back.NextNumber());
    }
}

TEST_CASE("saves: what is refused, and changes nothing")
{
    const Player player({MainFile()});
    State state(*player), other(*player);
    std::string error;
    Files files;
    CHECK(state.Push(A_CUP, {ROOM, {5, 5, 5}, {}}, error) && state.Add(PLAYER, CUP, {4, {}}, error));
    CHECK(other.Unlock(A_CHEST, error));
    const Bytes good = Saved(state), mine = Saved(other);
    for (std::size_t size = 0; size < good.size(); ++size)
        CHECK(!other.Load(good.data(), size, files, error) && !error.empty());
    CHECK(!other.Load(nullptr, 0, files, error));
    for (std::size_t i = 0; i < good.size(); ++i)
    {
        Bytes bad = good;
        bad[i] ^= 0x40;
        CHECK(!other.Load(bad.data(), bad.size(), files, error) && !error.empty());
    }
    CHECK(Saved(other) == mine);
    // Wrong inside, though the hash is right: refused, or a state that can be asked and saved.
    std::mt19937 dice(5);
    std::uint32_t taken = 0;
    for (int i = 0; i < 20000; ++i)
    {
        Bytes bad = good;
        for (std::uint32_t n = 1 + dice() % 3; n > 0; --n)
            bad[septim::common::HEAD + dice() % (bad.size() - septim::common::HEAD)] =
                static_cast<std::uint8_t>(dice());
        septim::common::Seal(bad);
        State any(*player);
        if (!any.Load(bad.data(), bad.size(), files, error))
        {
            CHECK(!error.empty());
            continue;
        }
        ++taken;
        std::vector<Now> all;
        for (const Id room : {ROOM, SHOP})
            CHECK(any.InRoom(room, all, error));
        All(any, PLAYER);
        CHECK(any.BeforeSave(100, error));
        State once(*player);
        const Bytes again = Saved(any);
        CHECK(once.Load(again.data(), again.size(), files, error));
    }
    CHECK(taken > 0 && taken < 20000);

    const Player elsewhere({{"Other.esm", 0, Main()}}, {"Other.esm"});
    REQUIRE(elsewhere.Good());
    State strange(*elsewhere);
    CHECK(!strange.Load(good.data(), good.size(), files, error));
    CHECK(error.find("main file") != std::string::npos);
}

TEST_CASE("saves: a number that is another kind of thing now does not count")
{
    const Player before({MainFile()});
    const Bytes person = PlugIn({Rooms({Room1(ROOM, "One")})});
    const Bytes first = Join(
        {HeadOf(0), Top("STAT", {Record("STAT", LAMP, {})}), Top("NPC_", {Record("NPC_", SOMEBODY, {})}),
         Rooms(
             {Room1(ROOM, "One"),
              Group(ROOM, 6,
                    {Loose(ROOM, {Record("ACHR", A_CUP, Join({Field("NAME", Numbers(SOMEBODY)), At(3, 0, 0)}))})})})});
    const Player after({{G, 0, first}});
    State state(*before), now(*after);
    std::string error;
    CHECK(state.Push(A_CUP, {ROOM, {5, 5, 5}, {}}, error) && state.Push(A_LOAF, {ROOM, {5, 5, 5}, {}}, error));
    Load(now, Saved(state));
    CHECK_EQ(Ask(now, A_CUP).thing.place[0], 3.0f);
    CHECK(!now.Ask(A_LOAF, *std::make_unique<Now>(), error)); // This one is not there, but it is kept.
    CHECK(Saved(now) == Saved(state));
}
