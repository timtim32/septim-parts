// What State keeps, and how it names things.
#ifndef SEPTIM_STATE_TABLE_H
#define SEPTIM_STATE_TABLE_H

#include "septim/records/Kinds.h"
#include "septim/state/State.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

namespace septim::state
{
// A form by the name of its file: which name, by its place in Names, and then the last six digits. So nothing changes
// with the order of the files, and what belongs to a file that is not on has a name too. 0: nothing.
using Key = std::uint64_t;
constexpr Key OWN = 0;  // The first name is that of the game itself, for all numbers below 800,
constexpr Key MADE = 1; // and the second is for what is made while playing.
constexpr Key FIRST_FILE = 2;
constexpr std::uint32_t DIGITS = 0xFFFFFF;
constexpr Key KeyOf(Key name, std::uint32_t digits) { return name << 24 | (digits & DIGITS); }
constexpr std::size_t NameOf(Key key) { return static_cast<std::size_t>(key >> 24); }
constexpr bool IsMade(Key key) { return NameOf(key) == MADE; }
constexpr Key PLAYER_KEY = PLAYER;

inline char SmallLetter(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }
bool SameName(const std::string& a, const std::string& b);
bool NameBefore(const std::string& a, const std::string& b);

class Names
{
public:
    explicit Names(const records::Records& records);
    Key ToKey(Id id) const; // 0 for nothing, and for a number of no file.
    Id ToId(Key key) const; // 0 for nothing, and when its file is not on.
    bool IsOn(Key key) const { return key == 0 || ToId(key) != 0; }
    // The place of a file, which gets one if it has none.
    std::size_t PlaceOf(const std::string& file);
    const std::string& NameAt(std::size_t place) const { return names[place]; }
    std::size_t Count() const { return names.size(); }

private:
    std::vector<std::string> names;
    std::vector<int> fileAt;         // For each name its place in Files(), or -1.
    std::vector<std::size_t> nameAt; // The other way round.
};

using MarksK = MarksOf<Key>;
template <class To, class From, class Map> MarksOf<To> Turned(const MarksOf<From>& from, const Map& map)
{
    MarksOf<To> to;
    static_cast<PlainMarks&>(to) = from;
    to.owner = map(from.owner);
    to.ownerGlobal = map(from.ownerGlobal);
    to.poison = map(from.poison);
    to.list = map(from.list);
    to.thing = map(from.thing);
    return to;
}

struct PileK
{
    std::int32_t count = 1;
    MarksK marks;
    bool operator==(const PileK& o) const { return count == o.count && marks == o.marks; }
};
struct Line
{
    Key what = 0;
    std::int64_t difference = 0;
    std::vector<PileK> piles;
    bool operator==(const Line& o) const { return what == o.what && difference == o.difference && piles == o.piles; }
};
struct Bag
{
    bool drawn = false; // From its lists.
    std::vector<Line> lines;
    bool operator==(const Bag& o) const { return drawn == o.drawn && lines == o.lines; }
};

struct WhereK
{
    Key room = 0;
    std::array<float, 3> place{}, turn{};
    bool operator==(const WhereK& o) const { return room == o.room && place == o.place && turn == o.turn; }
};
struct OwnerK
{
    Key who = 0, global = 0;
    std::int32_t rank = 0;
    bool operator==(const OwnerK& o) const { return who == o.who && global == o.global && rank == o.rank; }
};
struct LockK
{
    bool locked = false, leveled = false;
    std::uint8_t level = 0;
    Key key = 0;
    bool operator==(const LockK& o) const
    {
        return locked == o.locked && leveled == o.leveled && level == o.level && key == o.key;
    }
};
struct MadeK
{
    Key base = 0, from = 0;
    Maker maker = Maker::Nobody;
    bool operator==(const MadeK& o) const { return base == o.base && from == o.from && maker == o.maker; }
};

// What is known of one thing. Everything as it is here: nothing is known.
struct Changed
{
    records::What what = records::What::Object; // When the records say otherwise, none of this counts.
    bool gone = false;
    bool ordered = false;  // `where` comes from more than pushes.
    bool otherWay = false; // A door stands other than at the start.
    bool empty = false, broken = false;
    std::uint8_t mapMark = 0;
    std::optional<bool> on;
    std::optional<WhereK> where;
    std::optional<float> size;
    std::optional<OwnerK> owner;
    std::optional<LockK> lock;
    std::optional<std::int32_t> count;
    std::optional<MadeK> made; // Then where, count and the like are all there is.
    Movement movement;
    std::vector<Variable> variables; // By their number.
    MarksK marks;
    Bag bag;

    auto All() const
    {
        return std::tie(gone, ordered, otherWay, empty, broken, mapMark, on, where, size, owner, lock, count, made,
                        movement, variables, marks, bag);
    }
    bool Nothing() const { return All() == Changed().All(); }
};

// A room that he left, or that is to be set back.
struct Left
{
    std::optional<std::int64_t> hour; // Nothing while he is there, or when he never was.
    bool ordered = false;
};

struct HeldK
{
    Key what = 0;
    std::optional<std::int32_t> record; // What the record of the chest says; nothing when it does not name it.
    std::int32_t count = 0, ordinary = 0;
    const Line* line = nullptr;
};

struct State::Table
{
    Table(const records::Records& r, const Rules& s) : records(&r), rules(s), names(r) {}

    const records::Records* records;
    Rules rules;
    Names names;
    std::map<Key, Changed> things; // Without those of which nothing is known.
    std::map<Key, Left> rooms;
    std::set<Id> numbers; // From FF000800, that are given to what is no thing in the world.
    Id next = FIRST_MADE;

    // How it is at the start, with the number of that; for a made thing what Changed::made says.
    bool Start(Id id, records::Thing& thing, std::string& error) const;
    // Null when nothing is known.
    const Changed* Find(Key key, records::What what) const;
    // What is known, to be changed and kept. Nothing known is not kept.
    Changed Copy(Key key, records::What what) const;
    void Keep(Key key, Changed changed);

    // `now` has the thing as the records have it.
    void Fill(Now& now) const;
    bool IsOff(const records::Thing& thing, const Changed* changed) const;
    // The door on the other side, when it leads back to this one.
    std::optional<records::Thing> OtherSide(const records::Thing& door) const;
    OwnerK OwnerOf(const records::Thing& thing, const Changed* changed) const;
    std::optional<LockK> LockOf(const records::Thing& thing, const Changed* changed) const;
    Id HomeOf(Key key, const Changed& changed) const; // The room whose days count for it.

    bool ForQuest(Key what) const;
    bool Food(Key what) const;

    // Chests: `contents` is what the record of the holder says.
    struct Holder
    {
        Key key = 0;
        records::Thing thing;
        records::Contents contents;
        bool drawn = false;
        std::vector<HeldK> held;
    };
    bool Open(Id id, Holder& holder, std::string& error) const;
    bool IsList(Id id) const;
    void Put(const Holder& holder, Key what, const PileK& pile, Source from);
    // Nothing is taken when there are not so many.
    bool Take(Holder& holder, Key what, std::int32_t count, int pile, std::vector<PileK>& out, std::string& error);

    Key NewNumber();
    void SetBack(Id room, bool all);
};

constexpr std::int32_t MOST = 1000000000; // Pieces at once.
bool Fail(std::string& error, const char* what, Id id);
std::string Hex(Id id);
bool Finite(const std::array<float, 3>& three);
} // namespace septim::state

#endif
