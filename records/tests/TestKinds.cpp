// What the records of the first kinds say, and the world outside.
#include "Mods.h"

#include <algorithm>

using namespace mods;

namespace
{
template <class T> T Get(const Player& player, Id id)
{
    T form;
    std::string error;
    CHECK(Read(*player, id, form, error));
    CHECK_EQ(error, "");
    return form;
}

template <class... More> Bytes One(const std::string& kind, std::uint32_t id, const More&... fields)
{
    return Join({HeadOf(0), Top(kind, {Record(kind, id, Join({fields...}))})});
}
} // namespace

TEST_CASE("outside: the land at a place, and the things that are always there")
{
    const Player player({{G, 0, Outside()}});
    REQUIRE(player.Good());
    REQUIRE(player->RoomAt(WORLD, -1, 1) != nullptr);
    CHECK_EQ(player->RoomAt(WORLD, -1, 1)->id, LAND_HERE);
    CHECK(player->RoomAt(WORLD, 5, 5) == nullptr && player->RoomAt(0x999, 0, 0) == nullptr);
    // The one that keeps the things of the world has a place too, and is no land.
    CHECK_EQ(player->RoomAt(WORLD, 0, 0)->id, LAND_BARE);
    CHECK(player->FindRoom(KEEPER)->keeper);

    const Room here = player.In(LAND_HERE);
    REQUIRE(here.things.size() == 2);
    CHECK_EQ(here.things[0].id, 0x920u);
    CHECK_EQ(here.things[1].id, 0x922u);
    CHECK(here.hasWater && !here.inside);
    CHECK_EQ(here.waterHeight, 12.0f);
    CHECK_EQ(here.waterKind, WATER);
    CHECK_EQ(player.In(LAND_BARE).waterKind, 0x999u);
    CHECK_EQ(player.In(KEEPER).things.size(), 2u);
    CHECK_EQ(player->RoomOf(0x920)->id, LAND_HERE);
    CHECK_EQ(player->RoomOf(0x921)->id, KEEPER); // There is no land there.
    // At the start only the world is there, and what always is.
    CHECK(!player->Find(LAND_HERE)->atStart && player->Find(KEEPER)->atStart && player->Find(0x920)->atStart);
    CHECK_EQ(player->Find(LAND_HERE)->belongs, WORLD);
}

TEST_CASE("outside: 26, the ground")
{
    const Player player({{G, 0, Outside()}});
    REQUIRE(player.Good());
    Id number = 0;
    std::string error;
    REQUIRE(player->FindLand(WORLD, -1, 1, number, error));
    CHECK_EQ(number, GROUND);
    const Land land = Get<Land>(player, number);
    REQUIRE(land.heights.size() == Land::POINTS);
    CHECK(!land.flat);
    CHECK(land.heights[0] == 88 && land.heights[1] == 104 && land.heights[2] == 104 && land.heights[32] == 104);
    CHECK(land.heights[33] == 128 && land.heights[34] == 128 && land.heights[66] == 128);
    CHECK(land.colours.size() == Land::POINTS && land.colours[5] == (Colour{0x80, 0x80, 0x80}));
    CHECK(land.normals.empty());
    const Land::Part& part = land.parts[1];
    CHECK_EQ(part.ground, GRASS);
    CHECK_EQ(land.parts[0].ground, 0u);
    // By their number, not as they stand.
    REQUIRE(part.layers.size() == 2);
    CHECK(part.layers[0].ground == 0 && part.layers[0].shares[3] == 1);
    CHECK_EQ(part.layers[1].ground, GRASS);
    CHECK(part.layers[1].shares[0] == 0.5f && part.layers[1].shares[1] == 0);
    CHECK_EQ(part.layers[1].shares[288], 0.7f); // Above 1: divided by 100.

    // The town has the ground and the water of the world around it.
    REQUIRE(player->FindLand(TOWN, -1, 1, number, error));
    CHECK_EQ(number, GROUND);
    CHECK_EQ(player->OutermostWorld(TOWN), WORLD);
    CHECK_EQ(Get<World>(player, TOWN).water, WATER);
    CHECK_EQ(player.In(TOWN_LAND).waterKind, WATER);
    // No ground: flat.
    REQUIRE(player->FindLand(WORLD, 0, 0, number, error));
    CHECK_EQ(number, 0u);
    const Land flat = Get<Land>(player, 0);
    CHECK(flat.flat && flat.heights.size() == Land::POINTS && flat.heights[500] == Land::FLAT);
    Land none;
    CHECK(!Read(*player, WORLD, none, error));
    CHECK_EQ(error, "no ground 00000900");
}

TEST_CASE("outside: 25, a land of a plug-in counts whole, and the corners of a world grow")
{
    const Bytes world = Record("WRLD", WORLD,
                               Join({Field("EDID", std::string("Outside")), Field("NAM0", Numbers(-200.0f, 0.0f)),
                                     Field("NAM9", Numbers(50.0f, 300.0f))}));
    const Bytes here = Record("CELL", LAND_HERE, Join({Field("DATA", Bytes{2}), Place(-1, 1)}));
    const Bytes ground = Record("LAND", GROUND, Join({Field("DATA", Numbers(1u)), Heights(1, {}, {})}));
    const Bytes plugIn = PlugIn(
        {Top("WRLD",
             {world, Group(WORLD, 1,
                           {Group(0, 4, {Group(0, 5, {here, Group(LAND_HERE, 6, {Loose(LAND_HERE, {ground})})})})})})});
    const Player player({{G, 0, Outside()}, {"A.esp", 1, plugIn}});
    REQUIRE(player.Good());
    Id number = 0;
    std::string error;
    REQUIRE(player->FindLand(WORLD, -1, 1, number, error));
    CHECK_EQ(number, GROUND);
    CHECK_EQ(player.FilesOf(GROUND), "A");
    const Land land = Get<Land>(player, number);
    CHECK(land.colours.empty() && land.heights[100] == 8 && land.parts[1].layers.empty());
    CHECK_EQ(player.In(LAND_HERE).things.size(), 2u);
    const World outside = Get<World>(player, WORLD);
    CHECK(outside.southWest == (std::array<float, 2>{-200, -100}));
    CHECK(outside.northEast == (std::array<float, 2>{100, 300}));
    CHECK_EQ(outside.water, DEFAULT_WATER); // Left out, so gone.
}

TEST_CASE("outside: a land without a world goes to Tamriel")
{
    const Bytes bare = Record("CELL", 0x900, Join({Field("DATA", Bytes{2}), Place(3, 4)}));
    const Player player({{G, 0, Join({HeadOf(0), Rooms({bare})})}});
    REQUIRE(player.Good());
    REQUIRE(player->RoomAt(TAMRIEL, 3, 4) != nullptr);
    CHECK_EQ(player->Find(0x900)->belongs, TAMRIEL);
}

TEST_CASE("kinds: 27, water whose values are missing")
{
    const auto water = [](const Bytes& data) {
        return Get<Water>(Player({{G, 0, One("WATR", 0x900, Field("DATA", data))}}), 0x900);
    };
    const Water bare = water({5, 0});
    CHECK_EQ(bare.harm, 0);
    CHECK_EQ(bare.windSpeed, 0.1f);
    CHECK_EQ(bare.fogFar, 163840.0f);
    CHECK(bare.shallow == (Colour{0, 128, 128}) && bare.deep == (Colour{0, 0, 25}));
    CHECK_EQ(int{bare.covers}, 75);
    CHECK_EQ(bare.inside.size, 0.05f);
    // 42 bytes: ten values, and then two bytes that do not count.
    Bytes some = Numbers(1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f, 10.0f);
    some.resize(42, 0xFF);
    const Water short42 = water(some);
    CHECK(short42.windSpeed == 1 && short42.pictureMoves[1] == 9 && short42.fogNear == 10);
    CHECK_EQ(short42.fogFar, 163840.0f);
    CHECK_EQ(short42.harm, 0);
    Bytes all(102);
    all[44] = 1;
    all[45] = 2;
    all[46] = 3;
    all[56] = 60;
    all[100] = 7;
    const Water full = water(all);
    CHECK(full.shallow == (Colour{1, 2, 3}) && full.pictureMix == 60 && full.harm == 7 && full.windSpeed == 0);
    CHECK(water({}).harm == 0 && water({1}).harm == 0);
}

TEST_CASE("kinds: 28, a class with and without the end")
{
    const auto one = [](std::size_t size)
    {
        Bytes data = Numbers(3u, 7u, 2u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 3u, 0x81u, 0x0000321Au);
        data.resize(size);
        return Get<Class>(
            Player({{G, 0, One("CLAS", 0x900, Field("FULL", std::string("Thief")), Field("DATA", data))}}), 0x900);
    };
    const Class full = one(52), old = one(48);
    CHECK_EQ(full.name, "Thief");
    CHECK(full.attributes == (std::array<std::uint32_t, 2>{AGILITY, LUCK}));
    CHECK(full.way == Way::Stealth && full.skills[6] == HEAVY_ARMOUR && full.playable && full.guard);
    CHECK_EQ(full.services, 0x81u);
    CHECK(full.teaches == 0x1A && full.teachesUpTo == 0x32);
    CHECK(old.teaches == 0 && old.teachesUpTo == 0 && old.services == 0x81);
}

TEST_CASE("kinds: a race")
{
    Bytes data{12, 5, 14, 10, 0xFF, 0, 0xFF, 0, 0xFF, 0, 0xFF, 0, 0xFF, 0, 0, 0};
    const Bytes rest = Numbers(1.1f, 1.0f, 0.9f, 1.05f, 1u);
    data.insert(data.end(), rest.begin(), rest.end());
    Bytes attributes;
    for (std::uint8_t i = 0; i < 16; ++i)
        attributes.push_back(static_cast<std::uint8_t>(30 + i));
    const auto part = [](std::uint32_t which, const std::string& model, const std::string& picture)
    {
        return Join({Field("INDX", Numbers(which)), Field("MODL", model), Field("MODB", Numbers(1.0f)),
                     Field("ICON", picture)});
    };
    const Bytes fields = Join({Field("SPLO", Numbers(0x950u)),
                               Field("XNAM", Numbers(0x951u, 0xFFFFFFF6u)),
                               Field("DATA", data),
                               Field("VNAM", Numbers(0x900u, 0u)),
                               Field("DNAM", Numbers(0x960u, 0x961u)),
                               Field("CNAM", Bytes{3}),
                               Field("PNAM", Numbers(4.0f)),
                               Field("ATTR", attributes),
                               Field("NAM0", Bytes{}),
                               part(0, "head.nif", "head"),
                               part(9, "none", "none"),
                               Field("NAM1", Bytes{}),
                               Field("MNAM", Bytes{}),
                               part(4, "tail.nif", "tail"),
                               Field("FNAM", Bytes{}),
                               Field("INDX", Numbers(0u)),
                               Field("ICON", std::string("woman")),
                               Field("HNAM", Numbers(0x960u, 0x999u, 0x961u)),
                               Field("ENAM", Bytes{}),
                               Field("FGGS", Bytes(200))});
    const Bytes hairs = Top("HAIR", {Record("HAIR", 0x960, {}), Record("HAIR", 0x961, {})});
    const Race race = Get<Race>(Player({{G, 0, Join({One("RACE", 0x900, fields), hairs})}}), 0x900);
    CHECK(race.spells == (std::vector<Id>{0x950}));
    REQUIRE(race.likings.size() == 1 && race.bonuses.size() == 2);
    CHECK_EQ(race.likings[0].much, -10);
    CHECK(race.bonuses[1].skill == BLADE && race.bonuses[1].much == 10);
    CHECK(race.height == (OfBoth<float>{1.1f, 1.0f}) && race.weight == (OfBoth<float>{0.9f, 1.05f}));
    CHECK(race.playable);
    CHECK(race.attributes[0][LUCK] == 37 && race.attributes[1][STRENGTH] == 38);
    CHECK(race.voice == (OfBoth<Id>{0x900, 0}) && race.hair == (OfBoth<Id>{0x960, 0x961}));
    CHECK(race.faceMost == 4 && race.faceMostOther == 3 && race.hairColour == 3);
    CHECK(race.face[Race::HEAD].model == "head.nif" && race.face[Race::EAR_OF_MAN].model.empty());
    CHECK(race.body[0][Race::TAIL].model == "tail.nif" && race.body[1][Race::TAIL].model.empty());
    CHECK(race.body[1][Race::UPPER_BODY].picture == "woman" && race.body[0][Race::UPPER_BODY].picture.empty());
    CHECK(race.hairs == (std::vector<Id>{0x960, 0x961})); // The other one does not exist.
    CHECK(race.eyes.empty() && race.faceShape.size() == 50);
    // Without its values.
    const Race bare = Get<Race>(Player({{G, 0, One("RACE", 0x900)}}), 0x900);
    CHECK(bare.bonuses.empty() && bare.height[0] == 1 && !bare.playable);
}

TEST_CASE("kinds: skills, signs, grounds and worlds")
{
    const Skill skill = Get<Skill>(Player({{G, 0,
                                            One("SKIL", 0x3E, Field("DATA", Numbers(13u, 4u, 0u, 0.5f, 1.5f)),
                                                Field("ANAM", std::string("a")), Field("MNAM", std::string("m")))}}),
                                   0x3E);
    CHECK(skill.skill == ATHLETICS && skill.attribute == SPEED && skill.way == Way::Combat);
    CHECK(skill.uses == (std::array<float, 2>{0.5f, 1.5f}));
    CHECK(skill.ranks[0] == "a" && skill.ranks[1].empty() && skill.ranks[3] == "m");

    const GroundKind bare = Get<GroundKind>(Player({{G, 0, One("LTEX", 0x900)}}), 0x900);
    CHECK(bare.material == 2 && bare.rough == 30 && bare.bounce == 30 && bare.shine == 30);
    const GroundKind stone =
        Get<GroundKind>(Player({{G, 0,
                                 One("LTEX", 0x900, Field("HNAM", Bytes{0, 1, 2}), Field("SNAM", Bytes{3}),
                                     Field("GNAM", Numbers(0x950u)), Field("GNAM", Numbers(0x951u)))}}),
                        0x900);
    CHECK(stone.material == 0 && stone.rough == 1 && stone.bounce == 2 && stone.shine == 3);
    CHECK(stone.grasses == (std::vector<Id>{0x950, 0x951}));

    const Bytes map = Numbers(2055u, 1830u, 0x002FFFC5u, 0xFFC6003Bu); // Two numbers in each of the last.
    const Player player({{G, 0,
                          One("WRLD", 0x900, Field("EDID", std::string("Here")), Field("CNAM", Numbers(0x15Fu)),
                              Field("ICON", std::string("map.dds")), Field("MNAM", map), Field("DATA", Bytes{0x12}),
                              Field("SNAM", Numbers(2u)))}});
    const World world = Get<World>(player, 0x900);
    CHECK_EQ(player->FindNamed("HERE"), 0x900u);
    CHECK(world.climate == 0x15F && world.water == DEFAULT_WATER && world.music == 2);
    CHECK(!world.small && world.noTravel && !world.oblivion && world.noWaterFarAway);
    REQUIRE(world.map.has_value());
    CHECK(world.map->picture == "map.dds" && world.map->width == 2055 && world.map->height == 1830);
    CHECK(world.map->northWest == (std::array<std::int16_t, 2>{-59, 47}));
    CHECK(world.map->southEast == (std::array<std::int16_t, 2>{59, -58}));
}

TEST_CASE("kinds: who owns a room")
{
    const Bytes room = Room1(0x900, "Shop",
                             Join({Field("XOWN", Numbers(0x950u)), Field("XRNK", Numbers(0xFFFFFFFFu)),
                                   Field("XGLB", Numbers(0x951u)), Field("XCLW", Numbers(9.0f))}));
    const Player player({{G, 0, Join({HeadOf(0), Rooms({room})})}});
    REQUIRE(player.Good());
    const Room shop = player.In(0x900);
    CHECK(shop.owner == 0x950 && shop.ownerRank == -1 && shop.ownerGlobal == 0x951);
    CHECK(shop.hasWater && shop.waterKind == DEFAULT_WATER && shop.waterHeight == 9);
    CHECK(shop.skippedFields.empty());
}

TEST_CASE("kinds: what is in a chest")
{
    const Bytes lines = Join({Field("CNTO", Numbers(0x908u, 10u)), Field("CNTO", Numbers(0x909u, 0xFFFFFFFBu))});
    const Player player({{G, 0,
                          Join({HeadOf(0),
                                Top("CONT", {Record("CONT", 0x900, Join({lines, Field("DATA", Bytes{2, 0, 0, 0, 0})})),
                                             Record("CONT", 0x901, Field("DATA", Bytes{0, 0, 0, 0, 0}))}),
                                Top("CREA", {Record("CREA", 0x902, lines)}),
                                Top("INGR", {Record("INGR", 0x903, Field("ENIT", Numbers(5u, 3u))),
                                             Record("INGR", 0x904, Field("ENIT", Numbers(5u, 1u)))})})}});
    const Contents chest = Get<Contents>(player, 0x900);
    REQUIRE(chest.lines.size() == 2);
    CHECK(chest.lines[0].what == 0x908 && chest.lines[0].count == 10);
    CHECK(chest.lines[1].what == 0x909 && chest.lines[1].count == 5);
    CHECK(chest.comesBack);
    CHECK(!Get<Contents>(player, 0x901).comesBack);
    CHECK_EQ(Get<Contents>(player, 0x902).lines.size(), std::size_t{2});
    Base base;
    std::string error;
    CHECK(player->ReadBase(0x903, base, error) && base.food);
    CHECK(player->ReadBase(0x904, base, error) && !base.food);
}

TEST_CASE("kinds: a thing by its number")
{
    const Bytes more = Join({Field("XOWN", Numbers(0x950u)), Field("XRNK", Numbers(3u)), Field("XGLB", Numbers(0x951u)),
                             Field("XCNT", Numbers(20u)), Field("ONAM", Bytes{})});
    const Player player(
        {{G, 0,
          Join({HeadOf(0), Top("DOOR", {Record("DOOR", 0x910, {})}),
                Rooms({Room1(0x900, "Shop"),
                       Group(0x900, 6,
                             {Always(0x900, {Ref(0x920, 0x910, 1, more, 0x400)}),
                              Loose(0x900, {Ref(0x921, 0x910, 2, Follows(0x922, 1)), Ref(0x922, 0x910, 3, {}, 0x800),
                                            Ref(0x923, 0x999, 4), Ref(0x924, 0x910, 5, {}, 0x20)})})})})}});
    REQUIRE(player.Good());
    Thing thing;
    std::string error;
    REQUIRE(player->ReadThing(0x920, thing, error));
    CHECK(thing.owner == 0x950 && thing.ownerRank == 3 && thing.ownerGlobal == 0x951);
    CHECK(thing.count == 20 && thing.open && thing.place[0] == 1);
    CHECK(player->ReadThing(0x921, thing, error) && !thing.off && !thing.open && thing.count == 1);
    CHECK(player->ReadThing(0x922, thing, error) && thing.off);
    // Of a base that is not there, deleted, no thing, and not there at all.
    for (const Id id : {0x923u, 0x924u, 0x900u, 0x999u})
    {
        CHECK(!player->ReadThing(id, thing, error));
        CHECK(!error.empty());
    }
}
