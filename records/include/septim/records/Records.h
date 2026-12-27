// Reads the game's main data file (.esm): which rooms there are, what lies in one, and what each thing looks like.
//
//     std::string error;
//     const std::unique_ptr<const Records> game = Records::Open(source, error);
//     if (!game)
//         Log(error); // "byte 1234: a record is longer than its group"
//     Room room;
//     if (const RoomPlace* found = game->FindRoom("ShetcombeFarm"))
//         if (!game->ReadRoom(*found, room, error))
//             Log(error);
//     for (const Thing& thing : room.things)
//     {
//         Base base;
//         if (game->ReadBase(thing.base, base, error) && !base.model.empty())
//             Place("meshes\\" + base.model, thing);
//     }
//
// Open walks the whole file once and keeps only where everything is. After that nothing changes: any number of threads
// may ask at once, if the source allows that. Texts are as in the file, in Windows' code page 1252.
#ifndef SEPTIM_RECORDS_RECORDS_H
#define SEPTIM_RECORDS_RECORDS_H

#include "septim/files/Source.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace septim::records
{
// The number of a record. Its highest byte says which file it comes from: a place in `masters`, or their count for this
// file.
using Id = std::uint32_t;

// The four letters that say what a record or a field is, as one number: Letters("DOOR").
using Kind = std::uint32_t;
constexpr Kind Letters(const char (&text)[5])
{
    return static_cast<std::uint8_t>(text[0]) | Kind{static_cast<std::uint8_t>(text[1])} << 8 |
           Kind{static_cast<std::uint8_t>(text[2])} << 16 | Kind{static_cast<std::uint8_t>(text[3])} << 24;
}
std::string Text(Kind kind);

struct Counted
{
    Kind kind;
    std::uint32_t count;
};

// Colours are red, green, blue.
using Colour = std::array<std::uint8_t, 3>;

// The light of a whole room.
struct RoomLight
{
    Colour ambient{}, sun{}, fog{};
    float fogNear = 0, fogFar = 0;         // Both 0: no fog.
    std::int32_t turnFlat = 0, turnUp = 0; // Where the sun comes from, in degrees.
    float sunFade = 0;
    float fogEnd = 0;
};

// Through a door: where one arrives.
struct Exit
{
    Id door = 0;                  // The thing on the other side. RoomOf says in which room that is.
    std::array<float, 3> place{}; // Where one stands then.
    std::array<float, 3> turn{};
};

struct Lock
{
    std::uint8_t level = 0; // 100: only with the key.
    Id key = 0;             // 0: none.
    bool leveled = false;
};

enum class What : std::uint8_t
{
    Object,
    Person,
    Creature
};

// Something in a room.
struct Thing
{
    Id id = 0;
    Id base = 0; // What it is: ReadBase.
    What what = What::Object;
    std::uint32_t flags = 0;
    std::array<float, 3> place{}; // In the game's units, z up.
    // In radians, around x, y and z. Around z first, then y, then x, and each the other way round: FORMAT.md.
    std::array<float, 3> turn{};
    float size = 1;
    bool off = false; // Not there when the game begins.
    // It is there when this other thing is there, or with `against` when that is not. 0: does not depend on one.
    Id follows = 0;
    bool against = false;
    std::optional<Exit> exit;
    std::optional<Lock> lock;
};

struct Room
{
    Id id = 0;
    std::string editorName, name;
    bool inside = false;
    std::uint8_t flags = 0;
    std::optional<RoomLight> light; // Without one a room inside is black, but for its lamps.
    std::vector<Thing> things;      // In the order of the file.
    std::uint32_t broken = 0;       // Things without a base or a good place. They are not in `things`.
    std::vector<Counted> skippedRecords, skippedFields; // What stands there too and is not read.
};

struct Lamp
{
    std::int32_t seconds = 0; // How long it burns when carried; -1 is for ever.
    std::uint32_t radius = 0;
    Colour colour{};
    std::uint32_t flags = 0; // LampFlag.
    float falloff = 1, view = 90;
    float fade = 1;
};
enum LampFlag : std::uint32_t
{
    LAMP_MOVES = 0x1,
    LAMP_CARRIED = 0x2,
    LAMP_DARKENS = 0x4,
    LAMP_FLICKERS = 0x8,
    LAMP_STARTS_OFF = 0x20,
    LAMP_FLICKERS_SLOWLY = 0x40,
    LAMP_PULSES = 0x80,
    LAMP_PULSES_SLOWLY = 0x100,
    LAMP_SPOT = 0x200,
    LAMP_SPOT_SHADOW = 0x400
};
enum DoorFlag : std::uint8_t
{
    DOOR_GATE = 0x1,
    DOOR_BY_ITSELF = 0x2,
    DOOR_HIDDEN = 0x4,
    DOOR_LITTLE_USED = 0x8
};

// What a thing is.
struct Base
{
    Id id = 0;
    Kind kind = 0;
    std::string editorName, name;
    // Below "meshes\". Of clothes and armour it is what lies on the ground, of a person or creature the skeleton.
    // Empty: it cannot be seen, as most lamps.
    std::string model;
    bool loose = false; // The player can pick it up.
    std::optional<Lamp> lamp;
    std::uint8_t doorFlags = 0; // DoorFlag; only for a door.
};

// Where a room is in the file.
struct RoomPlace
{
    Id id = 0;
    std::string editorName; // Often empty outside.
    bool inside = false;
    std::uint32_t record = 0;                   // Place of the record itself.
    std::uint32_t things = 0, thingsLength = 0; // The group with what is in it. 0: nothing.
};

class Records
{
public:
    // Null when the file is damaged, cut off or of another kind, with the reason in `error`.
    static std::unique_ptr<const Records> Open(const files::Source& source, std::string& error) noexcept;

    const std::vector<std::string>& Masters() const noexcept { return masters; }
    // Every record by its kind, the known and the unknown, in the order in which they first come. The head is one of
    // them.
    const std::vector<Counted>& Kinds() const noexcept { return kinds; }
    std::uint32_t Groups() const noexcept { return groups; }
    // How many records and groups the file says it has, without the head. The game does not look at it, and Open
    // refuses no file for it. Fewer than that is a sign that the file was cut off between two groups, and nothing else
    // tells.
    std::uint32_t Promised() const noexcept { return promised; }

    const std::vector<RoomPlace>& Rooms() const noexcept { return rooms; }
    // By the name in the editor, capitals or not. Null when there is none.
    const RoomPlace* FindRoom(std::string_view editorName) const noexcept;
    const RoomPlace* FindRoom(Id id) const noexcept;
    // The room that a thing stands in, for Exit::door.
    const RoomPlace* RoomOf(Id thing) const noexcept;

    // Both give false when the bytes are damaged, or when there is no such record, with the reason in `error`.
    bool ReadRoom(const RoomPlace& place, Room& room, std::string& error) const noexcept;
    bool ReadBase(Id id, Base& base, std::string& error) const noexcept;

private:
    struct Row
    {
        Id id;
        std::uint32_t place;
        std::uint32_t room; // In `rooms`, or NOWHERE.
    };

    Records() = default;
    bool Walk(std::string& error);
    const Row* Find(Id id) const noexcept;

    files::Source source;
    std::vector<std::string> masters;
    std::vector<Counted> kinds;
    std::uint32_t groups = 0, promised = 0;
    std::vector<RoomPlace> rooms;
    std::vector<Row> rows; // By number.
};
// What the three angles of a thing, or of an exit, mean: a matrix, row after row, to be multiplied with a column. Its
// first column is where the x of the thing points in the room, and so on. Who arrives by an exit looks along the
// second.
std::array<std::array<float, 3>, 3> MatrixOf(const std::array<float, 3>& turn) noexcept;
} // namespace septim::records

#endif
