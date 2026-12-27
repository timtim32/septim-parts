// The records of all data files that a player has, laid over each other: which form a number is, what it says, which
// rooms there are and what lies in one.
//
//     std::string error;
//     const std::unique_ptr<const Records> game = Records::Open(order.files, {}, error); // LoadOrder.h
//     if (!game)
//         Log(error); // "Some.esp, byte 1234: a record is longer than its group"
//     Room room;
//     if (const RoomPlace* found = game->FindRoom("ShetcombeFarm"))
//         if (!game->ReadRoom(found->id, room, error))
//             Log(error);
//     for (const Thing& thing : room.things)
//     {
//         Base base;
//         if (game->ReadBase(thing.base, base, error) && !base.model.empty())
//             Place("meshes\\" + base.model, thing);
//     }
//
// Open walks every file once and keeps where everything is, not what it says. After that nothing changes: any number of
// threads may ask at once, if the sources allow that. Texts are as in the files, in Windows' code page 1252. The kinds
// that are not a room, a thing or the base of one are read in Kinds.h.
#ifndef SEPTIM_RECORDS_RECORDS_H
#define SEPTIM_RECORDS_RECORDS_H

#include "septim/records/LoadOrder.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace septim::records
{
// The number of a form. Its highest byte is the place of its file in Files(); FF is for what is made in play.
using Id = std::uint32_t;

// The four letters that say what a record or a field is, as one number: Letters("DOOR").
using Kind = std::uint32_t;
constexpr Kind Letters(const char (&text)[5])
{
    return static_cast<std::uint8_t>(text[0]) | Kind{static_cast<std::uint8_t>(text[1])} << 8 |
           Kind{static_cast<std::uint8_t>(text[2])} << 16 | Kind{static_cast<std::uint8_t>(text[3])} << 24;
}
std::string Text(Kind kind);

// Some values in a row that belong to the Records.
template <class T> struct Some
{
    const T* first = nullptr;
    std::size_t count = 0;
    const T* begin() const { return first; }
    const T* end() const { return first + count; }
    std::size_t size() const { return count; }
    const T& operator[](std::size_t i) const { return first[i]; }
};

struct Counted
{
    Kind kind;
    std::uint32_t count;
};

// A file that is on.
struct FileOn
{
    std::string name;
    bool master = false;
    std::vector<std::uint8_t> buildsOn;    // What the first byte of a number in this file means: places in Files().
    std::uint32_t records = 0, groups = 0; // Without the head.
    // How many of both the file says it has. The game does not look at it, and no file is refused for it. More than
    // there are is a sign that the file was cut off between two groups, and nothing else tells.
    std::uint32_t promised = 0;
};

// A setting of the game. What it is, its first letter says: f, i or s.
struct Setting
{
    std::string name;
    std::variant<float, std::int32_t, std::string> value;
};

enum FormFlag : std::uint32_t
{
    FORM_MASTER = 0x1,   // A master has it. Every room has this one too.
    FORM_DELETED = 0x20, // It is there and has its number, but nobody is to see it.
    FORM_ALWAYS = 0x400, // Of a thing: always there, also when nobody is near.
    FORM_STARTS_OFF = 0x800
};

// Anything with a number.
struct Form
{
    Id id = 0;
    Kind kind = 0;
    std::uint32_t flags = 0; // As the last file has them, and FORM_MASTER.
    // What it stands in: the room of a thing, of ground or of paths; the world of a land; the topic of an answer. 0:
    // nothing.
    Id belongs = 0;
    // In the running game it is there from the beginning. The others come when the player gets to their room or land:
    // the loose things and the lands of masters.
    bool atStart = false;
};

// What a form says: its fields in their order, as bytes.
struct FormFields
{
    struct One
    {
        Kind kind;
        std::uint8_t file;      // Which file it came from, for NumberIn.
        std::uint32_t at, size; // In `bytes`.
    };
    std::vector<One> all;
    std::vector<std::uint8_t> bytes;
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
    // Not there when the game begins, also when that comes from what it follows.
    bool off = false;
    // It is there when this other thing is there, or with `against` when that is not. 0: does not depend on one.
    Id follows = 0;
    bool against = false;
    std::optional<Exit> exit;
    std::optional<Lock> lock; // It is there: the thing is locked when the game begins.
    // Whose it is: a person or a group, and from which rank up, or as long as a global number is not 0. 0: nobody's.
    Id owner = 0, ownerGlobal = 0;
    std::int32_t ownerRank = 0;
    std::int32_t count = 1; // A heap of so many.
    bool open = false;      // A door that is open when the game begins.
};

constexpr Id DEFAULT_WATER = 0x18;
constexpr Id TAMRIEL = 0x3C;
constexpr float LAND_SIZE = 4096; // One land from west to east, and from south to north.

// A room inside, or a land: a square piece of the world outside.
struct Room
{
    Id id = 0;
    std::string editorName, name;
    bool inside = false;
    bool likeOutside = false; // Inside, but it behaves as outside.
    std::uint8_t flags = 0;
    std::optional<RoomLight> light; // Without one a room inside is black, but for its lamps.
    // A land always may have water: it is there where the ground is lower.
    bool hasWater = false;
    float waterHeight = 0;
    Id waterKind = DEFAULT_WATER; // Its own, else that of its world, else the default.
    Id climate = 0;               // 0: none of its own.
    std::uint8_t music = 0;
    std::vector<Id> regions;
    // Whose it is: a person or a group, and from which rank up, or as long as a global number is not 0.
    Id owner = 0, ownerGlobal = 0;
    std::int32_t ownerRank = 0;
    std::vector<Thing> things; // Those of the first file first, in the order of the file. Without the deleted ones.
    std::uint32_t broken = 0;  // Things whose base is not there, or without a good place. They are not in `things`.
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
    // By what it is; a book says itself when it can only be read. Whether it lies loose or stands still is another
    // matter, and that the body in its model says.
    bool canBeTaken = false;
    bool food = false; // Something to eat or to drink. When it was taken, a new one comes after some days.
    std::optional<Lamp> lamp;
    std::uint8_t doorFlags = 0; // DoorFlag; only for a door.
};

// Which rooms and lands there are.
struct RoomPlace
{
    Id id = 0;
    std::string editorName; // Often empty outside.
    bool inside = false;
    // Outside: its world and its place there, in lands. 0, 0 has its south-west corner in the middle of the world.
    Id world = 0;
    bool hasPlace = false;
    std::int32_t x = 0, y = 0;
    // No land, but where a world keeps its things that are always there. RoomAt never gives it, and ReadRoom of a land
    // gives the ones that stand on that land.
    bool keeper = false;
};

class Records
{
public:
    // The files in the order of FindOrder. `known` are the settings that the game has without any file, with their
    // values: a setting in a file that is not among them is passed over. When it is empty, every setting is taken.
    // Null when a file is damaged, cut off or of another kind, with the reason in `error`.
    static std::unique_ptr<const Records> Open(const std::vector<DataFile>& order, const std::vector<Setting>& known,
                                               std::string& error) noexcept;
    ~Records();

    const std::vector<FileOn>& Files() const noexcept;
    // Every record of all files by its kind, the known and the unknown, in the order in which they first come. The
    // heads are among them.
    const std::vector<Counted>& Kinds() const noexcept;
    // Records that were passed over: of another kind than the form with their number, a part of a form that is not
    // there, or a second new land at one place with all in it.
    std::uint32_t Refused() const noexcept;

    // Without a value when there is no such form.
    std::optional<Form> Find(Id id) const noexcept;
    // Only races, global numbers, worlds, rooms, sounds, quests and topics can be asked by their name in the editor,
    // capitals or not. Of two with the same name it is the one that was read later. 0: there is none.
    Id FindNamed(std::string_view editorName) const noexcept;
    // Of the forms that are there at the start, by number. Rooms() has all rooms.
    Some<Id> OfKind(Kind kind) const noexcept;
    // Which files have it, as places in Files(); the last one won. A master stands alone before the plug-ins.
    Some<std::uint8_t> FilesOf(Id id) const noexcept;
    // Any kind, as bytes. False when there is no such form or when its bytes are damaged.
    bool ReadFields(Id id, FormFields& fields, std::string& error) const noexcept;
    // What a number in a field of a file means.
    Id NumberIn(std::uint8_t file, std::uint32_t number) const noexcept;

    // By name; capitals do not count.
    const std::vector<Setting>& Settings() const noexcept;
    const Setting* FindSetting(std::string_view name) const noexcept;

    // By number.
    const std::vector<RoomPlace>& Rooms() const noexcept;
    // By the name in the editor, capitals or not. Null when there is none.
    const RoomPlace* FindRoom(std::string_view editorName) const noexcept;
    const RoomPlace* FindRoom(Id id) const noexcept;
    // The land at a place in a world, for a position: floor(x / LAND_SIZE), floor(y / LAND_SIZE).
    const RoomPlace* RoomAt(Id world, std::int32_t x, std::int32_t y) const noexcept;
    // The room or land that a thing stands in, for Exit::door.
    const RoomPlace* RoomOf(Id thing) const noexcept;
    // Everything in a room: things, ground and paths, also the deleted ones.
    bool FormsIn(Id room, std::vector<Id>& forms, std::string& error) const noexcept;

    // A world inside another one, as a town, has the ground and the water of that one. This gives the outermost.
    Id OutermostWorld(Id world) const noexcept;
    Id WaterOfWorld(Id world) const noexcept;
    // The LAND at a place in a world, for Kinds.h. 0: there is none, and the ground is flat.
    bool FindLand(Id world, std::int32_t x, std::int32_t y, Id& land, std::string& error) const noexcept;

    // These give false when the bytes are damaged, or when there is no such form, with the reason in `error`.
    bool ReadRoom(Id id, Room& room, std::string& error) const noexcept;
    // One thing, as ReadRoom has it. False also for one that is deleted, and for one that Room::broken counts.
    bool ReadThing(Id id, Thing& thing, std::string& error) const noexcept;
    bool ReadBase(Id id, Base& base, std::string& error) const noexcept;

    struct Table; // In src/Table.h.

private:
    explicit Records(std::unique_ptr<const Table> all) noexcept;
    std::unique_ptr<const Table> table;
};

// What the three angles of a thing, or of an exit, mean: a matrix, row after row, to be multiplied with a column. Its
// first column is where the x of the thing points in the room, and so on. Who arrives by an exit looks along the
// second.
std::array<std::array<float, 3>, 3> MatrixOf(const std::array<float, 3>& turn) noexcept;
} // namespace septim::records

#endif
