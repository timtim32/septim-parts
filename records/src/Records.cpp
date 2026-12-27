#include "septim/records/Records.h"

#include "Walk.h"

#include <cmath>
#include <new>

namespace septim::records
{
namespace
{
using files::F32;
using files::U32;

constexpr std::uint32_t NOWHERE = 0xFFFFFFFF;
constexpr std::uint32_t THINGS_OF_ROOM = 6; // Type of a group.
constexpr std::uint32_t OFF = 0x800;        // Flag of a thing.
constexpr std::uint8_t INSIDE = 1;          // Flag of a room.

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
Lamp LampOf(const Field& field)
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
bool ReadThing(Fields& fields, const Head& head, Thing& thing, Room& room)
{
    thing.id = head.id;
    thing.flags = head.flags;
    thing.off = (head.flags & OFF) != 0;
    thing.what = head.kind == Letters("REFR")   ? What::Object
                 : head.kind == Letters("ACHR") ? What::Person
                                                : What::Creature;
    bool placed = false;
    Field field;
    while (fields.Next(field))
    {
        const std::uint8_t* const p = field.bytes;
        if (field.kind == Letters("NAME") && field.size == 4)
            thing.base = U32(p);
        else if (field.kind == Letters("DATA") && field.size == 24)
            placed = Triple(p, thing.place) & Triple(p + 12, thing.turn);
        else if (field.kind == Letters("XSCL") && field.size == 4)
        {
            const float size = F32(p);
            thing.size = std::isfinite(size) && size > 0 ? size : 1;
        }
        else if (field.kind == Letters("XESP") && field.size == 8)
        {
            thing.follows = U32(p);
            thing.against = (p[4] & 1) != 0;
        }
        else if (field.kind == Letters("XTEL") && field.size == 28)
        {
            Exit exit;
            exit.door = U32(p);
            if (Triple(p + 4, exit.place) & Triple(p + 16, exit.turn))
                thing.exit = exit;
        }
        else if (field.kind == Letters("XLOC") && (field.size == 12 || field.size == 16))
            thing.lock = Lock{p[0], U32(p + 4), (p[field.size - 4] & 4) != 0};
        else
            Count(room.skippedFields, field.kind);
    }
    return placed && thing.base != 0;
}

// What the player can pick up. A lamp says so itself.
bool IsLoose(Kind kind)
{
    constexpr Kind LOOSE[] = {Letters("ALCH"), Letters("AMMO"), Letters("APPA"), Letters("ARMO"),
                              Letters("BOOK"), Letters("CLOT"), Letters("INGR"), Letters("KEYM"),
                              Letters("MISC"), Letters("SGST"), Letters("SLGM"), Letters("WEAP")};
    return std::find(std::begin(LOOSE), std::end(LOOSE), kind) != std::end(LOOSE);
}

char Small(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

constexpr const char* FIELDS_DAMAGED = "the fields of this record are damaged";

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
} // namespace

std::string Text(Kind kind)
{
    std::string text;
    for (int i = 0; i < 4; ++i)
        text += static_cast<char>(kind >> (8 * i) & 0xFF);
    return text;
}

std::unique_ptr<const Records> Records::Open(const files::Source& source, std::string& error) noexcept
{
    std::unique_ptr<Records> records;
    const bool good = Guarded(error,
                              [&]
                              {
                                  records.reset(new Records);
                                  records->source = source;
                                  return records->Walk(error);
                              });
    if (!good)
        return nullptr;
    return records;
}

bool Records::Walk(std::string& error)
{
    if (source.size > 0xFFFFFFFF)
        return Fail(error, 0, "larger than 4 GB, which no place in such a file can say");
    Window window(source, 1 << 18);
    Fields fields;
    Field field;
    const auto see = [&](const Head& head, const auto& around)
    {
        if (head.kind == Letters("GRUP"))
        {
            if (head.place == 0)
                return Fail(error, 0, "the file does not begin with its head");
            ++groups;
            if (head.type != THINGS_OF_ROOM)
                return true;
            if (rooms.empty() || rooms.back().id != head.label || rooms.back().things != 0)
                return Fail(error, head.place, "things without the room that they are in");
            rooms.back().things = head.place;
            rooms.back().thingsLength = head.size;
            return true;
        }
        Count(kinds, head.kind);
        if ((head.place == 0) != (head.kind == Letters("TES4")))
            return Fail(error, head.place, "the file does not begin with its head, or has more than one");
        if (head.place == 0)
        {
            if (!fields.Open(window, head, error))
                return false;
            while (fields.Next(field))
                if (field.kind == Letters("HEDR") && field.size == 12)
                    promised = U32(field.bytes + 4);
                else if (field.kind == Letters("MAST"))
                    masters.push_back(TextOf(field));
            // Twenty bytes is the least that a record takes.
            rows.reserve(std::min<std::size_t>(promised, static_cast<std::size_t>(source.size / HEAD)));
            return fields.Good() || Fail(error, 0, FIELDS_DAMAGED);
        }
        Row row{head.id, head.place, NOWHERE};
        if (head.kind == Letters("CELL"))
        {
            RoomPlace room;
            room.id = head.id;
            room.record = head.place;
            if (!fields.Open(window, head, error))
                return false;
            while (fields.Next(field))
                if (field.kind == Letters("EDID"))
                    room.editorName = TextOf(field);
                else if (field.kind == Letters("DATA") && field.size == 1)
                    room.inside = (field.bytes[0] & INSIDE) != 0;
            if (!fields.Good())
                return Fail(error, head.place, FIELDS_DAMAGED);
            row.room = static_cast<std::uint32_t>(rooms.size());
            rooms.push_back(std::move(room));
        }
        else if (std::any_of(around.begin(), around.end(), [](const auto& g) { return g.head.type == THINGS_OF_ROOM; }))
            row.room = static_cast<std::uint32_t>(rooms.size() - 1);
        rows.push_back(row);
        return true;
    };
    if (!GoPast(window, 0, static_cast<std::uint32_t>(source.size), error, see))
        return false;
    if (kinds.empty())
        return Fail(error, 0, "the file is empty");
    // Cut off between two groups, the rest is whole; only the count in the head tells.
    std::uint64_t seen = groups;
    for (const Counted& one : kinds)
        seen += one.count;
    if (seen - 1 < promised)
        return Fail(error, source.size, "the file ends before all records that its head promises");
    std::sort(rows.begin(), rows.end(),
              [](const Row& a, const Row& b) { return a.id != b.id ? a.id < b.id : a.place < b.place; });
    return true;
}

const Records::Row* Records::Find(Id id) const noexcept
{
    const auto found = std::partition_point(rows.begin(), rows.end(), [id](const Row& row) { return row.id < id; });
    return found != rows.end() && found->id == id ? &*found : nullptr;
}

const RoomPlace* Records::FindRoom(std::string_view editorName) const noexcept
{
    const auto same = [](char a, char b) { return Small(a) == Small(b); };
    for (const RoomPlace& room : rooms)
        if (!editorName.empty() &&
            std::equal(room.editorName.begin(), room.editorName.end(), editorName.begin(), editorName.end(), same))
            return &room;
    return nullptr;
}

const RoomPlace* Records::FindRoom(Id id) const noexcept
{
    const RoomPlace* const room = RoomOf(id);
    return room != nullptr && room->id == id ? room : nullptr;
}

const RoomPlace* Records::RoomOf(Id thing) const noexcept
{
    const Row* const row = Find(thing);
    return row != nullptr && row->room != NOWHERE ? &rooms[row->room] : nullptr;
}

bool Records::ReadRoom(const RoomPlace& place, Room& room, std::string& error) const noexcept
{
    const auto work = [&]
    {
        room = Room();
        Window window(source, std::clamp<std::size_t>(place.thingsLength, 4096, 1 << 18));
        const std::uint8_t* const bytes = window.At(place.record, HEAD);
        if (bytes == nullptr || U32(bytes) != Letters("CELL"))
            return Fail(error, place.record, "there is no room here");
        const Head cell = HeadAt(bytes, place.record);
        room.id = cell.id;
        Fields fields;
        if (!fields.Open(window, cell, error))
            return false;
        Field field;
        while (fields.Next(field))
        {
            if (field.kind == Letters("EDID"))
                room.editorName = TextOf(field);
            else if (field.kind == Letters("FULL"))
                room.name = TextOf(field);
            else if (field.kind == Letters("DATA") && field.size == 1)
                room.flags = field.bytes[0];
            else if (field.kind == Letters("XCLL") && field.size == 36)
                room.light = LightOf(field.bytes);
            else
                Count(room.skippedFields, field.kind);
        }
        if (!fields.Good())
            return Fail(error, cell.place, FIELDS_DAMAGED);
        room.inside = (room.flags & INSIDE) != 0;
        if (place.things == 0)
            return true;
        if (place.things > source.size || place.thingsLength > source.size - place.things)
            return Fail(error, place.things, "there are no things here");
        const auto see = [&](const Head& head, const auto&)
        {
            if (head.kind == Letters("GRUP"))
                return true;
            if (head.kind != Letters("REFR") && head.kind != Letters("ACHR") && head.kind != Letters("ACRE"))
            {
                Count(room.skippedRecords, head.kind);
                return true;
            }
            if (!fields.Open(window, head, error))
                return false;
            Thing thing;
            const bool whole = ReadThing(fields, head, thing, room);
            if (!fields.Good())
                return Fail(error, head.place, FIELDS_DAMAGED);
            if (whole)
                room.things.push_back(thing);
            else
                ++room.broken;
            return true;
        };
        return GoPast(window, place.things, place.things + place.thingsLength, error, see);
    };
    return Guarded(error, work);
}

bool Records::ReadBase(Id id, Base& base, std::string& error) const noexcept
{
    const auto work = [&]
    {
        base = Base();
        const Row* const row = Find(id);
        if (row == nullptr)
        {
            error = "no record " + std::to_string(id);
            return false;
        }
        Window window(source, 4096);
        const std::uint8_t* const bytes = window.At(row->place, HEAD);
        if (bytes == nullptr)
            return Fail(error, row->place, "the file cannot be read");
        const Head head = HeadAt(bytes, row->place);
        base.id = id;
        base.kind = head.kind;
        base.loose = IsLoose(head.kind);
        const bool worn = head.kind == Letters("ARMO") || head.kind == Letters("CLOT");
        const bool lamp = head.kind == Letters("LIGH"), door = head.kind == Letters("DOOR");
        std::string onGround;
        float fade = 1;
        Fields fields;
        if (!fields.Open(window, head, error))
            return false;
        Field field;
        while (fields.Next(field))
        {
            if (field.kind == Letters("EDID"))
                base.editorName = TextOf(field);
            else if (field.kind == Letters("FULL"))
                base.name = TextOf(field);
            else if (field.kind == Letters("MODL"))
                base.model = TextOf(field);
            else if (worn && field.kind == Letters("MOD2"))
                onGround = TextOf(field);
            else if (lamp && field.kind == Letters("DATA") && (field.size == 24 || field.size == 32))
                base.lamp = LampOf(field);
            else if (lamp && field.kind == Letters("FNAM") && field.size == 4)
                fade = F32(field.bytes);
            else if (door && field.kind == Letters("FNAM") && field.size == 1)
                base.doorFlags = field.bytes[0];
        }
        if (!fields.Good())
            return Fail(error, head.place, FIELDS_DAMAGED);
        if (!onGround.empty())
            base.model = onGround;
        if (base.lamp)
        {
            base.lamp->fade = std::isfinite(fade) ? fade : 1;
            base.loose = (base.lamp->flags & LAMP_CARRIED) != 0;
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
