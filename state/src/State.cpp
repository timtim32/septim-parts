#include "Table.h"

#include <cmath>

namespace septim::state
{
using records::Thing;
using records::What;

std::string Hex(Id id)
{
    std::string text(8, '0');
    for (std::size_t i = 0; i < 8; ++i)
        text[i] = "0123456789ABCDEF"[id >> (28 - 4 * i) & 0xF];
    return text;
}
bool Fail(std::string& error, const char* what, Id id)
{
    error = Hex(id) + ": " + what;
    return false;
}
bool Finite(const std::array<float, 3>& three)
{
    return std::isfinite(three[0]) && std::isfinite(three[1]) && std::isfinite(three[2]);
}

// ---- Names ----

bool SameName(const std::string& a, const std::string& b)
{
    return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                      [](char x, char y) { return SmallLetter(x) == SmallLetter(y); });
}
bool NameBefore(const std::string& a, const std::string& b)
{
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(),
                                        [](char x, char y) { return SmallLetter(x) < SmallLetter(y); });
}

Names::Names(const records::Records& records) : names(FIRST_FILE), fileAt(FIRST_FILE, -1)
{
    for (const records::FileOn& file : records.Files())
    {
        nameAt.push_back(names.size());
        fileAt.push_back(static_cast<int>(nameAt.size()) - 1);
        names.push_back(file.name);
    }
}
Key Names::ToKey(Id id) const
{
    if (id < 0x800)
        return KeyOf(OWN, id);
    const std::size_t file = id >> 24;
    if (file == 0xFF)
        return KeyOf(MADE, id);
    return file < nameAt.size() ? KeyOf(nameAt[file], id) : 0;
}
Id Names::ToId(Key key) const
{
    const std::size_t name = NameOf(key);
    const Id digits = static_cast<Id>(key & DIGITS);
    if (name == OWN)
        return digits;
    if (name == MADE)
        return 0xFF000000 | digits;
    return name < names.size() && fileAt[name] >= 0 ? static_cast<Id>(fileAt[name]) << 24 | digits : 0;
}
std::size_t Names::PlaceOf(const std::string& file)
{
    for (std::size_t i = FIRST_FILE; i < names.size(); ++i)
        if (SameName(names[i], file))
            return i;
    names.push_back(file);
    fileAt.push_back(-1);
    return names.size() - 1;
}

// ---- Things ----

const Changed* State::Table::Find(Key key, What what) const
{
    const auto found = things.find(key);
    return key != 0 && found != things.end() && found->second.what == what ? &found->second : nullptr;
}
Changed State::Table::Copy(Key key, What what) const
{
    const Changed* const known = Find(key, what);
    Changed changed = known != nullptr ? *known : Changed();
    changed.what = what;
    return changed;
}
void State::Table::Keep(Key key, Changed changed)
{
    if (changed.Nothing())
        things.erase(key);
    else
        things[key] = std::move(changed);
}

bool State::Table::Start(Id id, Thing& thing, std::string& error) const
{
    error.clear();
    thing = Thing();
    if (id == PLAYER)
    {
        thing.id = PLAYER;
        thing.base = PLAYER_BASE;
        thing.what = What::Person;
        thing.flags = records::FORM_ALWAYS;
        return true;
    }
    if (id >> 24 != 0xFF)
        return records->ReadThing(id, thing, error);
    const auto found = things.find(names.ToKey(id));
    if (found == things.end() || !found->second.made)
        return Fail(error, "nothing was made with this number", id);
    const Changed& changed = found->second;
    thing.id = id;
    thing.base = names.ToId(changed.made->base);
    thing.what = changed.what;
    if (thing.base == 0)
        return Fail(error, "the file of what it is, is not on", id);
    if (id == 0 || (thing.base >> 24 != 0xFF && !records->Find(thing.base)))
        return Fail(error, "what it is does not exist any more", id);
    return true;
}

std::optional<Thing> State::Table::OtherSide(const Thing& door) const
{
    Thing other;
    std::string error;
    if (door.exit && door.exit->door != door.id && records->ReadThing(door.exit->door, other, error) && other.exit &&
        other.exit->door == door.id)
        return other;
    return std::nullopt;
}

namespace
{
OwnerK StartsWith(const Names& names, const Thing& thing)
{
    return {names.ToKey(thing.owner), names.ToKey(thing.ownerGlobal), thing.ownerRank};
}
std::optional<LockK> LockAtStart(const Names& names, const Thing& thing)
{
    if (!thing.lock)
        return std::nullopt;
    return LockK{true, thing.lock->leveled, thing.lock->level, names.ToKey(thing.lock->key)};
}
} // namespace

// This side first, then the other one.
OwnerK State::Table::OwnerOf(const Thing& thing, const Changed* changed) const
{
    const OwnerK own = changed != nullptr && changed->owner ? *changed->owner : StartsWith(names, thing);
    if (own.who != 0)
        return own;
    if (const std::optional<Thing> other = OtherSide(thing))
    {
        const Changed* const its = Find(names.ToKey(other->id), other->what);
        return its != nullptr && its->owner ? *its->owner : StartsWith(names, *other);
    }
    return own;
}
std::optional<LockK> State::Table::LockOf(const Thing& thing, const Changed* changed) const
{
    if (changed != nullptr && changed->lock)
        return changed->lock;
    if (thing.lock)
        return LockAtStart(names, thing);
    if (const std::optional<Thing> other = OtherSide(thing))
    {
        const Changed* const its = Find(names.ToKey(other->id), other->what);
        return its != nullptr && its->lock ? its->lock : LockAtStart(names, *other);
    }
    return std::nullopt;
}

// In a row of things that follow each other the first one says it, turned round for each that is there against it. As
// `records` has it at the start: one that comes back to itself, or follows what is not there, is the first.
bool State::Table::IsOff(const Thing& thing, const Changed* changed) const
{
    std::vector<Id> before{thing.id};
    Thing at = thing;
    bool turned = false;
    while (at.follows != 0 && std::find(before.begin(), before.end(), at.follows) == before.end())
    {
        Thing parent;
        std::string error;
        if (!records->ReadThing(at.follows, parent, error))
            break;
        turned = turned != at.against;
        before.push_back(parent.id);
        at = parent;
        changed = Find(names.ToKey(at.id), at.what);
    }
    const bool off = changed != nullptr && changed->on ? !*changed->on : (at.flags & records::FORM_STARTS_OFF) != 0;
    return off != turned;
}

void State::Table::Fill(Now& now) const
{
    Thing& thing = now.thing;
    const auto id = [this](Key key) { return names.ToId(key); };
    const Key key = names.ToKey(thing.id);
    const Changed* const changed = Find(key, thing.what);
    if (!things.empty()) // Or it is all as the records have it.
        thing.off = IsOff(thing, changed);
    if (const std::optional<LockK> lock = LockOf(thing, changed))
    {
        thing.lock = records::Lock{lock->level, id(lock->key), lock->leveled};
        now.locked = lock->locked;
    }
    const OwnerK owner = OwnerOf(thing, changed);
    thing.owner = id(owner.who);
    thing.ownerGlobal = id(owner.global);
    thing.ownerRank = owner.rank;
    if (changed == nullptr)
        return;
    now.gone = changed->gone;
    now.empty = changed->empty;
    now.broken = changed->broken;
    now.mapMark = changed->mapMark;
    now.movement = changed->movement;
    now.variables = changed->variables;
    now.marks = Turned<Id>(changed->marks, id);
    thing.open = thing.open != changed->otherWay;
    thing.size = changed->size.value_or(thing.size);
    thing.count = changed->count.value_or(thing.count);
    if (changed->where)
    {
        thing.place = changed->where->place;
        thing.turn = changed->where->turn;
        now.room = id(changed->where->room);
        now.pushed = !changed->ordered;
        now.moved = changed->ordered;
    }
    if (changed->made)
    {
        now.maker = changed->made->maker;
        now.from = id(changed->made->from);
    }
}

Id State::Table::HomeOf(Key key, const Changed& changed) const
{
    if (changed.made)
        return changed.where ? names.ToId(changed.where->room) : 0;
    const records::RoomPlace* const room = records->RoomOf(names.ToId(key));
    return room != nullptr ? room->id : 0;
}

bool State::Table::ForQuest(Key what) const
{
    const auto form = records->Find(names.ToId(what));
    return form && (form->flags & records::FORM_ALWAYS) != 0;
}
bool State::Table::Food(Key what) const
{
    records::Base base;
    std::string error;
    return records->ReadBase(names.ToId(what), base, error) && base.food;
}

// ---- State ----

State::State(const records::Records& records) : State(records, RulesOf(records)) {}
State::State(const records::Records& records, const Rules& rules) : table(std::make_unique<Table>(records, rules)) {}
State::State(State&&) noexcept = default;
State& State::operator=(State&&) noexcept = default;
State::~State() = default;

const records::Records& State::Records() const { return *table->records; }
const Rules& State::Settings() const { return table->rules; }
std::size_t State::Known() const { return table->things.size(); }
std::size_t State::Waiting() const
{
    return static_cast<std::size_t>(std::count_if(table->things.begin(), table->things.end(),
                                                  [this](const auto& one)
                                                  {
                                                      const auto& made = one.second.made;
                                                      return !table->names.IsOn(one.first) ||
                                                             (made && !table->names.IsOn(made->base));
                                                  }));
}

bool State::Ask(Id thing, Now& now, std::string& error) const
{
    now = Now();
    if (!table->Start(thing, now.thing, error))
        return false;
    if (const records::RoomPlace* const room = table->records->RoomOf(thing))
        now.room = room->id;
    table->Fill(now);
    return true;
}

bool State::InRoom(Id room, std::vector<Now>& all, std::string& error) const
{
    all.clear();
    records::Room start;
    if (!table->records->ReadRoom(room, start, error))
        return false;
    const auto stays = [room](const Now& now) { return !now.gone && now.room == room; };
    // The room that keeps what is always there in a world has it all in its record; but each stands on some land.
    const bool keeper = table->records->FindRoom(room)->keeper;
    for (const Thing& thing : start.things)
    {
        Now now;
        now.thing = thing;
        const records::RoomPlace* const land = keeper ? table->records->RoomOf(thing.id) : nullptr;
        now.room = land != nullptr ? land->id : room;
        table->Fill(now);
        if (stays(now))
            all.push_back(std::move(now));
    }
    const std::size_t own = all.size();
    const Key here = table->names.ToKey(room);
    for (const auto& [key, changed] : table->things)
    {
        if (!changed.where || changed.where->room != here || changed.gone || key == PLAYER_KEY)
            continue;
        const Id id = table->names.ToId(key);
        const auto is = [id](const Now& now) { return now.thing.id == id; };
        Now now;
        std::string why;
        // One of the room itself is there already.
        if (id != 0 && std::none_of(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(own), is) &&
            Ask(id, now, why) && stays(now))
            all.push_back(std::move(now));
    }
    return true;
}

namespace
{
// Reads the thing, lets `work` change what is known of it, and keeps that when it went well.
template <class Work> bool Changing(State::Table& table, Id id, std::string& error, const Work& work)
{
    Thing start;
    if (!table.Start(id, start, error))
        return false;
    const Key key = table.names.ToKey(id);
    Changed changed = table.Copy(key, start.what);
    if (!work(start, changed))
        return false;
    table.Keep(key, std::move(changed));
    return true;
}
} // namespace

bool State::Push(Id thing, const Where& where, std::string& error)
{
    const Key room = table->names.ToKey(where.room);
    if (table->records->FindRoom(where.room) == nullptr || !Finite(where.place) || !Finite(where.turn))
        return Fail(error, "pushed to no room or no place", thing);
    return Changing(*table, thing, error,
                    [&](const Thing& start, Changed& changed)
                    {
                        const records::RoomPlace* const home = table->records->RoomOf(thing);
                        if (!changed.ordered && home != nullptr && home->id == where.room &&
                            start.place == where.place && start.turn == where.turn)
                            changed.where.reset();
                        else
                            changed.where = WhereK{room, where.place, where.turn};
                        return true;
                    });
}
bool State::MoveTo(Id thing, const Where& where, std::string& error)
{
    const Key room = table->names.ToKey(where.room);
    if (table->records->FindRoom(where.room) == nullptr || !Finite(where.place) || !Finite(where.turn))
        return Fail(error, "moved to no room or no place", thing);
    return Changing(*table, thing, error,
                    [&](const Thing&, Changed& changed)
                    {
                        changed.where = WhereK{room, where.place, where.turn};
                        changed.ordered = true;
                        return true;
                    });
}
bool State::Switch(Id thing, bool on, std::string& error)
{
    return Changing(*table, thing, error,
                    [&](const Thing& start, Changed& changed)
                    {
                        if (start.follows != 0)
                            return Fail(error, "it follows another thing, so nobody can switch it", thing);
                        changed.on.reset();
                        if (on == ((start.flags & records::FORM_STARTS_OFF) != 0))
                            changed.on = on;
                        return true;
                    });
}
bool State::Remove(Id thing, std::string& error)
{
    if (thing == PLAYER)
        return Fail(error, "the player cannot go", thing);
    Thing start;
    if (!table->Start(thing, start, error))
        return false;
    const Key key = table->names.ToKey(thing);
    if (IsMade(key))
    {
        table->things.erase(key);
        return true;
    }
    Changed gone;
    gone.what = start.what;
    gone.gone = true;
    table->Keep(key, gone);
    return true;
}
bool State::SetSize(Id thing, float size, std::string& error)
{
    if (!std::isfinite(size) || size <= 0)
        return Fail(error, "no size", thing);
    return Changing(*table, thing, error,
                    [&](const Thing& start, Changed& changed)
                    {
                        changed.size.reset();
                        if (size != start.size)
                            changed.size = size;
                        return true;
                    });
}
bool State::SetOwner(Id thing, const Owner& owner, std::string& error)
{
    const auto set = [&](const Thing& start, Changed& changed, const Owner& its)
    {
        const OwnerK wanted{table->names.ToKey(its.who), table->names.ToKey(its.global), its.rank};
        changed.owner.reset();
        if (!(wanted == StartsWith(table->names, start)))
            changed.owner = wanted;
        return true;
    };
    std::optional<Thing> other;
    if (!Changing(*table, thing, error,
                  [&](const Thing& start, Changed& changed)
                  {
                      other = table->OtherSide(start);
                      return set(start, changed, owner);
                  }))
        return false;
    return !other || Changing(*table, other->id, error,
                              [&](const Thing& start, Changed& changed) { return set(start, changed, Owner()); });
}

namespace
{
// Of two doors it is the one that has a lock: this one first.
template <class Work> bool ChangingLock(State::Table& table, Id id, std::string& error, const Work& work)
{
    Thing start;
    if (!table.Start(id, start, error))
        return false;
    const Changed* const changed = table.Find(table.names.ToKey(id), start.what);
    if (!start.lock && (changed == nullptr || !changed->lock))
        if (const std::optional<Thing> other = table.OtherSide(start))
        {
            const Changed* const its = table.Find(table.names.ToKey(other->id), other->what);
            if (other->lock || (its != nullptr && its->lock))
                id = other->id;
        }
    return Changing(table, id, error,
                    [&](const Thing& at, Changed& its)
                    {
                        const std::optional<LockK> before = LockAtStart(table.names, at);
                        std::optional<LockK> lock = its.lock ? its.lock : before;
                        if (!work(lock))
                            return false;
                        its.lock.reset();
                        if (!(lock == before))
                            its.lock = lock;
                        return true;
                    });
}
} // namespace

bool State::Unlock(Id thing, std::string& error)
{
    return ChangingLock(*table, thing, error,
                        [](std::optional<LockK>& lock)
                        {
                            if (lock)
                                lock->locked = false;
                            return true;
                        });
}
bool State::Lock(Id thing, std::optional<records::Lock> with, std::string& error)
{
    const bool locked = ChangingLock(*table, thing, error,
                                     [&](std::optional<LockK>& lock)
                                     {
                                         if (!lock)
                                             lock = LockK();
                                         lock->locked = true;
                                         if (with)
                                         {
                                             lock->level = with->level;
                                             lock->leveled = with->leveled;
                                             lock->key = table->names.ToKey(with->key);
                                         }
                                         return true;
                                     });
    return locked && SetOpen(thing, false, error);
}

bool State::SetOpen(Id door, bool open, std::string& error)
{
    return Changing(*table, door, error,
                    [&](const Thing& start, Changed& changed)
                    {
                        changed.otherWay = open != start.open;
                        return true;
                    });
}
bool State::SetEmpty(Id plant, bool empty, std::string& error)
{
    return Changing(*table, plant, error,
                    [&](const Thing&, Changed& changed)
                    {
                        changed.empty = empty;
                        return true;
                    });
}
bool State::SetBroken(Id thing, bool broken, std::string& error)
{
    return Changing(*table, thing, error,
                    [&](const Thing&, Changed& changed)
                    {
                        changed.broken = broken;
                        return true;
                    });
}
bool State::SetMapMark(Id thing, std::uint8_t mark, std::string& error)
{
    return Changing(*table, thing, error,
                    [&](const Thing&, Changed& changed)
                    {
                        changed.mapMark = mark;
                        return true;
                    });
}
bool State::SetMovement(Id thing, const Movement& movement, std::string& error)
{
    if (!std::isfinite(movement.seconds))
        return Fail(error, "a movement at no moment", thing);
    return Changing(*table, thing, error,
                    [&](const Thing&, Changed& changed)
                    {
                        changed.movement = movement;
                        return true;
                    });
}
bool State::SetVariable(Id thing, std::uint32_t number, double value, std::string& error)
{
    if (!std::isfinite(value))
        return Fail(error, "a variable without a value", thing);
    return Changing(*table, thing, error,
                    [&](const Thing&, Changed& changed)
                    {
                        auto& all = changed.variables;
                        const auto at = std::partition_point(all.begin(), all.end(),
                                                             [&](const Variable& v) { return v.number < number; });
                        const bool there = at != all.end() && at->number == number;
                        if (value == 0 && there)
                            all.erase(at);
                        else if (value != 0 && there)
                            at->value = value;
                        else if (value != 0)
                            all.insert(at, {number, value});
                        return true;
                    });
}
} // namespace septim::state
