// What differs from the records: of each thing in the world, by its number, also when its room is not in memory. What
// nobody has changed takes no memory and follows the records, so it follows a mod too.
//
//     State state(records);
//     std::vector<Now> things;
//     state.InRoom(room, things, error);         // Records and state together: this is how they are now.
//     state.PickUp(cup, PLAYER, Whose::Another, error);
//     state.Leave(room, WholeHours(day, hour));
//     ...
//     common::Bytes save;
//     state.BeforeSave(WholeHours(day, hour), error);
//     state.Save(save);
//
// It draws nothing, stops nobody and runs no script. The questions are const and may be asked by several threads at
// once, as long as nobody changes anything meanwhile. Whatever gives a bool gives false with the reason in `error`, and
// has changed nothing then. The records have to stay as long as the state.
#ifndef SEPTIM_STATE_STATE_H
#define SEPTIM_STATE_STATE_H

#include "septim/common/Bytes.h"
#include "septim/records/Records.h"
#include "septim/state/Rules.h"

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace septim::state
{
constexpr Id PLAYER = 0x14;           // The thing. No file has it.
constexpr Id PLAYER_BASE = 0x7;       // What he is, and what an owner names.
constexpr Id GOLD = 0xF;              // It never belongs to anybody.
constexpr Id FIRST_MADE = 0xFF000800; // The first number for what is made while playing.

struct Where
{
    Id room = 0; // Or land.
    std::array<float, 3> place{}, turn{};
    bool operator==(const Where& o) const { return room == o.room && place == o.place && turn == o.turn; }
};

struct Owner
{
    Id who = 0; // A person or a group. 0: nobody.
    Id global = 0;
    std::int32_t rank = 0;
    bool operator==(const Owner& o) const { return who == o.who && global == o.global && rank == o.rank; }
};

// The moving parts of a thing.
struct Movement
{
    std::string last;  // The one that ended last, by its name. Empty: it never moved.
    std::string going; // One that is still under way, and how many seconds.
    float seconds = 0;
    bool operator==(const Movement& o) const { return last == o.last && going == o.going && seconds == o.seconds; }
};

// How a thing came into the world while playing. It decides how long it stays.
enum class Maker : std::uint8_t
{
    Nobody,  // A game file has it.
    PutDown, // By the player: for ever.
    Dropped, // By another person, until that one is set back: ForgetDropped.
    Script,  // For ever.
    List,    // A creature from a list by level, until its room is set back.
    Spell,   // Until the spell ends, or its room is set back.
    MAKERS
};

// How a thing is now.
struct Now
{
    // As the records have it, with all changes in it: place, turn, size, count, owner and `off`. Also of a thing that
    // was made while playing. Of a door the lock and the owner may be those of the door on the other side.
    records::Thing thing;
    Id room = 0;         // Where it is now. 0: in none of the files that are on.
    bool gone = false;   // Taken, or done away with. It does not come on again by itself.
    bool locked = false; // thing.lock says how, also when it is not locked now.
    bool pushed = false; // It was only pushed: that goes back after days.
    bool moved = false;  // By a script, or carried and put down: that stays.
    bool empty = false;  // A plant that gave its fruit.
    bool broken = false; // Nobody can use it any more.
    std::uint8_t mapMark = 0;
    Movement movement;
    std::vector<Variable> variables;
    Marks marks; // Of a loose thing, but the owner, the size and the variables stand above.
    Maker maker = Maker::Nobody;
    Id from = 0; // Who dropped it, called it or drew it.

    bool There() const { return !gone && !thing.off; }
    bool IsOpen() const { return thing.open; } // A door.
};

struct Pile
{
    std::int32_t count = 1;
    Marks marks;
};
// All of one kind that a chest or a person has.
struct Held
{
    Id what = 0;
    std::int32_t count = 0;    // All together,
    std::int32_t ordinary = 0; // and those that are in no pile.
    std::vector<Pile> piles;
};

// What came out of a list by level.
struct Drawn
{
    Id what = 0;
    Pile pile;
};
// Draws so many times from a list. The level of the player and the lot are the matter of the caller.
using Draw = std::function<void(Id list, std::int32_t times, std::vector<Drawn>& out)>;

// Whether he may take a thing as his own. The rules for persons say that: whether he is the owner, of his group, or
// high enough in it.
enum class Whose
{
    His,    // It loses the mark of its owner.
    Another // It keeps that, or gets the owner of the chest or the room it was in.
};

// What a save says of the files that were on.
struct Files
{
    std::vector<std::string> missing; // On then and not now. What is known of their things is kept for later.
    std::vector<std::string> added;   // Now, and not then. Their things are as their records say.
};

class State
{
public:
    explicit State(const records::Records& records);
    State(const records::Records& records, const Rules& rules);
    State(State&&) noexcept;
    State& operator=(State&&) noexcept;
    ~State();

    const records::Records& Records() const;
    const Rules& Settings() const;

    // ---- Questions ----

    // False when there is no such thing: no file that is on has it, and it was not made while playing.
    bool Ask(Id thing, Now& now, std::string& error) const;
    // All that is in a room or land now, off or not, but nothing that is gone: first what its records have, and then
    // what came there.
    bool InRoom(Id room, std::vector<Now>& things, std::string& error) const;
    // What a chest or a person has. Those that come from lists are there after Ready.
    bool Inside(Id holder, std::vector<Held>& all, std::string& error) const;
    std::int32_t HowMany(Id holder, Id what) const; // 0 also when there is no such holder.

    // ---- One thing changes ----

    // By a push or a blow, or falling. After days it goes back, but not when it was moved or made before.
    bool Push(Id thing, const Where& where, std::string& error);
    // By a script, or carried.
    bool MoveTo(Id thing, const Where& where, std::string& error);
    // On or off. One that follows another thing cannot be switched: nothing happens, and that gives false.
    bool Switch(Id thing, bool on, std::string& error);
    // Gone for ever. A thing that was made while playing is not known any more then.
    bool Remove(Id thing, std::string& error);
    bool SetSize(Id thing, float size, std::string& error);
    // Of two doors that lead to each other the other one loses its owner.
    bool SetOwner(Id thing, const Owner& owner, std::string& error);
    bool Unlock(Id thing, std::string& error);
    // Without a level the one it has. An open door shuts.
    bool Lock(Id thing, std::optional<records::Lock> lock, std::string& error);
    bool SetOpen(Id door, bool open, std::string& error);
    bool SetEmpty(Id plant, bool empty, std::string& error);
    bool SetBroken(Id thing, bool broken, std::string& error);
    bool SetMapMark(Id thing, std::uint8_t mark, std::string& error);
    bool SetMovement(Id thing, const Movement& movement, std::string& error);
    bool SetVariable(Id thing, std::uint32_t number, double value, std::string& error);
    // Condition, charge and the like of a loose thing, and how many it is. Owner, size and variables in it do not
    // count.
    bool SetMarks(Id thing, std::int32_t count, const Marks& marks, std::string& error);

    // ---- Chests and bags ----

    // Draws what comes from lists, if that was not done yet: when somebody comes near for the first time, and again
    // after the chest was set back. For all in a room, or for one.
    bool Ready(Id room, const Draw& draw, std::string& error);
    bool ReadyOne(Id holder, const Draw& draw, std::string& error);
    bool Add(Id holder, Id what, const Pile& pile, std::string& error);
    // The ordinary ones go first, and then one pile after the other; or those of one pile, by its place in Held::piles.
    static constexpr int ANY = -1;
    bool TakeAway(Id holder, Id what, std::int32_t count, int pile, std::string& error);
    bool Give(Id from, Id to, Id what, std::int32_t count, int pile, Whose whose, std::string& error);
    // From the world into his bag.
    bool PickUp(Id thing, Id who, Whose whose, std::string& error);
    // From his bag into the world. One heap for all that are alike; a thing that is always there keeps its number.
    bool PutDown(Id who, Id what, std::int32_t count, int pile, const Where& where, std::vector<Id>& things,
                 std::string& error);

    // ---- Made while playing ----

    // 0 with the reason in `error`.
    Id Make(Id base, records::What what, const Where& where, Maker maker, Id from, std::string& error);
    // Of a thing that leaves nothing, as a spell that hit. If it was the last one made, its number is given again.
    bool ThrowAway(Id made, std::string& error);
    // A number for something that is no thing in the world, such as a potion that he brewed. It is kept until it is
    // given back.
    Id TakeNumber();
    bool GiveNumberBack(Id number);
    Id NextNumber() const; // That comes next, if it is free.
    // This person was set back: what he dropped goes, but nothing for a quest.
    void ForgetDropped(Id who);

    // ---- Days ----

    // He left it, at this hour: WholeHours.
    void Leave(Id room, std::int64_t hour);
    // He comes there. The order that counts: the things are ready (Ready), the scripts run once with the room as he
    // left it, then this, and after `setBack` Ready once more.
    bool ComeBack(Id room, std::int64_t hour, bool& setBack, std::string& error);
    // A script wants it to be set back when he comes the next time, whatever the hour. Then what was made there goes
    // too.
    void OrderSetBack(Id room);
    // The same as ComeBack for all rooms that he left and whose time is up. Before each save.
    bool BeforeSave(std::int64_t hour, std::string& error);

    // ---- Saves ----

    // The same state always gives the same bytes, whatever the order of the files.
    void Save(common::Bytes& bytes) const;
    // Instead of all that is here. Refused when it is damaged, or when the main file is another one. States of files
    // that are not on are kept, go into the next save, and are there again when the file is.
    bool Load(const std::uint8_t* bytes, std::size_t size, Files& files, std::string& error);

    // Things of which something is known, and how many of those wait for a file that is not on.
    std::size_t Known() const;
    std::size_t Waiting() const;

    struct Table; // In src/Table.h.

private:
    std::unique_ptr<Table> table;
};
} // namespace septim::state

#endif
