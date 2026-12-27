#include "septim/records/Records.h"

#include "Table.h"

#include <cmath>
#include <tuple>

namespace septim::records
{
namespace
{
using files::F32;
using files::U32;

bool Finite(const float* values, std::size_t n)
{
    return std::all_of(values, values + n, [](float v) { return std::isfinite(v); });
}

bool Triple(const std::uint8_t* p, std::array<float, 3>& to)
{
    to = {F32(p), F32(p + 4), F32(p + 8)};
    return Finite(to.data(), 3);
}

std::optional<RoomLight> LightOf(const std::uint8_t* p)
{
    RoomLight light;
    light.ambient = {p[0], p[1], p[2]};
    light.sun = {p[4], p[5], p[6]};
    light.fog = {p[8], p[9], p[10]};
    light.fogNear = F32(p + 12);
    light.fogFar = F32(p + 16);
    light.turnFlat = static_cast<std::int32_t>(U32(p + 20));
    light.turnUp = static_cast<std::int32_t>(U32(p + 24));
    light.sunFade = F32(p + 28);
    light.fogEnd = F32(p + 32);
    const float values[] = {light.fogNear, light.fogFar, light.sunFade, light.fogEnd};
    return Finite(values, 4) ? std::optional<RoomLight>(light) : std::nullopt;
}

// Of 32 bytes, or of 24 without the falloff and the view.
Lamp LampOf(const FormReader::One& field)
{
    const std::uint8_t* const p = field.bytes;
    Lamp lamp;
    lamp.seconds = static_cast<std::int32_t>(U32(p));
    lamp.radius = U32(p + 4);
    lamp.colour = {p[8], p[9], p[10]};
    lamp.flags = U32(p + 12);
    if (field.size >= 32)
    {
        const float values[] = {F32(p + 16), F32(p + 20)};
        if (Finite(values, 2))
        {
            lamp.falloff = values[0];
            lamp.view = values[1];
        }
    }
    return lamp;
}

// Gives whether the thing is whole.
bool TakeThing(const FormReader& reader, const Row& row, Thing& thing, std::vector<Counted>& skipped)
{
    thing = Thing();
    thing.id = row.id;
    thing.flags = row.flags;
    thing.off = (row.flags & FORM_STARTS_OFF) != 0;
    thing.what = row.kind == Letters("REFR")   ? What::Object
                 : row.kind == Letters("ACHR") ? What::Person
                                               : What::Creature;
    bool placed = false;
    for (const FormReader::One& field : reader.fields)
    {
        const std::uint8_t* const p = field.bytes;
        if (field.kind == Letters("NAME") && field.size == 4)
            thing.base = reader.Number(field);
        else if (field.kind == Letters("DATA") && field.size == 24)
        {
            const bool place = Triple(p, thing.place), turn = Triple(p + 12, thing.turn);
            placed = place && turn;
        }
        else if (field.kind == Letters("XSCL") && field.size == 4)
        {
            const float size = F32(p);
            thing.size = std::isfinite(size) && size > 0 ? size : 1;
        }
        else if (field.kind == Letters("XESP") && field.size == 8)
        {
            thing.follows = reader.Number(field);
            thing.against = (p[4] & 1) != 0;
        }
        else if (field.kind == Letters("XTEL") && field.size == 28)
        {
            Exit exit;
            exit.door = reader.Number(field);
            const bool place = Triple(p + 4, exit.place), turn = Triple(p + 16, exit.turn);
            if (place && turn)
                thing.exit = exit;
        }
        else if (field.kind == Letters("XLOC") && (field.size == 12 || field.size == 16))
            thing.lock = Lock{p[0], reader.Number(field, 4), (p[field.size - 4] & 4) != 0};
        else if (field.kind == Letters("XOWN") && field.size == 4)
            thing.owner = reader.Number(field);
        else if (field.kind == Letters("XGLB") && field.size == 4)
            thing.ownerGlobal = reader.Number(field);
        else if (field.kind == Letters("XRNK") && field.size == 4)
            thing.ownerRank = static_cast<std::int32_t>(U32(p));
        else if (field.kind == Letters("XCNT") && field.size == 4)
            thing.count = std::max(1, static_cast<std::int32_t>(U32(p)));
        else if (field.kind == Letters("ONAM"))
            thing.open = true;
        else
            Count(skipped, field.kind);
    }
    return placed;
}

// Whether a thing that follows another one starts off. In a row of them each looks at the one before it, as that one
// came out; the one that follows nothing says it with its flag. So does one that comes back to itself, and one that
// follows what is not there. One that is deleted still says it with the flag of its last record, but follows nothing.
bool StartsOff(const Records::Table& table, FormReader& reader, const Thing& thing, bool& off, std::string& error)
{
    std::vector<Id> before{thing.id};
    Id next = thing.follows;
    bool against = thing.against;
    off = (thing.flags & FORM_STARTS_OFF) != 0;
    while (next != 0 && std::find(before.begin(), before.end(), next) == before.end())
    {
        const Row* const row = table.Find(next);
        if (row == nullptr)
            break;
        if (!reader.Read(*row, error))
            return false;
        before.push_back(next);
        off = ((row->flags & FORM_STARTS_OFF) != 0) != against;
        next = 0;
        if ((row->flags & FORM_DELETED) != 0)
            break;
        for (const FormReader::One& field : reader.fields)
            if (field.kind == Letters("XESP") && field.size == 8)
            {
                next = reader.Number(field);
                against = against != ((field.bytes[4] & 1) != 0);
            }
    }
    return true;
}

bool IsThing(Kind kind) { return kind == Letters("REFR") || kind == Letters("ACHR") || kind == Letters("ACRE"); }

// What the player can pick up. A lamp says so itself.
bool CanBeTaken(Kind kind)
{
    constexpr Kind KINDS[] = {Letters("ALCH"), Letters("AMMO"), Letters("APPA"), Letters("ARMO"),
                              Letters("BOOK"), Letters("CLOT"), Letters("INGR"), Letters("KEYM"),
                              Letters("MISC"), Letters("SGST"), Letters("SLGM"), Letters("WEAP")};
    return std::find(std::begin(KINDS), std::end(KINDS), kind) != std::end(KINDS);
}

bool NoForm(std::string& error, const char* what, Id id)
{
    error = std::string("no ") + what + " " + Hex(id);
    return false;
}

// What is in a room, those of the first file first and each file in its own order. `see` gets a row.
bool InRoomOf(const Records::Table& table, const RoomPlace& room, FormReader& reader, std::vector<const Row*>& all,
              std::string& error)
{
    all.clear();
    for (const InRoom& one : table.In(room.id))
        all.push_back(table.Find(one.form));
    if (!room.keeper && room.hasPlace)
    {
        const auto spots = EqualIn(table.always, std::make_tuple(room.world, room.x, room.y),
                                   [](const Spot& spot) { return std::make_tuple(spot.world, spot.x, spot.y); });
        for (const Spot& one : spots)
            all.push_back(table.Find(one.what));
    }
    for (const Group& group : EqualIn(table.groups, room.id, [](const Group& one) { return one.room; }))
    {
        const auto see = [&](const Head& head, const auto&)
        {
            if (head.kind == Letters("GRUP"))
                return true;
            // Not when another record of the same number counts.
            const Row* const row = table.Find(table.NumberOfRecord(group.file, head.id));
            if (row != nullptr && row->file == group.file && row->place == head.place)
                all.push_back(row);
            return true;
        };
        if (!GoPast(reader.Of(group.file), group.place, group.place + group.length, error, see))
            return FailIn(table.files[group.file], error);
    }
    std::sort(all.begin(), all.end(),
              [](const Row* a, const Row* b) { return std::tie(a->file, a->place) < std::tie(b->file, b->place); });
    all.erase(std::unique(all.begin(), all.end()), all.end());
    return true;
}
} // namespace

std::string Text(Kind kind)
{
    std::string text;
    for (int i = 0; i < 4; ++i)
        text += static_cast<char>(kind >> (8 * i) & 0xFF);
    return text;
}

std::string Hex(Id id)
{
    std::string text(8, '0');
    for (std::size_t i = 0; i < 8; ++i)
        text[i] = "0123456789ABCDEF"[id >> (28 - 4 * i) & 0xF];
    return text;
}

Records::Records(std::unique_ptr<const Table> all) noexcept : table(std::move(all)) {}
Records::~Records() = default;

std::unique_ptr<const Records> Records::Open(const std::vector<DataFile>& order, const std::vector<Setting>& known,
                                             std::string& error) noexcept
{
    std::unique_ptr<const Records> records;
    const auto work = [&]
    {
        auto table = std::make_unique<Table>();
        if (!Fill(*table, order, known, error))
            return false;
        records.reset(new Records(std::move(table)));
        return true;
    };
    Guarded(error, work);
    return records;
}

namespace
{
const Row* FindIn(const std::vector<Row>& rows, Id id) noexcept
{
    const auto found = std::partition_point(rows.begin(), rows.end(), [id](const Row& row) { return row.id < id; });
    return found != rows.end() && found->id == id ? &*found : nullptr;
}

bool Same(std::string_view a, std::string_view b) noexcept
{
    return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                      [](char x, char y) { return SmallLetter(x) == SmallLetter(y); });
}
// Whether a, which is in small letters, comes before b.
bool Before(std::string_view a, std::string_view b) noexcept
{
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                        [](char x, char y) { return SmallLetter(x) < SmallLetter(y); });
}

// The last one with this name, of one kind or of any (0).
const Named* FindName(const std::vector<Named>& names, std::string_view name, Kind kind) noexcept
{
    auto at =
        std::partition_point(names.begin(), names.end(), [name](const Named& one) { return Before(one.name, name); });
    const Named* found = nullptr;
    for (; at != names.end() && Same(at->name, name); ++at)
        if (kind == 0 || at->kind == kind)
            found = &*at;
    return found;
}
} // namespace

const Row* Records::Table::Find(Id id) const noexcept
{
    const Row* const row = FindIn(start, id);
    return row != nullptr ? row : FindIn(later, id);
}

const RoomPlace* Records::Table::FindRoom(Id id) const noexcept
{
    const auto found =
        std::partition_point(rooms.begin(), rooms.end(), [id](const RoomPlace& one) { return one.id < id; });
    return found != rooms.end() && found->id == id ? &*found : nullptr;
}

Some<InRoom> Records::Table::In(Id room) const noexcept
{
    return EqualIn(inRooms, room, [](const InRoom& one) { return one.room; });
}

Id Records::Table::NumberOfRecord(std::uint8_t file, std::uint32_t number) const noexcept
{
    const std::uint32_t first = number >> 24, rest = number & 0xFFFFFF;
    const std::vector<std::uint8_t>& row = files[file].buildsOn;
    if (first < row.size())
        return std::uint32_t{row[first]} << 24 | rest;
    // Below 800 the game has its own.
    return rest < 0x800 && first != 0xFF ? rest : std::uint32_t{file} << 24 | rest;
}

const std::vector<FileOn>& Records::Files() const noexcept { return table->files; }
const std::vector<Counted>& Records::Kinds() const noexcept { return table->kinds; }
std::uint32_t Records::Refused() const noexcept { return table->refused; }
const std::vector<Setting>& Records::Settings() const noexcept { return table->settings; }
const std::vector<RoomPlace>& Records::Rooms() const noexcept { return table->rooms; }

std::optional<Form> Records::Find(Id id) const noexcept
{
    const Row* const early = FindIn(table->start, id);
    const Row* const row = early != nullptr ? early : FindIn(table->later, id);
    if (row == nullptr)
        return std::nullopt;
    return Form{row->id, row->kind, row->flags, row->belongs, early != nullptr};
}

Id Records::FindNamed(std::string_view editorName) const noexcept
{
    const Named* const found = FindName(table->names, editorName, 0);
    return found != nullptr ? found->id : 0;
}

Some<Id> Records::OfKind(Kind kind) const noexcept
{
    return EqualIn(table->byKind, kind, [this](Id id) { return FindIn(table->start, id)->kind; });
}

Some<std::uint8_t> Records::FilesOf(Id id) const noexcept
{
    const Row* const row = table->Find(id);
    if (row == nullptr)
        return {};
    if (!row->more)
        return {&row->file, 1};
    const auto found =
        std::partition_point(table->more.begin(), table->more.end(), [id](const More& one) { return one.id < id; });
    return {found->files.data(), found->files.size()};
}

bool Records::ReadFields(Id id, FormFields& fields, std::string& error) const noexcept
{
    const auto work = [&]
    {
        fields.all.clear();
        fields.bytes.clear();
        const Row* const row = table->Find(id);
        if (row == nullptr)
            return NoForm(error, "form", id);
        FormReader reader(*table, 4096);
        if (!reader.Read(*row, error))
            return false;
        for (const FormReader::One& field : reader.fields)
        {
            fields.all.push_back({field.kind, field.file, static_cast<std::uint32_t>(fields.bytes.size()), field.size});
            fields.bytes.insert(fields.bytes.end(), field.bytes, field.bytes + field.size);
        }
        return true;
    };
    return Guarded(error, work);
}

Id Records::NumberIn(std::uint8_t file, std::uint32_t number) const noexcept
{
    return file < table->files.size() ? table->NumberIn(file, number) : 0;
}

const Setting* Records::FindSetting(std::string_view name) const noexcept
{
    const auto& all = table->settings;
    const auto found =
        std::partition_point(all.begin(), all.end(), [name](const Setting& one) { return Before(one.name, name); });
    return found != all.end() && Same(found->name, name) ? &*found : nullptr;
}

const RoomPlace* Records::FindRoom(std::string_view editorName) const noexcept
{
    const Named* const found = FindName(table->names, editorName, Letters("CELL"));
    return found != nullptr ? table->FindRoom(found->id) : nullptr;
}

const RoomPlace* Records::FindRoom(Id id) const noexcept { return table->FindRoom(id); }

const RoomPlace* Records::RoomAt(Id world, std::int32_t x, std::int32_t y) const noexcept
{
    const auto found = EqualIn(table->lands, std::make_tuple(world, x, y),
                               [](const Spot& one) { return std::make_tuple(one.world, one.x, one.y); });
    return found.count != 0 ? &table->rooms[found[0].what] : nullptr;
}

const RoomPlace* Records::RoomOf(Id thing) const noexcept
{
    const Row* const row = table->Find(thing);
    const RoomPlace* const room =
        row != nullptr && row->kind != Letters("CELL") ? table->FindRoom(row->belongs) : nullptr;
    if (room == nullptr || !room->keeper)
        return room;
    // There are some thousands of these.
    for (const Spot& one : table->always)
        if (one.what == thing)
            if (const RoomPlace* const land = RoomAt(one.world, one.x, one.y))
                return land;
    return room;
}

bool Records::FormsIn(Id room, std::vector<Id>& forms, std::string& error) const noexcept
{
    const auto work = [&]
    {
        forms.clear();
        const RoomPlace* const place = table->FindRoom(room);
        if (place == nullptr)
            return NoForm(error, "room", room);
        FormReader reader(*table, 1 << 16);
        std::vector<const Row*> rows;
        if (!InRoomOf(*table, *place, reader, rows, error))
            return false;
        for (const Row* const row : rows)
            forms.push_back(row->id);
        return true;
    };
    return Guarded(error, work);
}

namespace
{
// The number in a field of a world; 0 when it has none.
Id InWorld(const Records& records, Id world, Kind which)
{
    FormFields fields;
    std::string error;
    const std::optional<Form> form = records.Find(world);
    if (!form || form->kind != Letters("WRLD") || !records.ReadFields(world, fields, error))
        return 0;
    for (const FormFields::One& field : fields.all)
        if (field.kind == which && field.size == 4)
            return records.NumberIn(field.file, U32(fields.bytes.data() + field.at));
    return 0;
}
} // namespace

Id Records::OutermostWorld(Id world) const noexcept
{
    // In the game's files the second one is the last. This ends also when two are in each other.
    for (int i = 0; i < 8; ++i)
    {
        const Id around = InWorld(*this, world, Letters("WNAM"));
        if (around == 0)
            break;
        world = around;
    }
    return world;
}

Id Records::WaterOfWorld(Id world) const noexcept
{
    const Id water = InWorld(*this, OutermostWorld(world), Letters("NAM2"));
    return water != 0 ? water : DEFAULT_WATER;
}

bool Records::FindLand(Id world, std::int32_t x, std::int32_t y, Id& land, std::string& error) const noexcept
{
    const auto work = [&]
    {
        land = 0;
        const RoomPlace* const place = RoomAt(OutermostWorld(world), x, y);
        if (place == nullptr)
            return true;
        const Row* found = nullptr;
        for (const InRoom& one : table->In(place->id))
        {
            const Row* const row = table->Find(one.form);
            if (row->kind == Letters("LAND") && (row->flags & FORM_DELETED) == 0 &&
                (found == nullptr || std::tie(found->file, found->place) < std::tie(row->file, row->place)))
                found = row;
        }
        if (found != nullptr)
        {
            land = found->id;
            return true;
        }
        // It is the first in its group: small bites.
        FormReader reader(*table, 512);
        const auto groups = EqualIn(table->groups, place->id, [](const Group& one) { return one.room; });
        for (std::size_t i = groups.count; i-- > 0 && land == 0;)
        {
            const Group& group = groups[i];
            const auto see = [&](const Head& head, const auto&)
            {
                if (head.kind != Letters("LAND"))
                    return true;
                const Row* const row = table->Find(table->NumberOfRecord(group.file, head.id));
                if (row != nullptr && row->file == group.file && row->place == head.place &&
                    (row->flags & FORM_DELETED) == 0)
                    land = row->id;
                return land == 0;
            };
            if (!GoPast(reader.Of(group.file), group.place, group.place + group.length, error, see) && land == 0)
                return FailIn(table->files[group.file], error);
        }
        return true;
    };
    return Guarded(error, work);
}

bool Records::ReadRoom(Id id, Room& room, std::string& error) const noexcept
{
    const auto work = [&]
    {
        room = Room();
        const RoomPlace* const place = table->FindRoom(id);
        if (place == nullptr)
            return NoForm(error, "room", id);
        // One for what stands together in its own group, and one for what lies here and there.
        const auto groups = EqualIn(table->groups, id, [](const Group& one) { return one.room; });
        std::size_t length = 0;
        for (const Group& one : groups)
            length = std::max<std::size_t>(length, one.length);
        FormReader near(*table, std::clamp<std::size_t>(length, 4096, 1 << 18)), far(*table, 4096);
        if (!far.Read(*table->Find(id), error))
            return false;
        room.id = id;
        bool hasKind = false;
        for (const FormReader::One& field : far.fields)
        {
            if (field.kind == Letters("EDID"))
                room.editorName = TextOf({field.kind, field.bytes, field.size});
            else if (field.kind == Letters("FULL"))
                room.name = TextOf({field.kind, field.bytes, field.size});
            else if (field.kind == Letters("DATA") && field.size == 1)
                room.flags = field.bytes[0];
            else if (field.kind == Letters("XCLL") && field.size == 36)
                room.light = LightOf(field.bytes);
            else if (field.kind == Letters("XCLW") && field.size == 4)
                room.waterHeight = std::isfinite(F32(field.bytes)) ? F32(field.bytes) : 0;
            else if (field.kind == Letters("XCWT") && field.size == 4)
            {
                room.waterKind = far.Number(field);
                hasKind = room.waterKind != 0;
            }
            else if (field.kind == Letters("XCCM") && field.size == 4)
                room.climate = far.Number(field);
            else if (field.kind == Letters("XCMT") && field.size == 1)
                room.music = field.bytes[0];
            else if (field.kind == Letters("XCLR"))
                for (std::size_t at = 0; at + 4 <= field.size; at += 4)
                    room.regions.push_back(far.Number(field, at));
            else if (field.kind == Letters("XOWN") && field.size == 4)
                room.owner = far.Number(field);
            else if (field.kind == Letters("XRNK") && field.size == 4)
                room.ownerRank = static_cast<std::int32_t>(U32(field.bytes));
            else if (field.kind == Letters("XGLB") && field.size == 4)
                room.ownerGlobal = far.Number(field);
            else if (field.kind != Letters("XCLC") || field.size != 8) // RoomPlace has that.
                Count(room.skippedFields, field.kind);
        }
        room.inside = place->inside;
        room.likeOutside = room.inside && (room.flags & 0x80) != 0;
        room.hasWater = !room.inside || (room.flags & 0x2) != 0;
        if (!hasKind)
            room.waterKind = room.inside ? DEFAULT_WATER : WaterOfWorld(place->world);

        std::vector<const Row*> rows;
        if (!InRoomOf(*table, *place, near, rows, error))
            return false;
        Thing thing;
        for (const Row* const row : rows)
        {
            if ((row->flags & FORM_DELETED) != 0)
                continue;
            if (!IsThing(row->kind))
            {
                Count(room.skippedRecords, row->kind);
                continue;
            }
            const bool early = row >= table->start.data() && row < table->start.data() + table->start.size();
            FormReader& reader = early ? far : near;
            if (!reader.Read(*row, error))
                return false;
            if (!TakeThing(reader, *row, thing, room.skippedFields) || table->Find(thing.base) == nullptr)
            {
                ++room.broken;
                continue;
            }
            if (thing.follows != 0 && !StartsOff(*table, far, thing, thing.off, error))
                return false;
            room.things.push_back(thing);
        }
        return true;
    };
    return Guarded(error, work);
}

bool Records::ReadThing(Id id, Thing& thing, std::string& error) const noexcept
{
    const auto work = [&]
    {
        thing = Thing();
        const Row* const row = table->Find(id);
        if (row == nullptr || !IsThing(row->kind) || (row->flags & FORM_DELETED) != 0)
            return NoForm(error, "thing", id);
        FormReader reader(*table, 4096);
        if (!reader.Read(*row, error))
            return false;
        std::vector<Counted> skipped;
        if (!TakeThing(reader, *row, thing, skipped) || table->Find(thing.base) == nullptr)
            return NoForm(error, "whole thing", id);
        return thing.follows == 0 || StartsOff(*table, reader, thing, thing.off, error);
    };
    return Guarded(error, work);
}

bool Records::ReadBase(Id id, Base& base, std::string& error) const noexcept
{
    const auto work = [&]
    {
        base = Base();
        const Row* const row = table->Find(id);
        if (row == nullptr)
            return NoForm(error, "form", id);
        base.id = id;
        base.kind = row->kind;
        base.canBeTaken = CanBeTaken(row->kind);
        const bool worn = row->kind == Letters("ARMO") || row->kind == Letters("CLOT");
        const bool eaten = row->kind == Letters("ALCH") || row->kind == Letters("INGR");
        const bool lamp = row->kind == Letters("LIGH"), door = row->kind == Letters("DOOR");
        const bool book = row->kind == Letters("BOOK");
        std::string onGround;
        float fade = 1;
        FormReader reader(*table, 4096);
        if (!reader.Read(*row, error))
            return false;
        for (const FormReader::One& field : reader.fields)
        {
            const auto text = [&field] { return TextOf({field.kind, field.bytes, field.size}); };
            if (field.kind == Letters("EDID"))
                base.editorName = text();
            else if (field.kind == Letters("FULL"))
                base.name = text();
            else if (field.kind == Letters("MODL"))
                base.model = text();
            else if (worn && field.kind == Letters("MOD2"))
                onGround = text();
            else if (lamp && field.kind == Letters("DATA") && (field.size == 24 || field.size == 32))
                base.lamp = LampOf(field);
            else if (lamp && field.kind == Letters("FNAM") && field.size == 4)
                fade = F32(field.bytes);
            else if (book && field.kind == Letters("DATA") && field.size > 0)
                base.canBeTaken = (field.bytes[0] & 2) == 0;
            else if (door && field.kind == Letters("FNAM") && field.size == 1)
                base.doorFlags = field.bytes[0];
            else if (eaten && field.kind == Letters("ENIT") && field.size == 8)
                base.food = (field.bytes[4] & 2) != 0;
        }
        if (!onGround.empty())
            base.model = onGround;
        if (base.lamp)
        {
            base.lamp->fade = std::isfinite(fade) ? fade : 1;
            base.canBeTaken = (base.lamp->flags & LAMP_CARRIED) != 0;
        }
        return true;
    };
    return Guarded(error, work);
}

std::array<std::array<float, 3>, 3> MatrixOf(const std::array<float, 3>& turn) noexcept
{
    const float sx = std::sin(turn[0]), cx = std::cos(turn[0]);
    const float sy = std::sin(turn[1]), cy = std::cos(turn[1]);
    const float sz = std::sin(turn[2]), cz = std::cos(turn[2]);
    // About x, times about y, times about z: so z is done first.
    return {{{cy * cz, cy * sz, -sy},
             {sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy},
             {cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy}}};
}
} // namespace septim::records
