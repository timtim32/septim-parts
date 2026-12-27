// A save: numbers one after the other, each of a fixed size and with its low byte first on every computer that this
// project runs on. Fields are written only when something is known of them, and `Has` says which. A form stands there
// as the place of the name of its file in the list of names, and its six digits.
//
// Nothing here is changed before all of it has been read and found to be good.
#include "Table.h"

#include <cmath>

namespace septim::state
{
namespace
{
constexpr std::uint32_t MARK = 0x54415453; // "STAT"
constexpr std::uint32_t VERSION = 2;       // Goes up with each change of what is below.
constexpr const char* NAME = "a save of the state of things";

// Both ways have the same calls, so that one list of what is kept serves for both.
class Writer
{
public:
    static constexpr bool READS = false;
    explicit Writer(common::Bytes& to) : put(to) {}
    template <class T> void operator()(const T& value) { put(value); }
    void operator()(const std::string& text)
    {
        put(static_cast<std::uint32_t>(text.size()));
        for (const char c : text)
            put(c);
    }
    template <class T, class One> void Each(const std::vector<T>& list, const One& one) { put.Each(list, one); }
    void Form(Key key) { put(key == 0 ? Key{0} : KeyOf(place(NameOf(key)), static_cast<std::uint32_t>(key & DIGITS))); }
    void Refuse() {}

    std::function<Key(std::size_t)> place; // From our names to those of the save.

private:
    common::Writes put;
};
class Reader
{
public:
    static constexpr bool READS = true;
    Reader(const std::uint8_t* bytes, std::size_t size) : take(bytes, size) {}
    template <class T> void operator()(T& value)
    {
        take(value);
        if constexpr (std::is_floating_point_v<T>)
            bad = bad || !std::isfinite(value);
    }
    void operator()(std::string& text)
    {
        std::uint32_t size = 0;
        take(size);
        text.clear();
        if (size > take.Left())
            bad = true;
        for (std::uint32_t i = 0; i < size && !Bad(); ++i)
        {
            char c = 0;
            take(c);
            text.push_back(c);
        }
    }
    // One after the other, so that a wrong number does not ask for much memory.
    template <class T, class One> void Each(std::vector<T>& list, const One& one)
    {
        std::uint32_t count = 0;
        take(count);
        list.clear();
        for (std::uint32_t i = 0; i < count && !Bad(); ++i)
        {
            list.emplace_back();
            one(list.back());
        }
    }
    void Form(Key& key)
    {
        take(key);
        bad = bad || NameOf(key) >= names || (NameOf(key) == OWN && key >= 0x800) ||
              (IsMade(key) && (key & DIGITS) < (FIRST_MADE & DIGITS));
    }
    void Refuse() { bad = true; }
    bool Bad() const { return bad || take.Failed(); }
    std::size_t Left() const { return take.Left(); }

    std::size_t names = FIRST_FILE; // So many the save has.

private:
    common::Reads take;
    bool bad = false;
};

template <class Way, class V> void Three(Way& way, V& three)
{
    for (auto& value : three)
        way(value);
}
// A field that is only there when something is known of it. `known` is what the save says or shall say.
template <class Way, class T, class One> void Maybe(Way&, bool known, std::optional<T>& value, const One& one)
{
    if (!known)
        return;
    if constexpr (Way::READS)
        value.emplace();
    one(*value);
}
template <class Way, class T, class One> void Maybe(Way&, bool known, const std::optional<T>& value, const One& one)
{
    if (known)
        one(*value);
}

// Which of these are true, as bits; and the other way round.
template <class Way, std::size_t N> std::array<bool, N> Has(Way& way, std::array<bool, N> known)
{
    static_assert(N < 32, "too many for one number");
    std::uint32_t bits = 0;
    for (std::size_t i = 0; i < N; ++i)
        bits |= known[i] ? 1u << i : 0;
    way(bits);
    if (bits >> N != 0)
        way.Refuse();
    for (std::size_t i = 0; i < N; ++i)
        known[i] = (bits >> i & 1) != 0;
    return known;
}

template <class Way, class List> void Variables(Way& way, List& list)
{
    way.Each(list,
             [&](auto& one)
             {
                 way(one.number);
                 way(one.value);
             });
}

template <class Way, class M> void MarksIn(Way& way, M& m)
{
    const auto has = Has(way, std::array<bool, 16>{m.condition.has_value(), m.charge.has_value(), m.size.has_value(),
                                                   m.time.has_value(), m.uses.has_value(), m.soul.has_value(),
                                                   m.quickKey.has_value(), m.worn, m.wornLeft, m.fixed, m.bySpell,
                                                   m.owner != 0 || m.ownerGlobal != 0 || m.ownerRank != 0,
                                                   m.poison != 0, m.list != 0, m.thing != 0, !m.variables.empty()});
    const auto value = [&](auto& v) { way(v); };
    Maybe(way, has[0], m.condition, value);
    Maybe(way, has[1], m.charge, value);
    Maybe(way, has[2], m.size, value);
    Maybe(way, has[3], m.time, value);
    Maybe(way, has[4], m.uses, value);
    Maybe(way, has[5], m.soul, value);
    Maybe(way, has[6], m.quickKey, value);
    if constexpr (Way::READS)
    {
        m.worn = has[7];
        m.wornLeft = has[8];
        m.fixed = has[9];
        m.bySpell = has[10];
    }
    if (has[11])
    {
        way.Form(m.owner);
        way.Form(m.ownerGlobal);
        way(m.ownerRank);
    }
    if (has[12])
        way.Form(m.poison);
    if (has[13])
        way.Form(m.list);
    if (has[14])
        way.Form(m.thing);
    if (has[15])
        Variables(way, m.variables);
}

template <class Way, class C> void Everything(Way& way, C& c)
{
    way(c.what);
    const auto has = Has(
        way, std::array<bool, 19>{c.gone, c.ordered, c.otherWay, c.empty, c.broken, c.mapMark != 0, c.on.has_value(),
                                  c.where.has_value(), c.size.has_value(), c.owner.has_value(), c.lock.has_value(),
                                  c.count.has_value(), c.made.has_value(), !(c.movement == Movement()),
                                  !c.variables.empty(), !c.marks.Nothing(), c.bag.drawn, !c.bag.lines.empty(), c.his});
    if constexpr (Way::READS)
    {
        c.gone = has[0];
        c.ordered = has[1];
        c.otherWay = has[2];
        c.empty = has[3];
        c.broken = has[4];
        c.bag.drawn = has[16];
        c.his = has[18];
    }
    const auto value = [&](auto& v) { way(v); };
    if (has[5])
        way(c.mapMark);
    Maybe(way, has[6], c.on, value);
    Maybe(way, has[7], c.where,
          [&](auto& where)
          {
              way.Form(where.room);
              Three(way, where.place);
              Three(way, where.turn);
          });
    Maybe(way, has[8], c.size, value);
    Maybe(way, has[9], c.owner,
          [&](auto& owner)
          {
              way.Form(owner.who);
              way.Form(owner.global);
              way(owner.rank);
          });
    Maybe(way, has[10], c.lock,
          [&](auto& lock)
          {
              way(lock.locked);
              way(lock.leveled);
              way(lock.level);
              way.Form(lock.key);
          });
    Maybe(way, has[11], c.count, value);
    Maybe(way, has[12], c.made,
          [&](auto& made)
          {
              way.Form(made.base);
              way.Form(made.from);
              way(made.maker);
          });
    if (has[13])
    {
        way(c.movement.last);
        way(c.movement.going);
        way(c.movement.seconds);
    }
    if (has[14])
        Variables(way, c.variables);
    if (has[15])
        MarksIn(way, c.marks);
    if (has[17])
        way.Each(c.bag.lines,
                 [&](auto& line)
                 {
                     way.Form(line.what);
                     way(line.difference);
                     way.Each(line.piles,
                              [&](auto& pile)
                              {
                                  way(pile.count);
                                  MarksIn(way, pile.marks);
                              });
                 });
}

bool Good(Key key, const Changed& c)
{
    const auto count = [](std::int64_t many) { return many > 0 && many <= MOST; };
    if (c.what > What::Creature || c.Nothing() || (c.count && !count(*c.count)) || (c.size && *c.size <= 0) ||
        IsMade(key) != c.made.has_value() || (c.his && (c.made || c.gone || !c.where)))
        return false;
    if (c.made &&
        (!c.where || c.gone || c.made->base == 0 || c.made->maker == Maker::Nobody || c.made->maker >= Maker::MAKERS))
        return false;
    const auto before = [](const Variable& a, const Variable& b) { return a.number >= b.number; };
    if (std::adjacent_find(c.variables.begin(), c.variables.end(), before) != c.variables.end())
        return false;
    std::set<Key> kinds;
    for (const Line& line : c.bag.lines)
        if (line.what == 0 || !kinds.insert(line.what).second || line.difference > INT64_MAX / 2 ||
            line.difference < INT64_MIN / 2 ||
            !std::all_of(line.piles.begin(), line.piles.end(),
                         [&](const PileK& pile)
                         { return pile.count > 0 && pile.count <= (pile.marks.thing != 0 ? 1 : MOST_IN_PILE); }))
            return false;
    return true;
}
} // namespace

void State::Save(common::Bytes& bytes) const
{
    // The names in the order of the alphabet, and the things by those: so the order of the files does not show.
    const Names& names = table->names;
    std::vector<std::size_t> sorted;
    for (std::size_t i = FIRST_FILE; i < names.Count(); ++i)
        sorted.push_back(i);
    std::sort(sorted.begin(), sorted.end(),
              [&](std::size_t a, std::size_t b) { return NameBefore(names.NameAt(a), names.NameAt(b)); });
    std::vector<Key> places(names.Count());
    places[MADE] = MADE;
    for (std::size_t i = 0; i < sorted.size(); ++i)
        places[sorted[i]] = FIRST_FILE + i;

    common::Begin(bytes, MARK, VERSION);
    Writer way(bytes);
    way.place = [&](std::size_t name) { return places[name]; };
    way(table->origin->Files().front());
    way(static_cast<std::uint32_t>(sorted.size()));
    for (const std::size_t name : sorted)
    {
        way(names.NameAt(name));
        way(names.IsOn(KeyOf(name, 0x800)));
    }
    way(table->next);
    way(static_cast<std::uint32_t>(table->numbers.size()));
    for (const Id number : table->numbers)
        way(number);

    const auto inOrder = [&](const auto& all)
    {
        std::vector<Key> keys;
        for (const auto& one : all)
            keys.push_back(one.first);
        std::sort(keys.begin(), keys.end(),
                  [&](Key a, Key b)
                  {
                      return KeyOf(places[NameOf(a)], static_cast<std::uint32_t>(a & DIGITS)) <
                             KeyOf(places[NameOf(b)], static_cast<std::uint32_t>(b & DIGITS));
                  });
        return keys;
    };
    way(static_cast<std::uint32_t>(table->things.size()));
    for (const Key key : inOrder(table->things))
    {
        way.Form(key);
        Everything(way, table->things.at(key));
    }
    way(static_cast<std::uint32_t>(table->rooms.size()));
    for (const Key key : inOrder(table->rooms))
    {
        const Left& left = table->rooms.at(key);
        way.Form(key);
        way(left.ordered);
        way(left.hour.has_value());
        way(left.hour.value_or(0));
    }
    common::Seal(bytes);
}

bool State::Load(const std::uint8_t* bytes, std::size_t size, Files& files, std::string& error)
{
    files = Files();
    error = common::Broken(bytes, size, MARK, VERSION, NAME);
    if (!error.empty())
        return false;
    const auto refuse = [&](const std::string& why)
    {
        error = std::string(NAME) + ", but " + why;
        return false;
    };
    Reader way(bytes + common::HEAD, size - common::HEAD);
    std::string mainFile;
    way(mainFile);
    if (!way.Bad() && !SameName(mainFile, table->origin->Files().front()))
        return refuse("its main file is " + mainFile);

    // Into a new one, with the names that are on first and then those of the save.
    Table fresh(*table->origin, table->rules);
    std::vector<std::string> names;
    std::vector<bool> on;
    std::uint32_t count = 0;
    way(count);
    for (std::uint32_t i = 0; i < count && !way.Bad(); ++i)
    {
        std::string name;
        bool was = false;
        way(name);
        way(was);
        if (name.empty() || (!names.empty() && !NameBefore(names.back(), name)))
            way.Refuse();
        names.push_back(std::move(name));
        on.push_back(was);
    }
    if (way.Bad())
        return refuse("its list of files makes no sense");
    way.names = FIRST_FILE + names.size();
    std::vector<Key> places{OWN, MADE};
    for (std::size_t i = 0; i < names.size(); ++i)
    {
        places.push_back(fresh.names.PlaceOf(names[i]));
        if (on[i] && !fresh.names.IsOn(KeyOf(places.back(), 0x800)))
            files.missing.push_back(names[i]);
    }
    for (const std::string& file : table->origin->Files())
    {
        std::size_t i = 0;
        while (i < names.size() && !(on[i] && SameName(names[i], file)))
            ++i;
        if (i == names.size())
            files.added.push_back(file);
    }

    const auto here = [&](Key& key) { key = KeyOf(places[NameOf(key)], static_cast<std::uint32_t>(key & DIGITS)); };
    const auto marks = [&](MarksK& m)
    {
        for (Key* const key : {&m.owner, &m.ownerGlobal, &m.poison, &m.list, &m.thing})
            here(*key);
    };
    way(fresh.next);
    way(count);
    for (std::uint32_t i = 0; i < count && !way.Bad(); ++i)
    {
        Id number = 0;
        way(number);
        if (number < FIRST_MADE)
            way.Refuse();
        fresh.numbers.insert(number);
    }
    if (fresh.next < FIRST_MADE)
        way.Refuse();
    way(count);
    for (std::uint32_t i = 0; i < count && !way.Bad(); ++i)
    {
        Key key = 0;
        Changed changed;
        way.Form(key);
        Everything(way, changed);
        if (way.Bad() || key == 0 || !Good(key, changed))
            return refuse("one of its things makes no sense");
        here(key);
        if (changed.where)
            here(changed.where->room);
        if (changed.owner)
        {
            here(changed.owner->who);
            here(changed.owner->global);
        }
        if (changed.lock)
            here(changed.lock->key);
        if (changed.made)
        {
            here(changed.made->base);
            here(changed.made->from);
        }
        marks(changed.marks);
        for (Line& line : changed.bag.lines)
        {
            here(line.what);
            for (PileK& pile : line.piles)
                marks(pile.marks);
        }
        if (!fresh.things.emplace(key, std::move(changed)).second)
            return refuse("it has a thing twice");
    }
    way(count);
    for (std::uint32_t i = 0; i < count && !way.Bad(); ++i)
    {
        Key key = 0;
        Left left;
        bool has = false;
        std::int64_t hour = 0;
        way.Form(key);
        way(left.ordered);
        way(has);
        way(hour);
        constexpr std::int64_t FAR = 1000000000000; // Hours: more than there will ever be.
        if (way.Bad() || key == 0 || hour < -FAR || hour > FAR)
            return refuse("one of its rooms makes no sense");
        if (has)
            left.hour = hour;
        here(key);
        fresh.rooms[key] = left;
    }
    if (way.Bad() || way.Left() != 0)
        return refuse("something in it makes no sense");
    *table = std::move(fresh);
    return true;
}
} // namespace septim::state
