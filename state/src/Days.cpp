#include "Table.h"

namespace septim::state
{
// ---- Made while playing ----

Key State::Table::NewNumber()
{
    // The numbers are never all in use: that would be 16 million things.
    for (;; next = next == 0xFFFFFFFF ? FIRST_MADE : next + 1)
        if (things.find(KeyOf(MADE, next)) == things.end() && numbers.find(next) == numbers.end())
            break;
    const Key key = KeyOf(MADE, next);
    next = next == 0xFFFFFFFF ? FIRST_MADE : next + 1;
    return key;
}

Id State::Make(Id base, records::What what, const Where& where, Maker maker, Id from, std::string& error)
{
    error.clear();
    const bool known = table->records->Find(base) || base >= FIRST_MADE;
    if (!known || maker == Maker::Nobody || maker >= Maker::MAKERS || table->records->FindRoom(where.room) == nullptr ||
        !Finite(where.place) || !Finite(where.turn))
    {
        Fail(error, "cannot be made, or not there", base);
        return 0;
    }
    Changed changed;
    changed.what = what;
    changed.where = WhereK{table->names.ToKey(where.room), where.place, where.turn};
    changed.ordered = true;
    changed.made = MadeK{table->names.ToKey(base), table->names.ToKey(from), maker};
    const Key key = table->NewNumber();
    table->Keep(key, std::move(changed));
    return table->names.ToId(key);
}
bool State::ThrowAway(Id made, std::string& error)
{
    const Key key = table->names.ToKey(made);
    if (!IsMade(key) || table->things.erase(key) == 0)
        return Fail(error, "nothing was made with this number", made);
    if (made + 1 == table->next)
        table->next = made;
    return true;
}
Id State::TakeNumber()
{
    const Id number = table->names.ToId(table->NewNumber());
    table->numbers.insert(number);
    return number;
}
bool State::GiveNumberBack(Id number)
{
    if (table->numbers.erase(number) == 0)
        return false;
    if (number + 1 == table->next)
        table->next = number;
    return true;
}
Id State::NextNumber() const { return table->next; }

void State::ForgetDropped(Id who)
{
    const Key from = table->names.ToKey(who);
    for (auto it = table->things.begin(); it != table->things.end();)
    {
        const auto& made = it->second.made;
        const bool goes =
            made && made->maker == Maker::Dropped && made->from == from && from != 0 && !table->ForQuest(made->base);
        it = goes ? table->things.erase(it) : std::next(it);
    }
}

// ---- Days ----

// One rule for a room that he comes back to and for one that he does not. What is not named here stays: taken things,
// doors, locks, what is on or off, what was moved, and variables. Persons and creatures are a matter of their own.
void State::Table::SetBack(Id room, bool all)
{
    std::vector<Key> here;
    for (const auto& [key, changed] : things)
        if (HomeOf(key, changed) == room && room != 0)
            here.push_back(key);
    for (const Key key : here)
    {
        const Id id = names.ToId(key);
        const Changed& known = things.at(key);
        if (known.made)
        {
            const Maker maker = known.made->maker;
            if ((all || maker == Maker::List || maker == Maker::Spell) && !ForQuest(known.made->base))
                things.erase(key);
            else if (known.empty)
            {
                Changed changed = known;
                changed.empty = false;
                Keep(key, std::move(changed));
            }
            continue;
        }
        records::Thing start;
        std::string error;
        if (known.what != records::What::Object || !Start(id, start, error) || start.what != known.what)
            continue;
        const Key base = names.ToKey(start.base);
        if (known.gone)
        {
            // One that is always there may be in his bag, under its own number.
            if ((start.flags & records::FORM_ALWAYS) == 0 && Food(base))
                things.erase(key);
            continue;
        }
        Changed changed = known;
        if (!changed.ordered)
            changed.where.reset();
        changed.empty = false;
        records::Contents contents;
        if (Read(*records, start.base, contents, error) && contents.comesBack)
        {
            Holder holder;
            const bool open = Open(id, holder, error);
            const auto quest = [this](const HeldK& one) { return one.count > 0 && ForQuest(one.what); };
            if (open && std::any_of(holder.held.begin(), holder.held.end(), quest))
            {
                // Only what came from lists.
                for (Line& line : changed.bag.lines)
                    for (std::size_t i = line.piles.size(); i-- > 0;)
                        if (line.piles[i].marks.list != 0)
                        {
                            line.difference -= line.piles[i].count;
                            line.piles.erase(line.piles.begin() + static_cast<std::ptrdiff_t>(i));
                        }
                changed.bag.lines.erase(std::remove_if(changed.bag.lines.begin(), changed.bag.lines.end(),
                                                       [](const Line& line)
                                                       { return line.difference == 0 && line.piles.empty(); }),
                                        changed.bag.lines.end());
                changed.bag.drawn = false;
            }
            else
                changed.bag = Bag();
            if (!contents.lines.empty() || !changed.bag.lines.empty())
                changed.lock.reset();
        }
        Keep(key, std::move(changed));
    }
}

void State::Leave(Id room, std::int64_t hour)
{
    if (const Key key = table->names.ToKey(room); key != 0)
        table->rooms[key].hour = hour;
}
void State::OrderSetBack(Id room)
{
    if (const Key key = table->names.ToKey(room); key != 0)
        table->rooms[key].ordered = true;
}
bool State::ComeBack(Id room, std::int64_t hour, bool& setBack, std::string& error)
{
    setBack = false;
    error.clear();
    if (table->records->FindRoom(room) == nullptr)
        return Fail(error, "there is no such room", room);
    const auto found = table->rooms.find(table->names.ToKey(room));
    if (found == table->rooms.end())
        return true;
    const Left left = found->second;
    table->rooms.erase(found);
    setBack = left.ordered || (left.hour && IsDue(*left.hour, hour, table->rules));
    if (setBack)
        table->SetBack(room, left.ordered);
    return true;
}
bool State::BeforeSave(std::int64_t hour, std::string& error)
{
    std::vector<Id> due;
    for (const auto& [key, left] : table->rooms)
        if (left.hour && (left.ordered || IsDue(*left.hour, hour, table->rules)))
            if (const Id room = table->names.ToId(key); room != 0 && table->records->FindRoom(room) != nullptr)
                due.push_back(room);
    bool setBack = false;
    for (const Id room : due)
        if (!ComeBack(room, hour, setBack, error))
            return false;
    return true;
}
} // namespace septim::state
