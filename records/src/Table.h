// What Records keeps: where every form stands in the files, and no more of what it says than is needed to find it.
#ifndef SEPTIM_RECORDS_TABLE_H
#define SEPTIM_RECORDS_TABLE_H

#include "Walk.h"
#include "septim/records/Records.h"

#include <new>

namespace septim::records
{
constexpr std::uint32_t PARTIAL = 0x4000; // Flags of a record.
constexpr std::uint32_t SKIPPED = 0x1000;
constexpr const char* FIELDS_DAMAGED = "the fields of this record are damaged";

struct Row
{
    Id id;
    std::uint32_t place; // Of the last record that says something, and its file.
    std::uint32_t flags;
    Id belongs;
    Kind kind;
    std::uint8_t file;
    bool more; // It is also in Table::more.
};

// A record that says something about a form: all of it, or a part that is laid over the ones before.
struct Layer
{
    std::uint32_t place;
    std::uint8_t file;
    bool whole;
};

// Whether a form keeps this field when a later record of all of it leaves it out.
constexpr bool Keeps(Kind form, Kind field)
{
    return (form == Letters("GLOB") && field == Letters("FLTV")) ||
           (form == Letters("CELL") && field == Letters("XCLR")) ||
           (form == Letters("WRLD") && (field == Letters("NAM0") || field == Letters("NAM9"))) ||
           ((form == Letters("REFR") || form == Letters("ACHR") || form == Letters("ACRE")) &&
            field == Letters("NAME"));
}
constexpr bool KeepsAny(Kind form)
{
    return form == Letters("GLOB") || form == Letters("CELL") || form == Letters("WRLD") || form == Letters("REFR") ||
           form == Letters("ACHR") || form == Letters("ACRE");
}

// Of the few forms that stand in more than one record.
struct More
{
    Id id;
    std::vector<std::uint8_t> files;
    std::vector<Layer> layers;
};

// The group behind a room of a master. Its loose things are read when they are asked for.
struct Group
{
    Id room;
    std::uint32_t place, length;
    std::uint8_t file;
};

struct Named
{
    std::string name; // In small letters.
    Id id;
    Kind kind;
    std::uint8_t file;
    std::uint32_t place;
};

struct Spot
{
    Id world;
    std::int32_t x, y;
    std::uint32_t what; // The place of a room in `rooms`, or the number of a thing.
};

struct InRoom
{
    Id room, form;
};

struct Records::Table
{
    std::vector<FileOn> files;
    std::vector<files::Source> sources;
    std::vector<Row> start, later; // By number. What is in the one is not in the other.
    std::vector<More> more;        // By number.
    std::vector<Id> byKind;        // Of `start`, by kind and then by number.
    std::vector<InRoom> inRooms;   // Of `start`, by room and then by number.
    std::vector<Group> groups;     // By room, then in the order of the files.
    std::vector<RoomPlace> rooms;  // By number.
    std::vector<Spot> lands;       // By world and place.
    std::vector<Spot> always;      // Things that are always there, by the land that they stand on.
    std::vector<Named> names;      // By name, and then as they were read.
    std::vector<Setting> settings; // By name in small letters.
    std::vector<Counted> kinds;
    std::uint32_t refused = 0;

    const Row* Find(Id id) const noexcept;
    const RoomPlace* FindRoom(Id id) const noexcept;
    Some<InRoom> In(Id room) const noexcept;
    // Of the record itself, and of a number in one of its fields.
    Id NumberOfRecord(std::uint8_t file, std::uint32_t number) const noexcept;
    Id NumberIn(std::uint8_t file, std::uint32_t number) const noexcept
    {
        return number < 0x800 ? number : NumberOfRecord(file, number);
    }
};

// The rows in `all`, sorted by Key, whose Key is `key`.
template <class T, class Value, class Key> Some<T> EqualIn(const std::vector<T>& all, const Value& key, const Key& of)
{
    const auto from = std::partition_point(all.begin(), all.end(), [&](const T& one) { return of(one) < key; });
    const auto to = std::partition_point(from, all.end(), [&](const T& one) { return !(key < of(one)); });
    return {all.data() + (from - all.begin()), static_cast<std::size_t>(to - from)};
}

// Reads what forms say, one after the other. The fields of one stay until the next is read.
class FormReader
{
public:
    // `about` bytes of a file are read at a time.
    FormReader(const Records::Table& all, std::size_t about) : table(all), much(about), windows(all.files.size()) {}

    bool Read(const Row& row, std::string& error);

    struct One
    {
        Kind kind;
        const std::uint8_t* bytes;
        std::uint32_t size;
        std::uint8_t file;
    };
    std::vector<One> fields;

    Id Number(const One& field, std::size_t at = 0) const
    {
        return table.NumberIn(field.file, files::U32(field.bytes + at));
    }
    Window& Of(std::uint8_t file);

private:
    struct Kept
    {
        Kind kind;
        std::uint8_t file;
        std::vector<std::uint8_t> bytes;
    };
    bool ReadRecord(std::uint8_t file, std::uint32_t place, std::string& error);
    bool ReadLayers(const Row& row, const std::vector<Layer>& layers, std::string& error);
    bool Same(const Kept& a, const Kept& b, std::size_t at) const;

    const Records::Table& table;
    std::size_t much;
    std::vector<std::unique_ptr<Window>> windows;
    Fields record;
    std::vector<Kept> kept;
};

// What finding a form needs of what it says.
struct Note
{
    std::string name;
    bool inside = false, hasPlace = false;
    std::int32_t x = 0, y = 0; // In lands.
};
void Take(Note& note, Kind form, Kind field, const std::uint8_t* bytes, std::uint32_t size);

struct FileHead
{
    bool master = false;
    float version = 1;
    std::uint32_t promised = 0;
    std::vector<std::string> buildsOn;
};
bool ReadHead(const files::Source& source, FileHead& head, std::string& error);

// All of it. False with the reason in `error`.
bool Fill(Records::Table& table, const std::vector<DataFile>& order, const std::vector<Setting>& known,
          std::string& error);

inline bool FailIn(const FileOn& file, std::string& error)
{
    error = file.name + ", " + error;
    return false;
}

inline char SmallLetter(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }
inline std::string SmallLetters(std::string_view text)
{
    std::string small(text);
    std::transform(small.begin(), small.end(), small.begin(), SmallLetter);
    return small;
}
std::string Hex(Id id);

// Runs what may ask for memory.
template <class Work> bool Guarded(std::string& error, const Work& work) noexcept
{
    try
    {
        error.clear();
        return work();
    }
    catch (const std::bad_alloc&)
    {
        error = "no memory";
        return false;
    }
}
} // namespace septim::records

#endif
