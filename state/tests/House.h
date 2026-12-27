// Two rooms with one of everything, and small files that change something of it or bring their own.
#ifndef SEPTIM_STATE_TESTS_HOUSE_H
#define SEPTIM_STATE_TESTS_HOUSE_H

#include "Anybody.h"
#include "Check.h"

#include <algorithm>
#include <functional>
#include <map>
#include <memory>

namespace house
{
using namespace septim::state;
using namespace anybody;
using septim::common::Bytes;

constexpr const char* G = "Oblivion.esm";
constexpr Id SWORD = 0xA00, LOAF = 0xA01, CUP = 0xA02, ARROW = 0xA03, LETTER = 0xA04, LIST = 0xA05;
constexpr Id CHEST = 0xA10, BARREL = 0xA11, SAFE = 0xA12, DOOR = 0xA20, PLANT = 0xA21, LAMP = 0xA22;
constexpr Id SOMEBODY = 0xA30;
constexpr Id ROOM = 0x900, SHOP = 0x901; // The shop is somebody's.
constexpr Id A_CUP = 0x920, A_LOAF = 0x921, A_CHEST = 0x922, A_BARREL = 0x923, A_SAFE = 0x924, A_PLANT = 0x925,
             A_KEEPSAKE = 0x926, A_DOOR = 0x927, OTHER_DOOR = 0x928, A_HEAP = 0x929, SHOP_CUP = 0x92A,
             SHOP_CHEST = 0x92B;
constexpr Id SWITCHED = 0x930, CHILD = 0x931, AGAINST = 0x932, GRANDCHILD = 0x933; // In a row.

struct OneRoom
{
    Owner owner;
    std::vector<Thing> things;
};
// What is in a file. In its numbers 00 is the main file and 01 the file itself.
struct Inside
{
    std::map<Id, Kind> kinds;
    std::map<Id, Contents> contents;
    std::map<Id, OneRoom> rooms;
};
struct File
{
    std::string name;
    int written; // The older one comes first.
    Inside inside;
};

inline Thing Ref(Id id, Id base, float x)
{
    Thing thing;
    thing.id = id;
    thing.base = base;
    thing.place = {x, 0, 0};
    return thing;
}
inline Thing Always(Thing thing)
{
    thing.always = true;
    return thing;
}
inline Thing Locked(Thing thing, std::uint8_t level, bool leveled = false)
{
    thing.lock = Lock{level, 0, leveled};
    return thing;
}
inline Thing Follows(Thing thing, Id other, bool against = false)
{
    thing.follows = other;
    thing.against = against;
    return thing;
}
inline Thing Leads(Thing thing, Id to)
{
    thing.leadsTo = to;
    return thing;
}
inline Thing Owned(Thing thing)
{
    thing.owner.who = SOMEBODY;
    return thing;
}
inline Thing Off(Thing thing)
{
    thing.startsOff = true;
    return thing;
}

inline Inside Main()
{
    Kind plain, food, quest, never, list, holds;
    food.food = quest.quest = never.neverOwned = list.list = holds.holds = true;
    Thing heap = Ref(A_HEAP, ARROW, 9);
    heap.count = 20;
    Inside in;
    in.kinds = {{SWORD, plain}, {LOAF, food},    {GOLD, plain},  {CUP, plain},         {LETTER, quest},
                {ARROW, never}, {LIST, list},    {CHEST, holds}, {DOOR, plain},        {PLANT, plain},
                {LAMP, plain},  {BARREL, holds}, {SAFE, holds},  {PLAYER_BASE, holds}, {SOMEBODY, holds}};
    in.contents = {{CHEST, {{{ARROW, 10}}, false}},
                   {BARREL, {{{LIST, 2}, {LOAF, 3}}, true}},
                   {SAFE, {{{LIST, 1}, {LETTER, 1}, {CUP, 4}}, true}},
                   {PLAYER_BASE, {}},
                   {SOMEBODY, {}}};
    in.rooms[ROOM].things = {Always(Ref(A_KEEPSAKE, CUP, 6)),
                             Always(Leads(Ref(A_DOOR, DOOR, 7), OTHER_DOOR)),
                             Ref(A_CUP, CUP, 1),
                             Ref(A_LOAF, LOAF, 2),
                             Locked(Ref(A_CHEST, CHEST, 3), 20),
                             Locked(Ref(A_BARREL, BARREL, 4), 30, true),
                             Locked(Ref(A_SAFE, SAFE, 5), 40),
                             Ref(A_PLANT, PLANT, 8),
                             heap,
                             Ref(SWITCHED, LAMP, 10),
                             Follows(Ref(CHILD, LAMP, 11), SWITCHED),
                             Follows(Ref(AGAINST, LAMP, 12), CHILD, true),
                             Follows(Ref(GRANDCHILD, LAMP, 13), AGAINST)};
    in.rooms[SHOP].owner.who = SOMEBODY;
    in.rooms[SHOP].things = {Always(Owned(Locked(Leads(Ref(OTHER_DOOR, DOOR, 1), A_DOOR), 60))), Ref(SHOP_CUP, CUP, 2),
                             Owned(Ref(SHOP_CHEST, CHEST, 3))};
    return in;
}
inline File MainFile() { return {G, 0, Main()}; }

// All files of a player over each other; what a later one has of a thing or a chest counts whole.
class Player final : public Start
{
public:
    explicit Player(std::vector<File> files)
    {
        std::stable_sort(files.begin(), files.end(),
                         [](const File& a, const File& b) { return a.written < b.written; });
        for (const File& file : files)
        {
            const Id own = static_cast<Id>(names.size());
            const auto to = [own](Id id) { return id >> 24 == 0 ? id : own << 24 | (id & 0xFFFFFF); };
            names.push_back(file.name);
            for (const auto& [id, kind] : file.inside.kinds)
                kinds[to(id)] = kind;
            for (const auto& [id, contents] : file.inside.contents)
            {
                Contents& its = chests[to(id)] = contents;
                for (Contents::Line& line : its.lines)
                    line.what = to(line.what);
            }
            for (const auto& [id, room] : file.inside.rooms)
            {
                OneRoom& its = rooms.try_emplace(to(id), OneRoom{room.owner, {}}).first->second;
                for (Thing thing : room.things)
                {
                    thing.id = to(thing.id);
                    thing.base = to(thing.base);
                    const auto same = std::find_if(its.things.begin(), its.things.end(),
                                                   [&](const Thing& one) { return one.id == thing.id; });
                    if (same != its.things.end())
                        *same = thing;
                    else
                        its.things.push_back(thing);
                }
            }
        }
        for (auto& [id, room] : rooms)
            for (Thing& thing : room.things)
                thing.off = IsOff(thing);
    }
    const Start& operator*() const { return *this; }

    std::vector<std::string> Files() const override { return names; }
    bool ReadThing(Id id, Thing& thing, std::string& error) const override
    {
        const Thing* const found = Find(id).second;
        if (found == nullptr)
            return No(error);
        thing = *found;
        return true;
    }
    bool ReadRoom(Id room, std::vector<Thing>& things, std::string& error) const override
    {
        const auto found = rooms.find(room);
        if (found == rooms.end())
            return No(error);
        things = found->second.things;
        return true;
    }
    Id RoomOf(Id thing) const override { return Find(thing).first; }
    bool IsRoom(Id room) const override { return rooms.count(room) != 0; }
    Owner OwnerOfRoom(Id room) const override { return IsRoom(room) ? rooms.at(room).owner : Owner(); }
    std::optional<Kind> KindOf(Id base) const override
    {
        const auto found = kinds.find(base);
        return found == kinds.end() ? std::nullopt : std::optional<Kind>(found->second);
    }
    bool ReadContents(Id base, Contents& contents, std::string& error) const override
    {
        const auto found = chests.find(base);
        if (found == chests.end())
            return No(error);
        contents = found->second;
        return true;
    }

private:
    static bool No(std::string& error)
    {
        error = "there is no such thing";
        return false;
    }
    std::pair<Id, const Thing*> Find(Id id) const
    {
        for (const auto& [room, its] : rooms)
            for (const Thing& thing : its.things)
                if (thing.id == id)
                    return {room, &thing};
        return {0, nullptr};
    }
    bool IsOff(const Thing& thing) const
    {
        const Thing* const other = Find(thing.follows).second;
        return other != nullptr ? IsOff(*other) != thing.against : thing.startsOff;
    }

    std::vector<std::string> names;
    std::map<Id, Kind> kinds;
    std::map<Id, Contents> chests;
    std::map<Id, OneRoom> rooms;
};
} // namespace house

#endif
