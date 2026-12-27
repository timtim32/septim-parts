// The start that the part `state` gets from the part `records`, with small files that are made here.
#include "FromRecords.h"

#include "../../records/tests/Mods.h"

using namespace mods;

namespace
{
constexpr std::uint32_t CUP = 0xA00, LOAF = 0xA01, ARROW = 0xA02, LETTER = 0xA03, LIST = 0xA04, CHEST = 0xA10;
constexpr std::uint32_t DOOR = 0xA20, SOMEBODY = 0xA30, NUMBER = 0xA40, ROOM = 0x900, SHOP = 0x901;
constexpr std::uint32_t A_CUP = 0x920, A_CHEST = 0x921, A_DOOR = 0x922, SHOP_DOOR = 0x923, A_PERSON = 0x924;

Bytes Leads(std::uint32_t to) { return Field("XTEL", Numbers(to, 1.0f, 2.0f, 3.0f, 0.0f, 0.0f, 0.5f)); }
Bytes In(std::uint32_t what, std::uint32_t count) { return Field("CNTO", Numbers(what, count)); }
Bytes House()
{
    const Bytes owner = Join({Field("XOWN", Numbers(SOMEBODY)), Field("XGLB", Numbers(NUMBER))});
    return Join(
        {HeadOf(0), Globs({Glob(NUMBER, "Number", 1)}),
         Top("MISC", {Record("MISC", CUP, {}), Record("MISC", LETTER, {}, 0x400)}),
         Top("INGR", {Record("INGR", LOAF, Field("ENIT", Numbers(1u, 3u)))}), Top("AMMO", {Record("AMMO", ARROW, {})}),
         Top("LVLI", {Record("LVLI", LIST, {})}), Top("DOOR", {Record("DOOR", DOOR, {})}),
         Top("CONT", {Record("CONT", CHEST, Join({In(LIST, 2), In(ARROW, 10), Field("DATA", Bytes{2, 0, 0, 0, 0})}))}),
         Top("NPC_", {Record("NPC_", SOMEBODY, {})}),
         Rooms({Room1(ROOM, "One"),
                Group(ROOM, 6,
                      {Always(ROOM, {Ref(A_DOOR, DOOR, 7, Leads(SHOP_DOOR), 0x400)}),
                       Loose(ROOM, {Ref(A_CUP, CUP, 1, Join({Follows(A_CHEST, 1), Field("XCNT", Numbers(3u))})),
                                    Ref(A_CHEST, CHEST, 2, Join({Field("XLOC", Numbers(20u, CUP, 4u)), owner}), 0x800),
                                    Record("ACHR", A_PERSON, Join({Field("NAME", Numbers(SOMEBODY)), At(3, 0, 0)}))})}),
                Room1(SHOP, "Two", Join({owner, Field("XRNK", Numbers(2u))})),
                Group(SHOP, 6, {Always(SHOP, {Ref(SHOP_DOOR, DOOR, 1, Leads(A_DOOR), 0x400)})})})});
}
} // namespace

TEST_CASE("from records: things and rooms")
{
    const Player player({{G, 0, House()}});
    REQUIRE(player.Good());
    const fromrecords::Start start(*player);
    std::string error;
    CHECK(start.Files() == std::vector<std::string>{G});
    CHECK(start.IsRoom(ROOM) && !start.IsRoom(A_CUP));
    CHECK(start.RoomOf(A_CUP) == ROOM && start.RoomOf(CUP) == 0);
    std::vector<state::Thing> things;
    REQUIRE(start.ReadRoom(ROOM, things, error));
    CHECK_EQ(things.size(), std::size_t{4});
    CHECK(!start.ReadRoom(CUP, things, error) && !error.empty());

    state::Thing thing;
    REQUIRE(start.ReadThing(A_CUP, thing, error));
    CHECK(thing.id == A_CUP && thing.base == CUP && thing.place[0] == 1 && thing.count == 3 && !thing.always);
    CHECK(thing.follows == A_CHEST && thing.against && !thing.startsOff && !thing.off);
    REQUIRE(start.ReadThing(A_CHEST, thing, error));
    CHECK(thing.startsOff && thing.off && thing.owner == (state::Owner{SOMEBODY, NUMBER, 0}));
    CHECK(thing.lock && thing.lock->level == 20 && thing.lock->key == CUP && thing.lock->leveled);
    REQUIRE(start.ReadThing(A_DOOR, thing, error));
    CHECK(thing.always && thing.leadsTo == SHOP_DOOR && !thing.lock);
    REQUIRE(start.ReadThing(A_PERSON, thing, error));
    CHECK(thing.what == state::What::Person);
    CHECK(!start.ReadThing(0x999, thing, error) && !error.empty());

    CHECK(start.OwnerOfRoom(SHOP) == (state::Owner{SOMEBODY, NUMBER, 2}));
    CHECK(start.OwnerOfRoom(ROOM) == state::Owner());
}

TEST_CASE("from records: kinds, chests and settings")
{
    const auto one = [](std::uint32_t id, const std::string& name, const Bytes& value) {
        return Record("GMST", id, Join({Field("EDID", name), Field("DATA", value)}));
    };
    const Player player({{G, 0, House()}});
    const Player other({{G, 0,
                         Join({HeadOf(0), Top("GMST", {one(0x900, "iHoursToRespawnCell", Numbers(5u)),
                                                       one(0x901, "fLeveledLockMult", Numbers(2.0f))})})}});
    REQUIRE(player.Good() && other.Good());
    const fromrecords::Start start(*player);
    const auto is = [&](Id id)
    {
        const std::optional<state::Kind> kind = start.KindOf(id);
        std::string text;
        if (!kind)
            return std::string("none");
        for (const auto& [name, yes] : {std::pair("holds ", kind->holds), std::pair("list ", kind->list),
                                        std::pair("never owned ", kind->neverOwned), std::pair("quest ", kind->quest),
                                        std::pair("food ", kind->food)})
            text += yes ? name : "";
        return text;
    };
    CHECK_EQ(is(CUP), "");
    CHECK_EQ(is(LOAF), "food ");
    CHECK_EQ(is(ARROW), "never owned ");
    CHECK_EQ(is(LETTER), "quest ");
    CHECK_EQ(is(LIST), "list ");
    CHECK_EQ(is(CHEST), "holds ");
    CHECK_EQ(is(SOMEBODY), "holds ");
    CHECK_EQ(is(0x999), "none");

    state::Contents contents;
    std::string error;
    REQUIRE(start.ReadContents(CHEST, contents, error));
    REQUIRE(contents.lines.size() == 2);
    CHECK(contents.comesBack && contents.lines[0].what == LIST && contents.lines[1].count == 10);
    CHECK(!start.ReadContents(CUP, contents, error));

    CHECK(fromrecords::RulesOf(*other).hoursAway == 5 && fromrecords::RulesOf(*other).lockTimes == 2);
    CHECK(fromrecords::RulesOf(*player).hoursAway == 72 && fromrecords::RulesOf(*player).lockTimes == 1.5f);
}
