// Walks all files and lays their records over each other. The rules are in records/BEHAVIOUR.md.
#include "Table.h"

#include <cmath>
#include <set>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

namespace septim::records
{
namespace
{
using files::F32;
using files::U32;

enum GroupType : std::uint32_t
{
    GROUP_LANDS = 4, // A block of lands, and a part of one.
    GROUP_LANDS_PART = 5,
    GROUP_ROOM = 6,
    GROUP_LOOSE = 9
};

bool IsThing(Kind kind) { return kind == Letters("REFR") || kind == Letters("ACHR") || kind == Letters("ACRE"); }
bool IsInRoom(Kind kind) { return IsThing(kind) || kind == Letters("LAND") || kind == Letters("PGRD"); }

// The kinds that can be asked by name.
bool TellsName(Kind kind)
{
    return kind == Letters("RACE") || kind == Letters("GLOB") || kind == Letters("WRLD") || kind == Letters("CELL") ||
           kind == Letters("SOUN") || kind == Letters("QUST") || kind == Letters("DIAL");
}

// The game has 21 skills, and a file cannot add one.
bool IsSkill(Id id) { return id >= 0x3D && id <= 0x51; }

// The value of a setting from its field. False when it is none.
bool ValueOf(const std::string& name, const Field& field, Setting& setting)
{
    const char type = name.empty() ? '\0' : SmallLetter(name[0]);
    if (type == 's')
        setting.value = TextOf(field);
    else if (type == 'i' && field.size == 4)
        setting.value = static_cast<std::int32_t>(U32(field.bytes));
    else if (type == 'f' && field.size == 4 && std::isfinite(F32(field.bytes)))
        setting.value = F32(field.bytes);
    else
        return false;
    return true;
}

class Filling
{
public:
    Filling(Records::Table& all, std::string& why) : table(all), error(why) {}

    bool Files(const std::vector<DataFile>& order);
    bool Walk(std::uint8_t file);
    void SetSettings(const std::vector<Setting>& known);
    void LayOver();
    bool Index();

private:
    struct Noted
    {
        std::uint8_t file;
        std::uint32_t place;
        Note note;
    };

    bool WalkRecord(const Head& head, bool later);
    bool TakeSetting(const Head& head);
    bool HasPlace(const Row& row, const Note& note);
    bool NoteOf(const Row& row, FormReader& reader, Note& note);

    Records::Table& table;
    std::string& error;
    std::unordered_map<std::string, Setting> settings; // By the name in small letters.
    bool onlyKnown = false;
    std::vector<Noted> notes; // In the order of the files.
    // Magic effects by their name of four letters: the number of the last one that has it, and all rows of them.
    std::unordered_map<std::string, Id> effects;
    std::vector<std::pair<std::size_t, std::string>> effectRows;
    // Rooms and lands that were made, and the places that are taken: the world, whether it is for what is always there
    // in that, and which land.
    std::unordered_set<Id> made;
    std::set<std::tuple<Id, bool, std::int32_t, std::int32_t>> places;

    // Of the file that is walked.
    std::uint8_t file = 0;
    Window* window = nullptr;
    Fields fields;
    bool anyRoom = false, keeper = false;
    bool counts = true;                // The last room or land; else nothing that lies in it does.
    Id room = 0, world = 0, topic = 0; // The last of each.
};

bool Filling::Files(const std::vector<DataFile>& order)
{
    if (order.empty() || order.size() > MOST_FILES)
    {
        error = order.empty() ? "no files" : "too many files";
        return false;
    }
    std::vector<FileHead> heads(order.size());
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        FileOn one;
        one.name = order[i].name;
        if (!ReadHead(order[i].source, heads[i], error))
            return FailIn(one, error);
        one.master = heads[i].master;
        one.promised = heads[i].promised;
        table.files.push_back(std::move(one));
        table.sources.push_back(order[i].source);
    }
    for (std::size_t i = 0; i < order.size(); ++i)
        for (const std::string& name : heads[i].buildsOn)
        {
            const std::string small = SmallLetters(name);
            const auto found = std::find_if(table.files.begin(), table.files.end(),
                                            [&](const FileOn& one) { return SmallLetters(one.name) == small; });
            if (found == table.files.end())
            {
                error = order[i].name + " builds on " + name + ", which is not on";
                return false;
            }
            table.files[i].buildsOn.push_back(static_cast<std::uint8_t>(found - table.files.begin()));
        }
    return true;
}

bool Filling::Walk(std::uint8_t which)
{
    file = which;
    FileOn& on = table.files[file];
    const files::Source& source = table.sources[file];
    Window bytes(source, 1 << 18);
    window = &bytes;
    anyRoom = keeper = false;
    counts = true;
    room = world = topic = 0;
    // Twenty bytes is the least that a record takes.
    if (on.master)
        table.later.reserve(table.later.size() +
                            std::min<std::size_t>(on.promised, static_cast<std::size_t>(source.size / HEAD)));
    const auto see = [&](const Head& head, const auto& around)
    {
        if (head.kind == Letters("GRUP"))
        {
            ++on.groups;
            if (head.type != GROUP_ROOM)
                return true;
            if (!anyRoom)
                return Fail(error, head.place, "things without the room that they are in");
            if (on.master && counts)
                table.groups.push_back({room, head.place, head.size, file});
            return true;
        }
        Count(table.kinds, head.kind);
        if ((head.place == 0) != (head.kind == Letters("TES4")))
            return Fail(error, head.place, "the file has more than one head");
        if (head.place == 0)
            return true;
        ++on.records;
        // What a master has in a room or a land is read when the player comes there. A plug-in is read whole.
        bool later = false;
        if (on.master)
            for (const auto& one : around)
                later = later || one.head.type == GROUP_LANDS || one.head.type == GROUP_LANDS_PART ||
                        one.head.type == GROUP_LOOSE;
        return WalkRecord(head, later);
    };
    return GoPast(bytes, 0, static_cast<std::uint32_t>(source.size), error, see) || FailIn(on, error);
}

bool Filling::WalkRecord(const Head& head, bool later)
{
    Row row{table.NumberOfRecord(file, head.id), head.place, head.flags, 0, head.kind, file, false};
    // What comes behind belongs to these, also when they do not count themselves.
    const bool isRoom = head.kind == Letters("CELL");
    if (isRoom)
    {
        room = row.id;
        anyRoom = true;
    }
    else if (head.kind == Letters("WRLD"))
        world = row.id;
    else if (head.kind == Letters("DIAL"))
        topic = row.id;
    row.belongs = IsInRoom(head.kind)                      ? room
                  : isRoom || head.kind == Letters("ROAD") ? world
                  : head.kind == Letters("INFO")           ? topic
                                                           : 0;
    Note note;
    // Whether it has to be read now: a thing only when it stands with those of a whole world.
    const bool effect = head.kind == Letters("MGEF");
    bool noted = TellsName(head.kind) || effect || (IsThing(head.kind) && keeper);
    if (noted)
    {
        if (!fields.Open(*window, head, error))
            return false;
        Field field;
        while (fields.Next(field))
            Take(note, head.kind, field.kind, field.bytes, field.size);
        if (!fields.Good())
            return Fail(error, head.place, FIELDS_DAMAGED);
    }
    if (isRoom)
    {
        keeper = !note.inside && (head.flags & FORM_ALWAYS) != 0;
        counts = (head.flags & SKIPPED) != 0 || HasPlace(row, note);
    }
    if ((head.flags & SKIPPED) != 0)
        return true;
    if (!counts && (isRoom || IsInRoom(head.kind)))
    {
        ++table.refused;
        return true;
    }
    if (head.kind == Letters("GMST"))
        return TakeSetting(head);
    if (row.id == 0 || (head.kind == Letters("SKIL") && !IsSkill(row.id)))
    {
        ++table.refused;
        return true;
    }
    if (effect && !note.name.empty())
    {
        std::string name = SmallLetters(note.name);
        effects[name] = row.id;
        effectRows.emplace_back(table.start.size(), std::move(name));
    }
    if (noted && !effect)
        notes.push_back({file, head.place, std::move(note)});
    (later ? table.later : table.start).push_back(row);
    return true;
}

// Of two new lands at one place in a world the first one stays, and so does the first room for what is always there in
// that world. Another record of a land that is there already is no new one.
bool Filling::HasPlace(const Row& row, const Note& note)
{
    if (made.count(row.id) != 0 || (row.flags & PARTIAL) != 0)
        return true;
    const Id its = row.belongs != 0 ? row.belongs : TAMRIEL;
    if (!note.inside && keeper && !places.emplace(its, true, 0, 0).second)
        return false;
    if (!note.inside && !keeper && note.hasPlace && !places.emplace(its, false, note.x, note.y).second)
        return false;
    made.insert(row.id);
    return true;
}

bool Filling::TakeSetting(const Head& head)
{
    if ((head.flags & FORM_DELETED) != 0)
        return true;
    if (!fields.Open(*window, head, error))
        return false;
    Setting setting;
    bool good = false;
    Field field;
    while (fields.Next(field))
        if (field.kind == Letters("EDID"))
            setting.name = TextOf(field);
        else if (field.kind == Letters("DATA"))
            good = ValueOf(setting.name, field, setting);
    if (!fields.Good())
        return Fail(error, head.place, FIELDS_DAMAGED);
    if (!good)
        return true;
    const std::string small = SmallLetters(setting.name);
    const auto found = settings.find(small);
    if (found != settings.end())
        found->second.value = std::move(setting.value);
    else if (!onlyKnown)
        settings.emplace(small, std::move(setting));
    return true;
}

void Filling::SetSettings(const std::vector<Setting>& known)
{
    onlyKnown = !known.empty();
    for (const Setting& one : known)
        settings.emplace(SmallLetters(one.name), one);
}

// Makes one row of all records with the same number.
void Filling::LayOver()
{
    std::vector<Row>& start = table.start;
    // There is one effect for each name, with the number of the last record. The numbers before that are no forms.
    for (const auto& [row, name] : effectRows)
        start[row].id = effects.at(name);
    std::sort(start.begin(), start.end(),
              [](const Row& a, const Row& b)
              { return std::tie(a.id, a.file, a.place) < std::tie(b.id, b.file, b.place); });
    std::size_t out = 0;
    More more;
    for (std::size_t i = 0; i < start.size();)
    {
        const Id id = start[i].id;
        bool there = false;
        Row form{};
        more.id = id;
        more.files.clear();
        more.layers.clear();
        for (; i < start.size() && start[i].id == id; ++i)
        {
            const Row row = start[i];
            const bool master = table.files[row.file].master, partial = (row.flags & PARTIAL) != 0;
            if (there ? row.kind != form.kind : partial)
            {
                ++table.refused;
                continue;
            }
            const std::uint32_t kept = form.flags & FORM_MASTER;
            // One that is deleted keeps what it was. The fields that its record has are laid over that like a part; but
            // of a thing in a room nobody looks at them.
            if (there && (row.flags & FORM_DELETED) != 0)
            {
                if (!IsThing(row.kind))
                    more.layers.push_back({row.place, row.file, false});
            }
            else
            {
                form = row;
                if (!partial && !KeepsAny(row.kind))
                    more.layers.clear();
                more.layers.push_back({row.place, row.file, !partial});
            }
            there = true;
            form.flags = (row.flags & ~PARTIAL) | kept;
            if (master || form.kind == Letters("CELL"))
                form.flags |= FORM_MASTER;
            if (master)
                more.files.clear();
            if (more.files.empty() || more.files.back() != row.file)
                more.files.push_back(row.file);
        }
        if (!there)
            continue;
        form.more = more.files.size() > 1 || more.layers.size() > 1 || more.files[0] != form.file;
        if (form.more)
            table.more.push_back(more);
        start[out++] = form;
    }
    start.resize(out);
    start.shrink_to_fit();

    // Of these the first one that is made stays. The last master goes first, and before all goes what is there at the
    // start.
    std::vector<Row>& later = table.later;
    std::sort(later.begin(), later.end(),
              [](const Row& a, const Row& b) {
                  return a.id != b.id ? a.id < b.id : a.file != b.file ? a.file > b.file : a.place > b.place;
              });
    out = 0;
    auto first = start.begin();
    for (const Row& row : later)
    {
        while (first != start.end() && first->id < row.id)
            ++first;
        if ((first != start.end() && first->id == row.id) || (out != 0 && later[out - 1].id == row.id))
            continue;
        if ((row.flags & PARTIAL) != 0)
        {
            ++table.refused;
            continue;
        }
        later[out] = row;
        later[out++].flags |= FORM_MASTER;
    }
    later.resize(out);
}

// What was read of it while its file was walked, or, when it is put together from more records, all of it.
bool Filling::NoteOf(const Row& row, FormReader& reader, Note& note)
{
    if (!row.more)
    {
        const auto key = std::make_pair(row.file, row.place);
        const auto found = std::partition_point(
            notes.begin(), notes.end(), [&key](const Noted& one) { return std::make_pair(one.file, one.place) < key; });
        if (found != notes.end() && found->file == row.file && found->place == row.place)
        {
            note = std::move(found->note);
            return true;
        }
    }
    note = Note();
    if (!reader.Read(row, error))
        return false;
    for (const FormReader::One& field : reader.fields)
        Take(note, row.kind, field.kind, field.bytes, field.size);
    return true;
}

bool Filling::Index()
{
    FormReader reader(table, 4096);
    Note note;
    std::vector<std::uint32_t> landOrder;
    const auto addRoom = [&](Row& row)
    {
        if (!NoteOf(row, reader, note))
            return false;
        // A land without a world goes to Tamriel.
        row.belongs = note.inside ? 0 : row.belongs != 0 ? row.belongs : TAMRIEL;
        RoomPlace one;
        one.id = row.id;
        one.inside = note.inside;
        one.world = row.belongs;
        one.hasPlace = !note.inside && note.hasPlace;
        one.x = one.hasPlace ? note.x : 0;
        one.y = one.hasPlace ? note.y : 0;
        one.keeper = !note.inside && (row.flags & FORM_ALWAYS) != 0;
        if (!note.name.empty())
            table.names.push_back({SmallLetters(note.name), row.id, row.kind, row.file, row.place});
        one.editorName = std::move(note.name);
        table.rooms.push_back(std::move(one));
        return true;
    };
    // Both are sorted by number.
    const auto isRoom = [](const Row& row) { return row.kind == Letters("CELL"); };
    auto a = std::find_if(table.start.begin(), table.start.end(), isRoom);
    auto b = std::find_if(table.later.begin(), table.later.end(), isRoom);
    while (a != table.start.end() || b != table.later.end())
    {
        const bool first = b == table.later.end() || (a != table.start.end() && a->id < b->id);
        if (!addRoom(first ? *a : *b))
            return false;
        if (first)
            a = std::find_if(a + 1, table.start.end(), isRoom);
        else
            b = std::find_if(b + 1, table.later.end(), isRoom);
    }
    table.rooms.shrink_to_fit();

    for (std::size_t i = 0; i < table.rooms.size(); ++i)
        if (const RoomPlace& one = table.rooms[i]; one.hasPlace && !one.keeper)
            table.lands.push_back({one.world, one.x, one.y, static_cast<std::uint32_t>(i)});
    const auto read = [&](const Spot& spot)
    {
        const Row* const row = table.Find(table.rooms[spot.what].id);
        return std::make_pair(row->file, row->place);
    };
    std::sort(table.lands.begin(), table.lands.end(),
              [&](const Spot& p, const Spot& q)
              {
                  const auto left = std::tie(p.world, p.x, p.y), right = std::tie(q.world, q.x, q.y);
                  return left != right ? left < right : read(p) < read(q);
              });

    std::vector<std::pair<Kind, Id>> byKind;
    byKind.reserve(table.start.size());
    for (Row& row : table.start)
    {
        byKind.emplace_back(row.kind, row.id);
        if (IsInRoom(row.kind))
        {
            const RoomPlace* const in = table.FindRoom(row.belongs);
            if (in == nullptr)
            {
                row.belongs = 0;
                continue;
            }
            table.inRooms.push_back({row.belongs, row.id});
            if (!in->keeper || !IsThing(row.kind))
                continue;
            if (!NoteOf(row, reader, note))
                return false;
            if (note.hasPlace)
                table.always.push_back({in->world, note.x, note.y, row.id});
        }
        else if (TellsName(row.kind) && row.kind != Letters("CELL"))
        {
            if (!NoteOf(row, reader, note))
                return false;
            if (!note.name.empty())
                table.names.push_back({SmallLetters(note.name), row.id, row.kind, row.file, row.place});
        }
    }
    std::sort(byKind.begin(), byKind.end());
    table.byKind.reserve(byKind.size());
    for (const auto& one : byKind)
        table.byKind.push_back(one.second);
    std::stable_sort(table.inRooms.begin(), table.inRooms.end(),
                     [](const InRoom& p, const InRoom& q) { return p.room < q.room; });
    std::sort(table.always.begin(), table.always.end(),
              [](const Spot& p, const Spot& q)
              { return std::tie(p.world, p.x, p.y, p.what) < std::tie(q.world, q.x, q.y, q.what); });
    std::stable_sort(table.groups.begin(), table.groups.end(),
                     [](const Group& p, const Group& q) { return p.room < q.room; });
    std::sort(table.names.begin(), table.names.end(),
              [](const Named& p, const Named& q)
              { return std::tie(p.name, p.file, p.place) < std::tie(q.name, q.file, q.place); });

    std::vector<std::pair<std::string, Setting>> sorted(settings.begin(), settings.end());
    std::sort(sorted.begin(), sorted.end(), [](const auto& p, const auto& q) { return p.first < q.first; });
    for (auto& one : sorted)
        table.settings.push_back(std::move(one.second));
    return true;
}
} // namespace

void Take(Note& note, Kind form, Kind field, const std::uint8_t* bytes, std::uint32_t size)
{
    if (field == Letters("EDID"))
        note.name = TextOf({field, bytes, size});
    else if (form == Letters("CELL") && field == Letters("DATA") && size == 1)
        note.inside = (bytes[0] & 1) != 0;
    else if (form == Letters("CELL") && field == Letters("XCLC") && size == 8)
    {
        note.x = static_cast<std::int32_t>(U32(bytes));
        note.y = static_cast<std::int32_t>(U32(bytes + 4));
        note.hasPlace = true;
    }
    else if (IsThing(form) && field == Letters("DATA") && size == 24)
    {
        const float x = std::floor(F32(bytes) / LAND_SIZE), y = std::floor(F32(bytes + 4) / LAND_SIZE);
        constexpr float FAR = 1e6f; // A number that is not finite fails too.
        note.hasPlace = std::fabs(x) < FAR && std::fabs(y) < FAR;
        note.x = note.hasPlace ? static_cast<std::int32_t>(x) : 0;
        note.y = note.hasPlace ? static_cast<std::int32_t>(y) : 0;
    }
}

bool Fill(Records::Table& table, const std::vector<DataFile>& order, const std::vector<Setting>& known,
          std::string& error)
{
    Filling filling(table, error);
    if (!filling.Files(order))
        return false;
    filling.SetSettings(known);
    for (std::size_t i = 0; i < order.size(); ++i)
        if (!filling.Walk(static_cast<std::uint8_t>(i)))
            return false;
    filling.LayOver();
    return filling.Index();
}
} // namespace septim::records
