#include "septim/records/Records.h"

#include "Check.h"
#include "Made.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <thread>

using namespace septim;
using namespace septim::records;
using maderecords::Bytes;

namespace
{
std::unique_ptr<const Records> Open(const Bytes& bytes, std::string& error)
{
    return Records::Open({{"G.esm", 0, files::InMemory(bytes.data(), bytes.size())}}, {}, error);
}

std::string Said(const std::vector<Counted>& all)
{
    std::string text;
    for (const Counted& one : all)
        text += Text(one.kind) + " " + std::to_string(one.count) + ", ";
    return text;
}

// Everything that can be asked, as one row of numbers and texts.
std::string Everything(const Records& records)
{
    std::string all, error;
    for (const RoomPlace& place : records.Rooms())
    {
        Room room;
        if (!records.ReadRoom(place.id, room, error))
        {
            all += error;
            continue;
        }
        all += room.editorName + room.name + std::to_string(room.things.size()) + Said(room.skippedFields);
        for (const Thing& thing : room.things)
        {
            for (const float value : {thing.place[0], thing.place[1], thing.place[2], thing.turn[2], thing.size})
                all += std::isfinite(value) ? std::to_string(value) : "not finite";
            Base base;
            all += records.ReadBase(thing.base, base, error) ? base.editorName + base.model : error;
            if (thing.exit && records.RoomOf(thing.exit->door) != nullptr)
                all += records.RoomOf(thing.exit->door)->editorName;
        }
    }
    return all;
}
} // namespace

TEST_CASE("records: the whole file is walked")
{
    const Bytes bytes = maderecords::Small();
    std::string error = "old";
    const auto records = Open(bytes, error);
    REQUIRE(records != nullptr);
    CHECK_EQ(error, "");
    CHECK_EQ(Said(records->Kinds()),
             "TES4 1, STAT 1, LIGH 2, MISC 1, DOOR 1, ARMO 1, NPC_ 1, CREA 1, CELL 3, REFR 6, ACHR 1, "
             "PGRD 1, ACRE 1, WRLD 1, ");
    std::uint32_t seen = 0;
    for (const Counted& one : records->Kinds())
        seen += one.count;
    REQUIRE(records->Files().size() == 1);
    const FileOn& file = records->Files()[0];
    CHECK(file.name == "G.esm" && file.master && file.buildsOn.empty());
    CHECK_EQ(seen - 1, file.records);
    CHECK_EQ(file.records + file.groups, 38u);
    CHECK_EQ(file.promised, 38u);
    CHECK_EQ(records->Refused(), 0u);
    CHECK_EQ(records->Rooms().size(), 3u);
}

TEST_CASE("records: a room and what is in it")
{
    const Bytes bytes = maderecords::Small();
    std::string error;
    const auto records = Open(bytes, error);
    REQUIRE(records != nullptr);
    const RoomPlace* const found = records->FindRoom("smallHOUSE");
    REQUIRE(found != nullptr);
    CHECK(records->FindRoom(0x20) == found);
    CHECK(records->FindRoom(0x21) == nullptr);
    CHECK(records->FindRoom("SmallHous") == nullptr);
    CHECK(records->FindRoom("") == nullptr);
    Room room;
    REQUIRE(records->ReadRoom(found->id, room, error));
    CHECK_EQ(room.id, 0x20u);
    CHECK_EQ(room.editorName, "SmallHouse");
    CHECK_EQ(room.name, "A Small House");
    CHECK(room.inside);
    CHECK_EQ(int{room.flags}, 0x21);
    CHECK_EQ(int{room.music}, 1);
    REQUIRE(room.light.has_value());
    CHECK(room.light->ambient == (Colour{1, 2, 3}));
    CHECK(room.light->sun == (Colour{4, 5, 6}));
    CHECK(room.light->fog == (Colour{7, 8, 9}));
    CHECK_EQ(room.light->fogNear, 10.0f);
    CHECK_EQ(room.light->fogFar, 2000.0f);
    CHECK_EQ(room.light->turnFlat, 45);
    CHECK_EQ(room.light->turnUp, -10);
    CHECK_EQ(room.light->sunFade, 0.5f);
    CHECK_EQ(room.light->fogEnd, 3000.0f);
    CHECK(room.skippedFields.empty());
    CHECK_EQ(Said(room.skippedRecords), "PGRD 1, ");
    CHECK_EQ(room.broken, 1u);
    REQUIRE(room.things.size() == 6);

    const Thing& door = room.things[0];
    CHECK_EQ(door.id, 0x21u);
    CHECK(door.place == (std::array<float, 3>{5, 6, 7}));
    CHECK_EQ(door.turn[2], 1.5f);
    CHECK_EQ(door.size, 1.0f);
    CHECK(!door.off);
    REQUIRE(door.exit.has_value());
    CHECK_EQ(door.exit->door, 0x31u);
    CHECK(door.exit->place == (std::array<float, 3>{1, 2, 3}));
    CHECK_EQ(door.exit->turn[2], 0.5f);
    REQUIRE(door.lock.has_value());
    CHECK_EQ(int{door.lock->level}, 40);
    CHECK_EQ(door.lock->key, 0x13u);
    CHECK(door.lock->leveled);
    const RoomPlace* const outside = records->RoomOf(door.exit->door);
    REQUIRE(outside != nullptr);
    CHECK_EQ(outside->id, 0x30u);
    CHECK(!outside->inside);

    CHECK(room.things[1].what == What::Person);
    CHECK(room.things[1].off);
    CHECK_EQ(room.things[2].size, 1.25f);
    CHECK(!room.things[2].exit && !room.things[2].lock);
    CHECK_EQ(room.things[4].follows, 0x25u);
    CHECK(room.things[4].against);
    CHECK(room.things[4].off); // The lamp is there.
    CHECK(room.things[5].what == What::Creature);
}

TEST_CASE("records: a room without things")
{
    const Bytes bytes = maderecords::Small();
    std::string error;
    const auto records = Open(bytes, error);
    REQUIRE(records != nullptr);
    Room room;
    REQUIRE(records->FindRoom("EmptyHouse") != nullptr);
    CHECK(records->ReadRoom(records->FindRoom("EmptyHouse")->id, room, error));
    CHECK(room.things.empty() && !room.light && room.inside);
    CHECK(!records->ReadRoom(0x21, room, error));
    CHECK_EQ(error, "no room 00000021");
}

TEST_CASE("records: what things are")
{
    const Bytes bytes = maderecords::Small();
    std::string error;
    const auto records = Open(bytes, error);
    REQUIRE(records != nullptr);
    const auto base = [&](Id id)
    {
        Base one;
        CHECK(records->ReadBase(id, one, error));
        return one;
    };
    CHECK_EQ(base(0x10).model, "a\\table.nif");
    CHECK(!base(0x10).canBeTaken);
    const Base candle = base(0x11);
    CHECK(candle.kind == Letters("LIGH") && candle.model.empty() && !candle.canBeTaken);
    REQUIRE(candle.lamp.has_value());
    CHECK_EQ(candle.lamp->seconds, -1);
    CHECK_EQ(candle.lamp->radius, 300u);
    CHECK(candle.lamp->colour == (Colour{0x30, 0x20, 0x10}));
    CHECK_EQ(candle.lamp->flags, std::uint32_t{LAMP_FLICKERS});
    CHECK_EQ(candle.lamp->falloff, 1.5f);
    CHECK_EQ(candle.lamp->view, 80.0f);
    CHECK_EQ(candle.lamp->fade, 0.75f);
    const Base torch = base(0x12);
    REQUIRE(torch.lamp.has_value());
    CHECK(torch.canBeTaken);
    CHECK_EQ(torch.lamp->falloff, 1.0f);
    CHECK_EQ(torch.lamp->view, 90.0f);
    CHECK(base(0x13).canBeTaken && base(0x13).name == "A Bowl");
    CHECK_EQ(int{base(0x14).doorFlags}, int{DOOR_LITTLE_USED});
    CHECK_EQ(base(0x15).model, "a\\helmet_gnd.nif");
    CHECK_EQ(base(0x16).model, "a\\bones.nif"); // Packed.
    CHECK(base(0x17).kind == Letters("CREA"));  // With a field of 70,000 bytes.
    Base none;
    CHECK(!records->ReadBase(0x999, none, error));
    CHECK_EQ(error, "no form 00000999");
}

TEST_CASE("records: a file cut off anywhere is refused")
{
    const Bytes bytes = maderecords::Small();
    // Cut off just behind the head or a group of the file, what is left is whole.
    std::vector<std::size_t> whole;
    for (std::size_t n = 0; n < bytes.size();)
    {
        const std::size_t size = bytes[n + 4] | bytes[n + 5] << 8 | bytes[n + 6] << 16;
        n += size + (n == 0 ? 20 : 0); // Only a group counts its own head.
        whole.push_back(n);
    }
    CHECK_EQ(whole.back(), bytes.size());
    // The long field takes most of the file: past it in larger steps.
    for (std::size_t n = 0; n < bytes.size(); n += n > 2000 && n + 3000 < bytes.size() ? 97 : 1)
    {
        const Bytes less(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(n));
        std::string error;
        const bool opens = Open(less, error) != nullptr;
        const bool isWhole = std::find(whole.begin(), whole.end(), n) != whole.end();
        if (opens != isWhole || (!opens && error.empty()))
            CHECK_EQ(n, bytes.size());
    }
}

TEST_CASE("records: the number of records in the head does not count")
{
    using namespace maderecords;
    const Bytes group = Group(0, 0, {Record("STAT", 1, {})});
    for (const std::uint32_t promised : {0u, 1u, 2u, 1000000u, 0xFFFFFFFFu})
    {
        std::string error;
        const Bytes bytes = Join({HeadOf(promised), group}); // Stays as long as the records.
        const auto records = Open(bytes, error);
        REQUIRE(records != nullptr);
        CHECK_EQ(records->Files()[0].promised, promised);
        Base base;
        CHECK(records->ReadBase(1, base, error));
    }
    // What runs past the end is refused, also when the number is right.
    Bytes cut = Join({HeadOf(2), group});
    cut.pop_back();
    std::string error;
    CHECK(Open(cut, error) == nullptr);
    CHECK(!error.empty());
}

TEST_CASE("records: any byte changed gives an answer")
{
    const Bytes bytes = maderecords::Small();
    int opened = 0;
    for (std::size_t i = 0; i < bytes.size(); i += i > 1300 && i + 2200 < bytes.size() ? 997 : 1)
        for (const int by : {1, 0x80, 0xFF})
        {
            Bytes other = bytes;
            other[i] = static_cast<std::uint8_t>(other[i] ^ by);
            std::string error;
            const auto records = Open(other, error);
            if ((records == nullptr) == error.empty())
                CHECK_EQ(i, bytes.size());
            if (records == nullptr)
                continue;
            ++opened;
            CHECK(Everything(*records).find("not finite") == std::string::npos);
        }
    CHECK(opened > 100);
}

TEST_CASE("records: says what is wrong")
{
    using namespace maderecords;
    const auto error = [](const Bytes& bytes)
    {
        std::string text;
        CHECK(Open(bytes, text) == nullptr);
        return text;
    };
    const Bytes head = HeadOf(0);
    const std::string end = "G.esm, byte " + std::to_string(head.size());
    CHECK_EQ(error({}), "G.esm, byte 0: the file is empty");
    CHECK_EQ(error(Record("STAT", 1, {})), "G.esm, byte 0: the file does not begin with its head");
    CHECK_EQ(error(Group(0, 0, {})), "G.esm, byte 0: the file does not begin with its head");
    CHECK_EQ(error(Join({head, head})), end + ": the file has more than one head");
    CHECK_EQ(error(Join({head, Group(5, 6, {})})), end + ": things without the room that they are in");
    CHECK_EQ(error(Join({head, Bytes(7)})), end + ": too few bytes for a record");
    Bytes inside = Group(0, 0, {});
    for (int i = 0; i < 40; ++i)
        inside = Group(0, 0, {inside});
    CHECK(error(Join({head, inside})).find("too many groups in each other") != std::string::npos);
    CHECK_EQ(error(Join({head, Record("CELL", 1, Bytes(3))})), end + ": the fields of this record are damaged");
    // A field that is one byte too long, up to exactly the end of the record.
    Bytes field = Field("EDID", Bytes{});
    field[4] = 1;
    CHECK_EQ(error(Join({head, Record("CELL", 1, field)})), end + ": the fields of this record are damaged");
}

TEST_CASE("records: several threads at once")
{
    const Bytes bytes = maderecords::Small();
    std::string error;
    const auto records = Open(bytes, error);
    REQUIRE(records != nullptr);
    const std::string expected = Everything(*records);
    std::atomic<int> wrong{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < 6; ++t)
        threads.emplace_back(
            [&]
            {
                for (int i = 0; i < 100; ++i)
                    wrong += Everything(*records) != expected;
            });
    for (std::thread& thread : threads)
        thread.join();
    CHECK_EQ(wrong.load(), 0);
}

TEST_CASE("records: the turn of a thing as a matrix")
{
    constexpr float QUARTER = 1.57079633f;
    const auto is = [](const std::array<float, 3>& turn, const std::array<std::array<int, 3>, 3>& rows)
    {
        const auto matrix = MatrixOf(turn);
        for (std::size_t i = 0; i < 3; ++i)
            for (std::size_t j = 0; j < 3; ++j)
                if (std::fabs(matrix[i][j] - static_cast<float>(rows[i][j])) > 1e-6f)
                    return false;
        return true;
    };
    CHECK(is({0, 0, 0}, {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}}));
    // Seen from above a quarter to the right: what pointed to the north, y, points to the east, x.
    CHECK(is({0, 0, QUARTER}, {{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}}));
    // First about z: north goes to the east and then stays there about x. Up goes to the north about x.
    CHECK(is({QUARTER, 0, QUARTER}, {{{0, 1, 0}, {0, 0, 1}, {1, 0, 0}}}));
    // First about z, then about y: north goes to the east and then up.
    CHECK(is({0, QUARTER, QUARTER}, {{{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}}}));
}
