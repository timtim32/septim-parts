// Somebody who does anything at random to the things of a game, and what is known of these things as text. For the
// tests, and for tools/files, which has the files of a game.
#ifndef SEPTIM_STATE_TESTS_ANYBODY_H
#define SEPTIM_STATE_TESTS_ANYBODY_H

#include "septim/state/State.h"

#include <cmath>
#include <iomanip>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace anybody
{
using namespace septim;
using namespace septim::state;

// Every value of it as a text, so that two can be held against each other to the last bit.
inline std::string Said(const Marks& m)
{
    std::ostringstream s;
    s << std::setprecision(17);
    const auto maybe = [&](const char* name, const auto& value)
    {
        if (value)
            s << ' ' << name << +*value;
    };
    maybe("condition ", m.condition);
    maybe("charge ", m.charge);
    maybe("size ", m.size);
    maybe("time ", m.time);
    maybe("uses ", m.uses);
    maybe("soul ", m.soul);
    maybe("key ", m.quickKey);
    if (m.owner != 0 || m.ownerGlobal != 0 || m.ownerRank != 0)
        s << " of " << std::hex << m.owner << ' ' << m.ownerGlobal << ' ' << std::dec << m.ownerRank;
    if (m.poison != 0 || m.list != 0 || m.thing != 0)
        s << " forms " << std::hex << m.poison << ' ' << m.list << ' ' << m.thing << std::dec;
    if (m.worn || m.wornLeft || m.fixed || m.bySpell)
        s << " is " << m.worn << m.wornLeft << m.fixed << m.bySpell;
    for (const Variable& one : m.variables)
        s << " v" << one.number << '=' << one.value;
    return s.str();
}
inline std::string Said(const Now& now)
{
    const records::Thing& t = now.thing;
    std::ostringstream s;
    s << std::setprecision(17) << std::hex << t.id << ' ' << t.base << ' ' << static_cast<int>(t.what) << ' ' << t.flags
      << " in " << now.room << std::dec;
    for (const auto& three : {t.place, t.turn})
        for (const float value : three)
            s << ' ' << value;
    s << " size " << t.size << " many " << t.count << " off " << t.off << " open " << t.open << std::hex << " of "
      << t.owner << ' ' << t.ownerGlobal << ' ' << std::dec << t.ownerRank;
    if (t.lock)
        s << " lock " << int{t.lock->level} << ' ' << t.lock->leveled << ' ' << std::hex << t.lock->key << std::dec;
    s << " is " << now.gone << now.locked << now.pushed << now.moved << now.empty << now.broken << ' '
      << int{now.mapMark} << ' ' << now.movement.last << '|' << now.movement.going << '|' << now.movement.seconds
      << " made " << static_cast<int>(now.maker) << ' ' << std::hex << now.from << std::dec << Said(now.marks);
    for (const Variable& one : now.variables)
        s << " v" << one.number << '=' << one.value;
    return s.str();
}
inline std::string Said(const Held& held)
{
    std::ostringstream s;
    s << std::hex << held.what << std::dec << " x" << held.count << " (" << held.ordinary << ")";
    for (const Pile& pile : held.piles)
        s << " + " << pile.count << Said(pile.marks);
    return s.str();
}
// How a thing is and what is in it.
inline std::string All(const State& state, Id thing)
{
    Now now;
    std::string error, text;
    if (!state.Ask(thing, now, error))
        return error;
    text = Said(now);
    std::vector<Held> held;
    if (state.Inside(thing, held, error))
        for (const Held& one : held)
            text += "\n  " + Said(one);
    return text;
}
inline std::vector<std::uint8_t> Saved(const State& state)
{
    common::Bytes bytes;
    state.Save(bytes);
    return bytes;
}

// Does something, no matter whether it makes sense, to one of these things or with one of these bags.
class Anybody
{
public:
    Anybody(const records::Records& r, std::vector<Id> all, std::vector<Id> bags, std::vector<Id> its,
            std::vector<Id> where, std::uint32_t seed)
        : records(r), things(std::move(all)), holders(std::move(bags)), kinds(std::move(its)), rooms(std::move(where)),
          dice(seed)
    {
        holders.push_back(PLAYER);
    }

    void Does(State& state)
    {
        std::string error;
        const Id thing = Of(things), holder = Of(holders), room = Of(rooms), kind = Of(kinds);
        const auto yes = [this] { return dice() % 2 == 0; };
        const Where where{room, {Number(), Number(), Number()}, {Number(), Number(), Number()}};
        const Whose whose = yes() ? Whose::His : Whose::Another;
        const auto draw = [&](Id, std::int32_t times, std::vector<Drawn>& out)
        {
            for (std::int32_t i = 0; i < times; ++i)
                out.push_back({Of(kinds), {static_cast<std::int32_t>(1 + dice() % 4), {}}});
        };
        bool back = false;
        std::vector<Id> down;
        switch (dice() % 24)
        {
        case 0:
        case 1:
            state.Push(thing, where, error);
            break;
        case 2:
            state.MoveTo(thing, where, error);
            break;
        case 3:
            state.Switch(thing, yes(), error);
            break;
        case 4:
            state.Remove(thing, error);
            break;
        case 5:
            state.SetSize(thing, 1 + std::fabs(Number()), error);
            break;
        case 6:
            state.SetOwner(thing, {yes() ? PLAYER_BASE : kind, 0, static_cast<std::int32_t>(dice() % 3)}, error);
            break;
        case 7:
            state.Unlock(thing, error);
            break;
        case 8:
            state.Lock(thing, records::Lock{static_cast<std::uint8_t>(dice() % 101), kind, yes()}, error);
            break;
        case 9:
            state.SetOpen(thing, yes(), error);
            break;
        case 10:
            state.SetEmpty(thing, yes(), error);
            break;
        case 11:
            state.SetBroken(thing, yes(), error);
            break;
        case 12:
            state.SetMapMark(thing, static_cast<std::uint8_t>(dice() % 4), error);
            break;
        case 13:
            state.SetMovement(thing, {yes() ? "Open" : "Close", yes() ? "Close" : "", std::fabs(Number())}, error);
            break;
        case 14:
            state.SetVariable(thing, dice() % 5, yes() ? 0 : Number(), error);
            break;
        case 15:
            state.SetMarks(thing, static_cast<std::int32_t>(1 + dice() % 9), Any(), error);
            break;
        case 16:
            state.Add(holder, kind, {static_cast<std::int32_t>(1 + dice() % 9), Any()}, error);
            break;
        case 17:
            state.PickUp(thing, PLAYER, whose, error);
            break;
        case 18:
            state.Ready(room, draw, error);
            break;
        case 19:
        case 20:
        {
            std::vector<Held> held;
            state.Inside(holder, held, error);
            if (held.empty())
                break;
            const Held& one = held[dice() % held.size()];
            const auto count = static_cast<std::int32_t>(1 + dice() % static_cast<std::uint32_t>(one.count));
            const int pile = yes() || one.piles.empty() ? State::ANY : static_cast<int>(dice() % one.piles.size());
            if (yes())
                state.Give(holder, Of(holders), one.what, count, pile, whose, error);
            else
                state.PutDown(holder, one.what, count, pile, where, down, error);
            break;
        }
        case 21:
            state.Leave(room, hour);
            hour += dice() % 50;
            break;
        case 22:
            hour += dice() % 50;
            state.ComeBack(room, hour, back, error);
            break;
        case 23:
            if (const Id made =
                    state.Make(kind, records::What::Object, where, yes() ? Maker::Script : Maker::Spell, 0, error))
                down.push_back(made);
            if (yes() && !down.empty())
                state.ThrowAway(down.back(), error);
            break;
        }
        for (const Id made : down)
            things.push_back(made);
    }

    std::vector<Id> things, holders;

private:
    Id Of(const std::vector<Id>& all) { return all[dice() % all.size()]; }
    float Number() { return static_cast<float>(static_cast<int>(dice() % 20001) - 10000) / 7; }
    Marks Any()
    {
        Marks marks;
        if (dice() % 2 == 0)
            marks.condition = static_cast<float>(dice() % 3) + 0.1f;
        if (dice() % 4 == 0)
            marks.charge = static_cast<float>(dice() % 2);
        if (dice() % 4 == 0)
            marks.poison = Of(kinds);
        if (dice() % 4 == 0)
            marks.owner = Of(kinds);
        if (dice() % 6 == 0)
            marks.soul = static_cast<std::uint8_t>(dice() % 6);
        marks.worn = dice() % 6 == 0;
        if (dice() % 8 == 0)
            marks.variables.push_back({dice() % 3, 1.5});
        return marks;
    }

    const records::Records& records;
    std::vector<Id> kinds, rooms;
    std::mt19937 dice;
    std::int64_t hour = 0;
};
} // namespace anybody

#endif
