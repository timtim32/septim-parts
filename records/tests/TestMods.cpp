// Which file counts, and which record wins. The numbers of the cases are those of the description that this rests on,
// and they stand in records/BEHAVIOUR.md.
#include "Mods.h"

#include <algorithm>

using namespace mods;

namespace
{
constexpr std::uint32_t ALPHA = 0x801, BETA = 0x802, TABLE = 0x810, BOWL = 0x811;
constexpr std::uint32_t ROOM1 = 0x820, ALWAYS1 = 0x821, LOOSE1 = 0x822, LOOSE2 = 0x823, ROOM2 = 0x830;

Bytes Main()
{
    return Join(
        {HeadOf(0), Globs({Glob(ALPHA, "Alpha", 3), Glob(BETA, "Beta", 4)}),
         Top("STAT", {Record("STAT", TABLE, Field("EDID", std::string("Table"))),
                      Record("STAT", BOWL, Field("EDID", std::string("Bowl")))}),
         Rooms({Room1(ROOM1, "RoomOne",
                      Join({Field("XCLW", Numbers(50.0f)), Field("XCLR", Numbers(7u, 9u)), Field("XCLL", Bytes(36)),
                            Field("XCCM", Numbers(0x15Fu))})),
                Group(ROOM1, 6,
                      {Always(ROOM1, {Ref(ALWAYS1, TABLE, 1, {}, 0x400)}),
                       Loose(ROOM1, {Ref(LOOSE1, TABLE, 2, Field("XSCL", Numbers(2.0f))), Ref(LOOSE2, BOWL, 3)})}),
                Room1(ROOM2, "RoomTwo")})});
}
File MainFile() { return {G, 0, Main()}; }

// A plug-in with only global numbers.
File WithGlobs(const std::string& name, std::int64_t written, const std::vector<Bytes>& records,
               const std::vector<std::string>& buildsOn = {G})
{
    return {name, written, PlugIn({Globs(records)}, buildsOn)};
}

const Thing* FindThing(const Room& room, Id id)
{
    for (const Thing& thing : room.things)
        if (thing.id == id)
            return &thing;
    return nullptr;
}
} // namespace

TEST_CASE("order: masters first, then by time, and with the same time the names run backwards")
{
    const Bytes master = HeadOf(0), plugIn = PlugIn({});
    const Player all({{"b.esp", 5, plugIn},
                      {"A.esp", 5, plugIn},
                      {"c.esp", 1, plugIn},
                      {G, 9, master},
                      {"Notes.txt", 0, plugIn},
                      {"Empty.esp", 0, {}},
                      // The flag tells, and not the name.
                      {"d.esp", 10, HeadOf(0, {G}, 1)},
                      {"e.esm", 0, plugIn}});
    REQUIRE(all.Good());
    CHECK_EQ(all.Order(), "G d e c b A");
    CHECK(all->Files()[1].master && !all->Files()[2].master);
    // A master that another one needs comes before it. For plug-ins that is not done.
    const Player needs({{G, 9, master},
                        {"a.esm", 1, HeadOf(0, {"c.esm", G})},
                        {"b.esm", 2, HeadOf(0, {G})},
                        {"c.esm", 3, HeadOf(0, {G, "a.esm"})}, // They need each other.
                        {"d.esp", 4, PlugIn({}, {"e.esp"})},
                        {"e.esp", 5, plugIn}});
    REQUIRE(needs.Good());
    CHECK_EQ(needs.Order(), "G c a b d e");
}

TEST_CASE("order: which files are on")
{
    const auto names = NamesIn("# A list\r\nOne.esp\r\n\r\n  Two words.esp \n#Off.esp\nLast.esp");
    REQUIRE(names.size() == 3);
    CHECK(names[0] == "One.esp" && names[1] == "Two words.esp" && names[2] == "Last.esp");
    CHECK(NamesIn("").empty());

    const std::vector<File> files{MainFile(), WithGlobs("A.esp", 1, {}), WithGlobs("B.esp", 2, {}, {"a.ESP"})};
    CHECK_EQ(Player(files, {"b.esp", "Nowhere.esp"}).Order(), "G A B");
    CHECK_EQ(Player(files, {"a.esp"}).Order(), "G A");
    CHECK_EQ(Player(files, {"Nowhere.esp"}).Order(), "G");

    // What it builds on is on too, and what is missing stops the start.
    const Player missing({WithGlobs("A.esp", 1, {})});
    CHECK(!missing.Good());
    CHECK_EQ(missing.error, "A.esp builds on Oblivion.esm, which is not there");
    CHECK_EQ(Player({}).error, "no file is on, and there is no Oblivion.esm");
    const Player later({MainFile(), {"A.esp", 1, HeadOf(0, {G}, 0, 1.5f)}});
    REQUIRE(later.Good());
    CHECK_EQ(later.Order(), "G");
    REQUIRE(later.order.messages.size() == 1);
    CHECK_EQ(later.order.messages[0], "A.esp is made for a later version of the game and stays off");
    CHECK(!Player({MainFile(), {"A.esp", 1, Bytes(30)}}).Good());
    // A damaged file that is off does no harm.
    CHECK(Player({MainFile(), {"A.esp", 1, Bytes(30)}}, {G}).Good());

    std::vector<File> many{MainFile()};
    for (int i = 0; i < 255; ++i)
        many.push_back(WithGlobs(std::to_string(i) + ".esp", i, {}));
    CHECK_EQ(Player(many).error, "more than 254 files are on");
    many.pop_back();
    CHECK(!Player(many).Good());
    many.pop_back();
    const Player most(many);
    REQUIRE(most.Good());
    CHECK_EQ(most->NumberIn(253, 0x01000800), 0xFD000800u);
}

TEST_CASE("mods: 1 to 5, the last one wins")
{
    const Player one({MainFile(), WithGlobs("A.esp", 1, {Glob(ALPHA, "Gamma", 7)})});
    REQUIRE(one.Good());
    CHECK_EQ(one.Value(ALPHA), 7.0f);
    CHECK_EQ(one.FilesOf(ALPHA), "G A");
    CHECK_EQ(one->FindNamed("gamma"), ALPHA);
    CHECK_EQ(one->FindNamed("Alpha"), 0u);
    CHECK_EQ(one.Value(BETA), 4.0f);
    CHECK_EQ(one.FilesOf(BETA), "G");

    const Bytes noValue = Record("GLOB", ALPHA, Field("EDID", std::string("Alpha")));
    const Player two({MainFile(), WithGlobs("A.esp", 1, {noValue})});
    REQUIRE(two.Good());
    CHECK_EQ(two.Value(ALPHA), 3.0f);

    for (const std::int64_t written : {3, 1, 2}) // B.
    {
        const Player both({MainFile(), WithGlobs("A.esp", 2, {Glob(ALPHA, "Alpha", 50)}),
                           WithGlobs("B.esp", written, {Glob(ALPHA, "Alpha", 60)})});
        REQUIRE(both.Good());
        CHECK_EQ(both.Value(ALPHA), written == 3 ? 60.0f : 50.0f);
        CHECK_EQ(both.FilesOf(ALPHA), written == 3 ? "G A B" : "G B A");
    }
}

TEST_CASE("mods: 6 to 11, kinds and flags")
{
    const Bytes misc = Record("MISC", ALPHA, Field("EDID", std::string("Thing")));
    const Player six({MainFile(), {"A.esp", 1, PlugIn({Top("MISC", {misc})})}});
    REQUIRE(six.Good());
    CHECK_EQ(six.Value(ALPHA), 3.0f);
    CHECK_EQ(six.FilesOf(ALPHA), "G");
    CHECK_EQ(six->Refused(), 1u);

    const Player seven({MainFile(), WithGlobs("A.esp", 1, {Record("GLOB", ALPHA, {}, 0x20)})});
    REQUIRE(seven.Good());
    CHECK_EQ(seven.Value(ALPHA), 3.0f);
    CHECK_EQ(seven.Flags(ALPHA), std::uint32_t{FORM_DELETED | FORM_MASTER});
    CHECK_EQ(seven.FilesOf(ALPHA), "G A");

    const Player eight({MainFile(), WithGlobs("A.esp", 1, {Glob(0x01000900, "New", 4, 0x20)})});
    REQUIRE(eight.Good());
    CHECK_EQ(eight.Value(0x01000900), 4.0f);
    CHECK_EQ(eight.Flags(0x01000900), std::uint32_t{FORM_DELETED});

    const Bytes part = Record("GLOB", ALPHA, Field("FLTV", Numbers(9.0f)), 0x4000);
    const Player nine({MainFile(), WithGlobs("A.esp", 1, {part})});
    REQUIRE(nine.Good());
    CHECK_EQ(nine.Value(ALPHA), 9.0f);
    CHECK_EQ(nine->FindNamed("Alpha"), ALPHA);
    CHECK_EQ(nine.Flags(ALPHA), std::uint32_t{FORM_MASTER});
    CHECK_EQ(nine.FilesOf(ALPHA), "G A");

    const Player ten({MainFile(), WithGlobs("A.esp", 1, {Glob(0x01000900, "New", 4, 0x4000)})});
    REQUIRE(ten.Good());
    CHECK(!ten->Find(0x01000900));
    CHECK_EQ(ten->FindNamed("New"), 0u);

    const Player eleven({MainFile(), WithGlobs("A.esp", 1, {Glob(ALPHA, "Alpha", 99, 0x1000)})});
    REQUIRE(eleven.Good());
    CHECK_EQ(eleven.Value(ALPHA), 3.0f);
    CHECK_EQ(eleven.FilesOf(ALPHA), "G");
}

TEST_CASE("mods: 12 to 15, the first byte of a number")
{
    const Player twelve({MainFile(), WithGlobs("Z.esp", 1, {}),
                         WithGlobs("A.esp", 2,
                                   {Glob(0x01000800, "a", 1), Glob(0x05000801, "b", 2), Glob(0x01000700, "c", 5),
                                    Glob(0xFF000700, "d", 6)})});
    REQUIRE(twelve.Good());
    CHECK_EQ(twelve.Value(0x02000800), 1.0f);
    CHECK_EQ(twelve.Value(0x02000801), 2.0f);
    CHECK_EQ(twelve.Value(0x00000700), 5.0f);
    CHECK_EQ(twelve.Value(0x02000700), 6.0f);
    // In a field a number below 800 stays, whatever the file builds on.
    CHECK_EQ(twelve->NumberIn(2, 0x14), 0x14u);
    CHECK_EQ(twelve->NumberIn(2, 0x01000900), 0x02000900u);
    CHECK_EQ(twelve->NumberIn(2, 0x00000900), 0x00000900u);

    const File a = WithGlobs("A.esp", 1, {Glob(0x01000800, "a", 1)});
    const std::vector<Bytes> ofB{Glob(0x00000800, "a", 11), Glob(0x01000000 | ALPHA, "Alpha", 12),
                                 Glob(0x02000800, "b", 13)};
    const Player thirteen({MainFile(), a, WithGlobs("B.esp", 2, ofB, {"A.esp", G})});
    REQUIRE(thirteen.Good());
    CHECK_EQ(thirteen.Value(0x01000800), 11.0f);
    CHECK_EQ(thirteen.Value(ALPHA), 12.0f);
    CHECK_EQ(thirteen.Value(0x02000800), 13.0f);
    CHECK_EQ(thirteen->NumberIn(2, 0x00000800), 0x01000800u);
    CHECK_EQ(thirteen->NumberIn(2, 0x00000014), 0x14u);

    // B is the older one: now it has 01, and A 02.
    const Player fourteen({MainFile(), a, WithGlobs("B.esp", 0, ofB, {"A.esp", G})});
    REQUIRE(fourteen.Good());
    CHECK_EQ(fourteen.Value(0x02000800), 1.0f);
    CHECK_EQ(fourteen.FilesOf(0x02000800), "B A");
    CHECK_EQ(fourteen.Value(0x01000800), 13.0f);

    const Player fifteen({MainFile(), a, WithGlobs("B.esp", 2, ofB, {"A.esp", G})}, {"B.esp"});
    REQUIRE(fifteen.Good());
    CHECK_EQ(fifteen.Order(), "G A B");
}

TEST_CASE("mods: 16 to 18, settings and a wrong count")
{
    const auto setting = [](std::uint32_t id, const std::string& name, const Bytes& data, std::uint32_t flags = 0) {
        return Record("GMST", id, Join({Field("EDID", name), Field("DATA", data)}), flags);
    };
    const Bytes settings =
        Top("GMST", {setting(0x01000900, "FjumpHigh", Numbers(2.5f)), setting(0x01000901, "iNobody", Numbers(1u)),
                     setting(0x01000902, "sHello", Bytes{'H', 'i', 0}),
                     setting(0x01000903, "iCount", Bytes(3)), // Too short: passed over.
                     setting(0x01000904, "iCount", Numbers(9u), 0x20)});
    const std::vector<Setting> known{{"iCount", 5}, {"fJumpHigh", 1.0f}, {"sHello", std::string("Hello")}};
    const std::vector<File> files{MainFile(), {"A.esp", 1, PlugIn({settings})}};
    const Player sixteen(files, {}, known);
    REQUIRE(sixteen.Good());
    REQUIRE(sixteen->FindSetting("fjumphigh") != nullptr);
    CHECK_EQ(std::get<float>(sixteen->FindSetting("fJumpHigh")->value), 2.5f);
    CHECK_EQ(std::get<std::string>(sixteen->FindSetting("sHello")->value), "Hi");
    CHECK_EQ(std::get<std::int32_t>(sixteen->FindSetting("iCount")->value), 5);
    CHECK(!sixteen->Find(0x01000900));
    CHECK(sixteen->FindSetting("iNobody") == nullptr);
    CHECK_EQ(sixteen->Settings().size(), 3u);
    // Without a list every name is taken.
    const Player all(files);
    REQUIRE(all.Good());
    CHECK(all->FindSetting("iNobody") != nullptr);
    CHECK_EQ(all->Settings().size(), 3u);

    const Bytes three = Globs({Glob(0x01000801, "a", 1), Glob(0x01000802, "b", 2), Glob(0x01000803, "c", 3)});
    const Player eighteen({MainFile(), {"A.esp", 1, PlugIn({three}, {G}, 50)}});
    REQUIRE(eighteen.Good());
    CHECK_EQ(eighteen.Value(0x01000803), 3.0f);
}

TEST_CASE("mods: 19 to 21, things of a master that a plug-in changes")
{
    // The plug-in has the room once more, as mods do.
    const auto change = [](std::uint32_t room, const std::vector<Bytes>& things)
    {
        const std::string name = room == ROOM1 ? "RoomOne" : "RoomTwo";
        return File{"A.esp", 1, PlugIn({Rooms({Room1(room, name), Group(room, 6, {Loose(room, things)})})})};
    };
    const Player before({MainFile()});
    REQUIRE(before.Good());
    CHECK_EQ(before.In(ROOM1).things.size(), 3u);
    REQUIRE(before->Find(LOOSE1) && before->Find(ALWAYS1));
    CHECK(!before->Find(LOOSE1)->atStart && before->Find(ALWAYS1)->atStart);
    CHECK_EQ(before->Find(LOOSE1)->belongs, ROOM1);
    CHECK_EQ(before->OfKind(Letters("REFR")).size(), 1u);

    const Bytes gone = Record("REFR", LOOSE1, {}, 0x20), goneAlways = Record("REFR", ALWAYS1, {}, 0x20);
    const Player nineteen({MainFile(), change(ROOM1, {gone, goneAlways})});
    REQUIRE(nineteen.Good());
    REQUIRE(nineteen->Find(LOOSE1).has_value());
    CHECK(nineteen->Find(LOOSE1)->atStart);
    CHECK_EQ(nineteen.Flags(LOOSE1), std::uint32_t{FORM_DELETED});
    CHECK_EQ(nineteen.FilesOf(LOOSE1), "A");
    FormFields fields;
    std::string error;
    CHECK(nineteen->ReadFields(LOOSE1, fields, error) && fields.all.empty());
    // The one that is always there was read before, and keeps its base and its place.
    CHECK(nineteen->ReadFields(ALWAYS1, fields, error));
    CHECK_EQ(fields.all.size(), 2u);
    const Room without = nineteen.In(ROOM1);
    CHECK_EQ(without.things.size(), 1u);
    CHECK(FindThing(without, LOOSE2) != nullptr);
    CHECK_EQ(without.broken, 0u);

    const Player twenty({MainFile(), change(ROOM1, {Ref(LOOSE1, TABLE, 77)})});
    REQUIRE(twenty.Good());
    const Room moved = twenty.In(ROOM1);
    CHECK_EQ(moved.things.size(), 3u);
    REQUIRE(FindThing(moved, LOOSE1) != nullptr);
    CHECK_EQ(FindThing(moved, LOOSE1)->place[0], 77.0f);
    CHECK_EQ(FindThing(moved, LOOSE1)->size, 1.0f); // It leaves the size out, and that is gone then.

    const Player twentyOne({MainFile(), change(ROOM2, {Ref(LOOSE1, TABLE, 5), Ref(ALWAYS1, TABLE, 6, {}, 0x400)})});
    REQUIRE(twentyOne.Good());
    CHECK_EQ(twentyOne.In(ROOM1).things.size(), 1u);
    CHECK_EQ(twentyOne.In(ROOM2).things.size(), 2u);
    CHECK_EQ(twentyOne->RoomOf(LOOSE1)->id, ROOM2);
    std::vector<Id> forms;
    CHECK(twentyOne->FormsIn(ROOM2, forms, error));
    CHECK(forms == (std::vector<Id>{LOOSE1, ALWAYS1}));
    CHECK(!twentyOne->FormsIn(LOOSE1, forms, error));
}

TEST_CASE("mods: 22 and 23, a thing that follows another one")
{
    const Bytes things =
        Loose(0x01000900,
              {Ref(0x01000901, TABLE, 1, {}, 0x800), Ref(0x01000902, TABLE, 1, Follows(0x01000901, 0)),
               Ref(0x01000903, TABLE, 1, Follows(0x01000902, 1)),
               // 23.
               Ref(0x01000904, TABLE, 1), Ref(0x01000905, TABLE, 1, Follows(0x01000904, 0xABCDEF00), 0x800),
               // They follow each other, and nothing.
               Ref(0x01000906, TABLE, 1, Follows(0x01000907, 0)), Ref(0x01000907, TABLE, 1, Follows(0x01000906, 0)),
               Ref(0x01000908, TABLE, 1, Follows(0x01000FFF, 1), 0x800)});
    const Bytes rooms = Rooms({Room1(0x01000900, "New"), Group(0x01000900, 6, {things})});
    const Player player({MainFile(), {"A.esp", 1, PlugIn({rooms})}});
    REQUIRE(player.Good());
    const Room room = player.In(0x01000900);
    REQUIRE(room.things.size() == 8);
    std::string off;
    for (const Thing& thing : room.things)
        off += thing.off ? '1' : '0';
    CHECK_EQ(off, "11000001");
}

TEST_CASE("mods: 29, a thing that follows a deleted one goes by the flag of its last record")
{
    // The deleted one followed something that is there; that does not count any more, and only its flag does.
    for (const std::uint32_t flag : {0u, 0x800u})
    {
        const auto file = [](const std::vector<Bytes>& things) {
            return PlugIn({Rooms({Room1(ROOM1, "RoomOne"), Group(ROOM1, 6, {Loose(ROOM1, things)})})}, {G, "A.esp"});
        };
        const Player player(
            {MainFile(),
             {"A.esp", 1,
              file({Ref(0x02000901, TABLE, 1, {}, 0x800), Ref(0x02000902, TABLE, 1, Follows(0x02000901, 0)),
                    Ref(0x02000903, TABLE, 1, Follows(0x02000902, 0)),
                    Ref(0x02000904, TABLE, 1, Follows(0x02000902, 1))})},
             {"B.esp", 2, file({Record("REFR", 0x01000902, {}, 0x20 | flag)})}});
        REQUIRE(player.Good());
        const Room room = player.In(ROOM1);
        REQUIRE(FindThing(room, 0x01000903) && FindThing(room, 0x01000904));
        CHECK(FindThing(room, 0x01000902) == nullptr);
        CHECK_EQ(FindThing(room, 0x01000903)->off, flag != 0);
        CHECK_EQ(FindThing(room, 0x01000904)->off, flag == 0);
    }
}

TEST_CASE("mods: 24, what a room leaves out is gone, but for its regions")
{
    const Player player({MainFile(), {"A.esp", 1, PlugIn({Rooms({Room1(ROOM1, "RoomOne")})})}});
    REQUIRE(player.Good());
    const Room before = Player({MainFile()}).In(ROOM1), room = player.In(ROOM1);
    CHECK_EQ(before.waterHeight, 50.0f);
    CHECK(before.hasWater && before.light && before.climate == 0x15F);
    CHECK_EQ(room.waterHeight, 0.0f);
    CHECK(!room.light && room.climate == 0);
    CHECK(room.regions == (std::vector<Id>{7, 9}));
    CHECK_EQ(room.things.size(), 3u);
    CHECK_EQ(player.FilesOf(ROOM1), "G A");
    // Every room has this flag, also a new one of a plug-in.
    CHECK_EQ(player.Flags(ROOM1), std::uint32_t{FORM_MASTER});
}

namespace
{
Bytes Spells(const std::vector<std::uint32_t>& ids)
{
    std::vector<Bytes> all;
    for (const std::uint32_t id : ids)
        all.push_back(Field("SPLO", Numbers(id)));
    return Join(all);
}
// The fields of a form as "EDID0 SPLO2", each with the place of its file.
std::string FieldsOf(const Player& player, Id id)
{
    FormFields fields;
    std::string error, text;
    CHECK(player->ReadFields(id, fields, error));
    for (const FormFields::One& one : fields.all)
        text += (text.empty() ? "" : " ") + Text(one.kind) + std::to_string(one.file);
    return text;
}
} // namespace

TEST_CASE("mods: 30, a part adds to what repeats, and not twice what is there")
{
    const Bytes main = Join(
        {HeadOf(0),
         Top("BSGN",
             {Record("BSGN", 0x900,
                     Join({Field("EDID", std::string("Sign")), Spells({0x901, 0x902}), Field("ICON", Bytes{0})}))}),
         Top("FACT", {Record("FACT", 0x910, Field("XNAM", Numbers(0x911u, 5u)))}),
         Top("RACE", {Record("RACE", 0x920,
                             Join({Field("NAM0", Bytes{}), Field("INDX", Numbers(0u)),
                                   Field("MODL", std::string("old")), Field("NAM1", Bytes{}), Field("MNAM", Bytes{}),
                                   Field("INDX", Numbers(1u)), Field("ICON", std::string("body"))}))})});
    // In A 01 is itself, and in B it is A: what is the same number means another thing, and the other way round.
    const Bytes a = PlugIn({Top(
        "BSGN", {Record("BSGN", 0x900, Join({Field("ICON", Bytes{1, 0}), Spells({0x901, 0x01000903})}), 0x4000)})});
    const Bytes b = PlugIn(
        {Top("BSGN",
             {Record("BSGN", 0x900, Join({Field("DESC", std::string("Text")), Spells({0x01000903, 0x02000903, 0x902})}),
                     0x4000)}),
         Top("FACT", {Record("FACT", 0x910,
                             Join({Field("XNAM", Numbers(0x911u, 5u)), Field("XNAM", Numbers(0x912u, 7u))}), 0x4000)}),
         Top("RACE",
             {Record("RACE", 0x920,
                     Join({Field("NAM0", Bytes{}), Field("INDX", Numbers(0u)), Field("MODL", std::string("new"))}),
                     0x4000)})},
        {G, "A.esp"});
    const Player player({{G, 0, main}, {"A.esp", 1, a}, {"B.esp", 2, b}});
    REQUIRE(player.Good());
    BirthSign sign;
    std::string error;
    REQUIRE(Read(*player, 0x900, sign, error));
    CHECK(sign.editorName == "Sign" && sign.text == "Text");
    CHECK(sign.spells == (std::vector<Id>{0x901, 0x902, 0x01000903, 0x02000903}));
    CHECK_EQ(FieldsOf(player, 0x900), "EDID0 SPLO0 SPLO0 ICON1 SPLO1 DESC2 SPLO2");
    CHECK_EQ(FieldsOf(player, 0x910), "XNAM0 XNAM2");
    Race race;
    REQUIRE(Read(*player, 0x920, race, error));
    CHECK(race.face[0].model == "new" && race.body[0][1].picture == "body" && race.body[0][0].model.empty());
}

TEST_CASE("mods: 31, a deleted record that has fields")
{
    const Bytes main =
        Join({HeadOf(0), Globs({Glob(ALPHA, "Alpha", 3)}),
              Top("BSGN", {Record("BSGN", 0x900, Join({Field("EDID", std::string("Sign")), Spells({0x901})}))}),
              Top("STAT", {Record("STAT", TABLE, {})}),
              Rooms({Room1(ROOM1, "RoomOne"), Group(ROOM1, 6, {Always(ROOM1, {Ref(ALWAYS1, TABLE, 1, {}, 0x400)})})})});
    const Bytes deletes = PlugIn(
        {Globs({Record("GLOB", ALPHA, Field("FLTV", Numbers(8.0f)), 0x20)}),
         Top("BSGN", {Record("BSGN", 0x900, Spells({0x902}), 0x20)}),
         Rooms({Room1(ROOM1, "RoomOne"), Group(ROOM1, 6, {Always(ROOM1, {Ref(ALWAYS1, TABLE, 9, {}, 0x20)})})})});
    const Player player({{G, 0, main}, {"A.esp", 1, deletes}});
    REQUIRE(player.Good());
    CHECK_EQ(player.Value(ALPHA), 8.0f);
    CHECK_EQ(player.Flags(ALPHA), std::uint32_t{FORM_DELETED | FORM_MASTER});
    CHECK_EQ(player->FindNamed("Alpha"), ALPHA);
    CHECK_EQ(FieldsOf(player, 0x900), "EDID0 SPLO0 SPLO1");
    // Of a thing in a room nobody looks at them.
    CHECK_EQ(FieldsOf(player, ALWAYS1), "NAME0 DATA0");
    CHECK(player.Flags(ALWAYS1) & FORM_DELETED);
    CHECK(player.In(ROOM1).things.empty());
    // A later file that has it whole brings it back.
    const Player back({{G, 0, main}, {"A.esp", 1, deletes}, WithGlobs("B.esp", 2, {Glob(ALPHA, "Beta", 4)})});
    CHECK_EQ(back.Value(ALPHA), 4.0f);
    CHECK_EQ(back.Flags(ALPHA), std::uint32_t{FORM_MASTER});
}

TEST_CASE("mods: 32, of two new lands at one place the first one stays")
{
    constexpr std::uint32_t HERE = 0x940;
    const auto land = [](std::uint32_t id, std::uint32_t flags, std::int32_t x)
    {
        return Record("CELL", id,
                      Join({Field("DATA", Bytes{0}), Field("XCLC", Numbers(static_cast<std::uint32_t>(x), 0u))}),
                      flags);
    };
    const auto file = [&](const std::vector<Bytes>& inWorld, const std::vector<std::string>& on = {G})
    {
        return PlugIn(
            {Top("WRLD", {Record("WRLD", HERE, Field("EDID", std::string("World"))), Group(HERE, 1, inWorld)})}, on);
    };
    const Bytes main = Join({HeadOf(0), Top("STAT", {Record("STAT", TABLE, {})}),
                             Top("WRLD", {Record("WRLD", HERE, Field("EDID", std::string("World")))})});
    // Each has a room for what is always there, and a land at 5, 0 with a thing. A changed land is no new one.
    const auto both = [&](float x)
    {
        return file({land(0x01000950, 0x400, 0),
                     Group(0x01000950, 6, {Always(0x01000950, {Ref(0x01000951, TABLE, x, {}, 0x400)})}),
                     land(0x01000952, 0, 5), Group(0x01000952, 6, {Loose(0x01000952, {Ref(0x01000953, TABLE, 20481)})}),
                     land(0x01000954, 0, static_cast<std::int32_t>(x))});
    };
    const Player player({{G, 0, main},
                         {"A.esp", 1, both(1)},
                         {"B.esp", 2, both(2)},
                         {"C.esp", 3, file({land(0x01000952, 0, 5)}, {G, "A.esp"})}});
    REQUIRE(player.Good());
    REQUIRE(player->RoomAt(HERE, 5, 0) != nullptr);
    CHECK_EQ(player->RoomAt(HERE, 5, 0)->id, 0x01000952u);
    CHECK_EQ(player.FilesOf(0x01000952), "A C");
    CHECK(player->Find(0x01000951) && player->Find(0x01000953));
    for (const Id gone : {0x02000950u, 0x02000951u, 0x02000952u, 0x02000953u})
        CHECK(!player->Find(gone) && player->FindRoom(gone) == nullptr);
    CHECK(player->Find(0x02000954).has_value()); // Another place.
    CHECK_EQ(player->Refused(), 4u);
    CHECK_EQ(player.In(0x01000952).things.size(), std::size_t{1});
    // The order of the files decides which one is the first.
    const Player turned({{G, 0, main}, {"A.esp", 2, both(1)}, {"B.esp", 1, both(2)}});
    REQUIRE(turned.Good() && turned->RoomAt(HERE, 5, 0) != nullptr);
    CHECK_EQ(turned.FilesOf(turned->RoomAt(HERE, 5, 0)->id), "B");
}

TEST_CASE("mods: two masters")
{
    const auto file = [](float x, const std::vector<std::string>& on)
    {
        return Join({HeadOf(0, on), Globs({Glob(ALPHA, "Alpha", x)}), Top("STAT", {Record("STAT", TABLE, {})}),
                     Rooms({Room1(ROOM1, "RoomOne"), Group(ROOM1, 6, {Loose(ROOM1, {Ref(LOOSE1, TABLE, x)})})})});
    };
    const Player player(
        {{G, 0, file(1, {})}, {"M.esm", 1, file(2, {G})}, WithGlobs("A.esp", 2, {Glob(ALPHA, "Alpha", 3)})});
    REQUIRE(player.Good());
    // A master stands alone, with the plug-ins behind it.
    CHECK_EQ(player.FilesOf(ALPHA), "M A");
    const Room room = player.In(ROOM1);
    REQUIRE(room.things.size() == 1);
    CHECK_EQ(room.things[0].place[0], 2.0f);
}

TEST_CASE("mods: 33, a magic effect goes by its name and gets the last number; of two forms the later one has the name")
{
    const auto effect = [](std::uint32_t id, const std::string& name, const std::string& text) {
        return Record("MGEF", id, Join({Field("EDID", name), Field("FULL", text)}));
    };
    const Bytes main = Join({HeadOf(0), Top("MGEF", {effect(0x900, "FIDG", "Fire")}), Globs({Glob(ALPHA, "Same", 1)})});
    const Player player(
        {{G, 0, main},
         {"A.esp", 1,
          PlugIn({Top("MGEF", {effect(0x01000900, "FIDG", "Flame")}), Globs({Glob(0x01000901, "same", 2)})})}});
    REQUIRE(player.Good());
    CHECK(!player->Find(0x900));
    CHECK_EQ(player.FilesOf(0x01000900), "G A");
    Base base;
    std::string error;
    CHECK(!player->ReadBase(0x900, base, error));
    REQUIRE(player->ReadBase(0x01000900, base, error));
    CHECK_EQ(base.name, "Flame");
    CHECK_EQ(player->FindNamed("Same"), 0x01000901u);
}

TEST_CASE("mods: a book that can only be read")
{
    const auto book = [](std::uint32_t id, std::uint8_t mark) {
        return Record("BOOK", id, Field("DATA", Join({Bytes{mark, 0xFF}, Numbers(5u, 1.0f)})));
    };
    const Player player({{G, 0, Join({HeadOf(0), Top("BOOK", {book(0x900, 0), book(0x901, 1), book(0x902, 2)})})}});
    REQUIRE(player.Good());
    std::string text, error;
    Base base;
    for (const Id id : {0x900u, 0x901u, 0x902u})
        text += player->ReadBase(id, base, error) && base.canBeTaken ? '1' : '0';
    CHECK_EQ(text, "110");
}

TEST_CASE("mods: a skill cannot be added, and a thing without a base is not in its room")
{
    const Bytes skill = Record("SKIL", 0x01000900, {});
    const Bytes rooms =
        Rooms({Room1(0x01000901, "New"), Group(0x01000901, 6, {Loose(0x01000901, {Ref(0x01000902, 0x01000FFF, 1)})})});
    const Player player({MainFile(), {"A.esp", 1, PlugIn({Top("SKIL", {skill}), rooms})}});
    REQUIRE(player.Good());
    CHECK(!player->Find(0x01000900));
    const Room room = player.In(0x01000901);
    CHECK(room.things.empty());
    CHECK_EQ(room.broken, 1u);
}

TEST_CASE("mods: any byte changed in a plug-in gives an answer")
{
    const Bytes part = Record("GLOB", ALPHA, Field("FLTV", Numbers(9.0f)), 0x4000);
    const Bytes good = PlugIn(
        {Globs({part}), Rooms({Room1(ROOM1, "RoomOne"), Group(ROOM1, 6,
                                                              {Loose(ROOM1, {Ref(LOOSE1, TABLE, 5, Follows(ALWAYS1, 1)),
                                                                             Record("REFR", LOOSE2, {}, 0x20)})})})});
    int opened = 0;
    for (std::size_t i = 0; i < good.size(); ++i)
        for (const int by : {1, 0x20, 0x40, 0xFF})
        {
            Bytes bytes = good;
            bytes[i] = static_cast<std::uint8_t>(bytes[i] ^ by);
            const Player player({MainFile(), {"A.esp", 1, bytes}});
            if (player.Good() != player.error.empty())
                CHECK_EQ(i, good.size());
            if (!player.Good())
                continue;
            ++opened;
            Room room;
            std::string error;
            FormFields fields;
            for (const RoomPlace& one : player->Rooms())
            {
                const bool read = player->ReadRoom(one.id, room, error);
                if (read != error.empty())
                    CHECK_EQ(i, good.size());
            }
            for (const Id id : player->OfKind(Letters("GLOB")))
            {
                const bool read = player->ReadFields(id, fields, error);
                if (read != error.empty())
                    CHECK_EQ(i, good.size());
            }
        }
    CHECK(opened > 100);
}
