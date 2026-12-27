#include "Table.h"

#include <cmath>

namespace septim::state
{
using records::Letters;

// ---- What a holder has ----

bool State::Table::IsList(Id id) const
{
    const auto form = records->Find(id);
    return form && form->kind == Letters("LVLI");
}

bool State::Table::Open(Id id, Holder& holder, std::string& error) const
{
    holder = Holder();
    if (!Start(id, holder.thing, error))
        return false;
    holder.key = names.ToKey(id);
    const auto base = records->Find(holder.thing.base);
    const auto is = [&](records::Kind kind) { return base && base->kind == kind; };
    if (is(Letters("CONT")) || is(Letters("NPC_")) || is(Letters("CREA")))
    {
        if (!Read(*records, holder.thing.base, holder.contents, error))
            return false;
    }
    else if (id != PLAYER)
        return Fail(error, "is no chest and nobody, so there is nothing in it", id);

    for (const records::Contents::Line& line : holder.contents.lines)
    {
        const Key what = names.ToKey(line.what);
        if (what == 0 || IsList(line.what) || !records->Find(line.what))
            continue;
        const auto same = [what](const HeldK& one) { return one.what == what; };
        const auto found = std::find_if(holder.held.begin(), holder.held.end(), same);
        if (found == holder.held.end())
            holder.held.push_back({what, line.count, 0, 0, nullptr});
        else
            found->record =
                static_cast<std::int32_t>(std::min<std::int64_t>(std::int64_t{*found->record} + line.count, INT32_MAX));
    }
    if (const Changed* const changed = Find(holder.key, holder.thing.what))
    {
        holder.drawn = changed->bag.drawn;
        for (const Line& line : changed->bag.lines)
        {
            const auto same = [&line](const HeldK& one) { return one.what == line.what; };
            const auto found = std::find_if(holder.held.begin(), holder.held.end(), same);
            if (found == holder.held.end())
                holder.held.push_back({line.what, std::nullopt, 0, 0, &line});
            else
                found->line = &line;
        }
    }
    for (HeldK& one : holder.held)
    {
        std::int64_t inPiles = 0;
        if (one.line != nullptr)
            for (const PileK& pile : one.line->piles)
                inPiles += pile.count;
        const auto piles = static_cast<std::int32_t>(std::min<std::int64_t>(inPiles, INT32_MAX));
        one.count = one.line != nullptr ? state::HowMany(one.record, one.line->difference, piles) : *one.record;
        one.ordinary = one.count - piles;
    }
    return true;
}

bool State::Inside(Id id, std::vector<Held>& all, std::string& error) const
{
    all.clear();
    Table::Holder holder;
    if (!table->Open(id, holder, error))
        return false;
    for (const HeldK& one : holder.held)
    {
        Held held{table->names.ToId(one.what), one.count, one.ordinary, {}};
        // What is of a file that is not on nobody can see, but it is kept.
        if (held.what == 0 || held.count == 0 || (held.what < FIRST_MADE && !table->records->Find(held.what)))
            continue;
        if (one.line != nullptr)
            for (const PileK& pile : one.line->piles)
                held.piles.push_back(
                    {pile.count, Turned<Id>(pile.marks, [this](Key key) { return table->names.ToId(key); })});
        all.push_back(std::move(held));
    }
    return true;
}
std::int32_t State::HowMany(Id holder, Id what) const
{
    std::vector<Held> all;
    std::string error;
    if (Inside(holder, all, error))
        for (const Held& one : all)
            if (one.what == what)
                return one.count;
    return 0;
}

// ---- In and out ----

namespace
{
Line& LineOf(Bag& bag, Key what)
{
    for (Line& line : bag.lines)
        if (line.what == what)
            return line;
    bag.lines.push_back({what, 0, {}});
    return bag.lines.back();
}
void TidyUp(Bag& bag)
{
    bag.lines.erase(std::remove_if(bag.lines.begin(), bag.lines.end(),
                                   [](const Line& line) { return line.difference == 0 && line.piles.empty(); }),
                    bag.lines.end());
}
bool Good(const MarksK& marks)
{
    for (const std::optional<float>& value : {marks.condition, marks.charge, marks.size, marks.time})
        if (value && !std::isfinite(*value))
            return false;
    return std::all_of(marks.variables.begin(), marks.variables.end(),
                       [](const Variable& one) { return std::isfinite(one.value); });
}
} // namespace

void State::Table::Put(const Holder& holder, Key what, const PileK& pile, Source from)
{
    Changed changed = Copy(holder.key, holder.thing.what);
    const bool known = std::any_of(changed.bag.lines.begin(), changed.bag.lines.end(),
                                   [what](const Line& line) { return line.what == what; });
    Line& line = LineOf(changed.bag, what);
    line.difference += pile.count;
    Lay(line.piles, known, pile, from);
    TidyUp(changed.bag);
    Keep(holder.key, std::move(changed));
}

bool State::Table::Take(Holder& holder, Key what, std::int32_t count, int pile, std::vector<PileK>& out,
                        std::string& error)
{
    out.clear();
    const auto held = std::find_if(holder.held.begin(), holder.held.end(),
                                   [what](const HeldK& one) { return one.what == what && what != 0; });
    const std::size_t piles =
        held != holder.held.end() && held->line != nullptr ? held->line->piles.size() : std::size_t{0};
    if (count <= 0 || held == holder.held.end() || held->count < count || pile < ANY ||
        (pile != ANY && (static_cast<std::size_t>(pile) >= piles || held->line->piles[pile].count < count)))
        return Fail(error, "there are not so many in it", holder.thing.id);

    Changed changed = Copy(holder.key, holder.thing.what);
    Line& line = LineOf(changed.bag, what);
    line.difference -= count;
    std::int32_t left = count;
    if (pile == ANY && held->ordinary > 0)
    {
        out.push_back({std::min(left, held->ordinary), {}});
        left -= out.back().count;
    }
    for (std::size_t i = pile == ANY ? 0 : static_cast<std::size_t>(pile); i < piles && left > 0; ++i)
    {
        PileK some = line.piles[i];
        some.count = std::min(left, some.count);
        line.piles[i].count -= some.count;
        left -= some.count;
        // He takes it off first; and only the chest it was drawn for has to know from which list it came. [own]
        some.marks.worn = some.marks.wornLeft = some.marks.fixed = false;
        some.marks.quickKey.reset();
        some.marks.list = 0;
        out.push_back(std::move(some));
    }
    line.piles.erase(
        std::remove_if(line.piles.begin(), line.piles.end(), [](const PileK& one) { return one.count == 0; }),
        line.piles.end());
    TidyUp(changed.bag);
    Keep(holder.key, std::move(changed));
    return true;
}

bool State::Add(Id id, Id what, const Pile& pile, std::string& error)
{
    Table::Holder holder;
    const Key key = table->names.ToKey(what);
    const PileK its{pile.count, Turned<Key>(pile.marks, [this](Id one) { return table->names.ToKey(one); })};
    if (pile.count <= 0 || pile.count > MOST || key == 0 || !Good(its.marks))
        return Fail(error, "this cannot be put into it", id);
    if (!table->Open(id, holder, error))
        return false;
    table->Put(holder, key, its, Source::Bag);
    return true;
}
bool State::TakeAway(Id id, Id what, std::int32_t count, int pile, std::string& error)
{
    Table::Holder holder;
    std::vector<PileK> out;
    return table->Open(id, holder, error) && table->Take(holder, table->names.ToKey(what), count, pile, out, error);
}

namespace
{
// Gold and arrows never get the mark of an owner.
bool HasNoOwner(const records::Records& records, Id what)
{
    const auto form = records.Find(what);
    return what == GOLD || (form && form->kind == Letters("AMMO"));
}
// Whose it is once he has it. `place` owns what has no owner of its own.
void MarkOwner(MarksK& marks, const OwnerK& place, Key his, Whose whose, bool never)
{
    if (whose == Whose::His || never || marks.owner == his)
    {
        marks.owner = marks.ownerGlobal = 0;
        marks.ownerRank = 0;
    }
    else if (marks.owner == 0 && place.who != his)
    {
        marks.owner = place.who;
        marks.ownerGlobal = place.global;
        marks.ownerRank = place.rank;
    }
}
OwnerK OwnerOfRoom(const records::Records& records, const Names& names, Id room)
{
    OwnerK owner;
    records::FormFields fields;
    std::string error;
    if (!records.ReadFields(room, fields, error))
        return owner;
    for (const records::FormFields::One& field : fields.all)
    {
        if (field.size != 4)
            continue;
        const std::uint32_t value = files::U32(fields.bytes.data() + field.at);
        if (field.kind == Letters("XOWN"))
            owner.who = names.ToKey(records.NumberIn(field.file, value));
        else if (field.kind == Letters("XGLB"))
            owner.global = names.ToKey(records.NumberIn(field.file, value));
        else if (field.kind == Letters("XRNK"))
            owner.rank = static_cast<std::int32_t>(value);
    }
    return owner;
}
} // namespace

bool State::Give(Id from, Id to, Id what, std::int32_t count, int pile, Whose whose, std::string& error)
{
    Table::Holder giver, taker;
    if (from == to)
        return Fail(error, "he has it already", from);
    if (!table->Open(from, giver, error) || !table->Open(to, taker, error))
        return false;
    OwnerK place;
    if (giver.thing.what == records::What::Object) // What a person has says itself whose it is.
        place = table->OwnerOf(giver.thing, table->Find(giver.key, giver.thing.what));
    std::vector<PileK> out;
    const Key key = table->names.ToKey(what);
    if (!table->Take(giver, key, count, pile, out, error))
        return false;
    for (PileK& one : out)
    {
        // Into a chest it goes as it is.
        if (taker.thing.what != records::What::Object)
            MarkOwner(one.marks, place, table->names.ToKey(taker.thing.base), whose, HasNoOwner(*table->records, what));
        table->Put(taker, key, one, Source::Bag);
    }
    return true;
}

bool State::PickUp(Id thing, Id who, Whose whose, std::string& error)
{
    Table::Holder taker;
    records::Thing start;
    if (!table->Open(who, taker, error) || !table->Start(thing, start, error))
        return false;
    Now now;
    if (!Ask(thing, now, error))
        return false;
    if (thing == who || !now.There() || now.thing.what != records::What::Object)
        return Fail(error, "it is not there to be taken", thing);
    const Key key = table->names.ToKey(thing);
    const Changed* const known = table->Find(key, start.what);
    const Changed changed = known != nullptr ? *known : Changed();
    PileK pile{now.thing.count, changed.marks};
    if (const float size = changed.size.value_or(start.size); size != 1)
        pile.marks.size = size;
    pile.marks.variables = changed.variables;
    const OwnerK owner = table->OwnerOf(start, known);
    pile.marks.owner = owner.who;
    pile.marks.ownerGlobal = owner.global;
    pile.marks.ownerRank = owner.rank;
    MarkOwner(pile.marks, OwnerOfRoom(*table->records, table->names, now.room), table->names.ToKey(taker.thing.base),
              whose, HasNoOwner(*table->records, start.base));
    if (!IsMade(key) && (start.flags & records::FORM_ALWAYS) != 0)
        pile.marks.thing = key;
    if (!Remove(thing, error))
        return false;
    table->Put(taker, table->names.ToKey(start.base), pile, Source::World);
    return true;
}

bool State::PutDown(Id who, Id what, std::int32_t count, int pile, const Where& where, std::vector<Id>& things,
                    std::string& error)
{
    things.clear();
    Table::Holder giver;
    if (table->records->FindRoom(where.room) == nullptr || !Finite(where.place) || !Finite(where.turn))
        return Fail(error, "put down in no room or no place", who);
    if (!table->Open(who, giver, error))
        return false;
    std::vector<PileK> out;
    const Key key = table->names.ToKey(what), his = table->names.ToKey(giver.thing.base);
    if (!table->Take(giver, key, count, pile, out, error))
        return false;
    const OwnerK room = OwnerOfRoom(*table->records, table->names, where.room);
    const Maker maker = who == PLAYER ? Maker::PutDown : Maker::Dropped;
    for (PileK& one : out)
    {
        Changed changed;
        changed.where = WhereK{table->names.ToKey(where.room), where.place, where.turn};
        changed.ordered = true;
        OwnerK owner{one.marks.owner, one.marks.ownerGlobal, one.marks.ownerRank};
        // In the house of another it is his, so that he may take it back.
        if (owner.who == 0 && room.who != 0 && room.who != his)
            owner = {his, 0, 0};
        const std::optional<float> size = one.marks.size;
        changed.variables = one.marks.variables;
        const Key itself = one.marks.thing;
        one.marks.size.reset();
        one.marks.variables.clear();
        one.marks.thing = one.marks.owner = one.marks.ownerGlobal = 0;
        one.marks.ownerRank = 0;
        one.marks.bySpell = false;
        changed.marks = one.marks;

        records::Thing start;
        std::string why;
        Key number = itself;
        // The place it had in the world may be gone, with its file or without. Then it is a thing like any other.
        if (itself == 0 || !table->Start(table->names.ToId(itself), start, why))
        {
            start = records::Thing();
            number = table->NewNumber();
            changed.made = MadeK{key, giver.key, maker};
        }
        if (size.value_or(1) != start.size)
            changed.size = size.value_or(1);
        if (one.count != start.count)
            changed.count = one.count;
        if (!(owner == OwnerK{table->names.ToKey(start.owner), table->names.ToKey(start.ownerGlobal), start.ownerRank}))
            changed.owner = owner;
        table->Keep(number, std::move(changed));
        things.push_back(table->names.ToId(number));
    }
    return true;
}

bool State::SetMarks(Id thing, std::int32_t count, const Marks& marks, std::string& error)
{
    records::Thing start;
    if (!table->Start(thing, start, error))
        return false;
    MarksK its = Turned<Key>(marks, [this](Id one) { return table->names.ToKey(one); });
    if (count <= 0 || count > MOST || !Good(its))
        return Fail(error, "such a thing cannot be", thing);
    its.size.reset();
    its.variables.clear();
    its.owner = its.ownerGlobal = its.thing = 0;
    its.ownerRank = 0;
    const Key key = table->names.ToKey(thing);
    Changed changed = table->Copy(key, start.what);
    changed.marks = its;
    changed.count.reset();
    if (count != start.count)
        changed.count = count;
    table->Keep(key, std::move(changed));
    return true;
}

// ---- Lists ----

bool State::ReadyOne(Id id, const Draw& draw, std::string& error)
{
    Table::Holder holder;
    if (!table->Open(id, holder, error))
        return false;
    if (holder.drawn)
        return true;
    std::vector<Drawn> out;
    bool any = false;
    for (const records::Contents::Line& line : holder.contents.lines)
    {
        if (!table->IsList(line.what))
            continue;
        any = true;
        out.clear();
        draw(line.what, line.count, out);
        for (const Drawn& one : out)
        {
            PileK pile{one.pile.count, Turned<Key>(one.pile.marks, [this](Id its) { return table->names.ToKey(its); })};
            pile.marks.list = table->names.ToKey(line.what);
            const Key what = table->names.ToKey(one.what);
            if (what != 0 && pile.count > 0 && pile.count <= MOST && Good(pile.marks))
                table->Put(holder, what, pile, Source::Bag);
        }
    }
    if (any)
    {
        Changed changed = table->Copy(holder.key, holder.thing.what);
        changed.bag.drawn = true;
        table->Keep(holder.key, std::move(changed));
    }
    return true;
}

bool State::Ready(Id room, const Draw& draw, std::string& error)
{
    std::vector<Now> things;
    if (!InRoom(room, things, error))
        return false;
    for (const Now& one : things)
    {
        const auto base = table->records->Find(one.thing.base);
        if (base && (base->kind == Letters("CONT") || base->kind == Letters("NPC_") || base->kind == Letters("CREA")) &&
            !ReadyOne(one.thing.id, draw, error))
            return false;
    }
    return true;
}
} // namespace septim::state
