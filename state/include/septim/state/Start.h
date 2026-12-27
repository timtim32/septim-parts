// How everything is at the start, as the state asks for it. Who has the data files gives this;
// tools/files/FromRecords.h does so from the part `records`. All of it is const and may be asked by several threads at
// once.
#ifndef SEPTIM_STATE_START_H
#define SEPTIM_STATE_START_H

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace septim::state
{
// The number of a form while these files are on: which file, in the first two digits, and six of its own. Below 800 it
// is one of the game itself, and with FF in front it was made while playing.
using Id = std::uint32_t;

enum class What : std::uint8_t
{
    Object,
    Person,
    Creature
};

// The field that is there says that it is locked.
struct Lock
{
    std::uint8_t level = 0; // 100: only with the key.
    Id key = 0;
    bool leveled = false; // It goes with the level of the player: LevelNow.
};

// Whose something is.
struct Owner
{
    Id who = 0; // A person or a group. 0: nobody.
    Id global = 0;
    std::int32_t rank = 0;
    bool operator==(const Owner& o) const { return who == o.who && global == o.global && rank == o.rank; }
};

// Something in the world.
struct Thing
{
    Id id = 0;
    Id base = 0; // What it is.
    What what = What::Object;
    bool always = false; // It keeps its number for ever, also in a bag.
    std::array<float, 3> place{}, turn{};
    float size = 1;
    bool startsOff = false; // By its own mark.
    bool off = false;       // Not there, also when that comes from what it follows.
    Id follows = 0;         // It is there when this one is, or with `against` when that is not. 0: none.
    bool against = false;
    Id leadsTo = 0; // The door on the other side.
    std::optional<Lock> lock;
    Owner owner;
    std::int32_t count = 1;
    bool open = false; // A door.
};

// What things of a kind are, as far as it counts here.
struct Kind
{
    bool holds = false;      // A chest, a person or a creature: Contents.
    bool list = false;       // No thing, but a list by level from which some are drawn.
    bool neverOwned = false; // As arrows. Gold never is, whatever this says.
    bool quest = false;
    bool food = false;
};

struct Contents
{
    struct Line
    {
        Id what = 0; // A thing, or a list.
        std::int32_t count = 0;
    };
    std::vector<Line> lines;
    bool comesBack = false; // After days it is filled anew.
};

// Whatever gives a bool gives false with the reason in `error` when there is no such thing or room, or when it cannot
// be read.
class Start
{
public:
    virtual ~Start() = default;

    // Of the files that are on, the main one first and then in their order: that of the first two digits.
    virtual std::vector<std::string> Files() const = 0;

    virtual bool ReadThing(Id id, Thing& thing, std::string& error) const = 0;
    // All that stands in a room or land, each thing in one of them only: the one that RoomOf says.
    virtual bool ReadRoom(Id room, std::vector<Thing>& things, std::string& error) const = 0;
    virtual Id RoomOf(Id thing) const = 0; // 0: none.
    virtual bool IsRoom(Id room) const = 0;
    virtual Owner OwnerOfRoom(Id room) const = 0;

    // Without a value when no file has it.
    virtual std::optional<Kind> KindOf(Id base) const = 0;
    virtual bool ReadContents(Id base, Contents& contents, std::string& error) const = 0;
};
} // namespace septim::state

#endif
