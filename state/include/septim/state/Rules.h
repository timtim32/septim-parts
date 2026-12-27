// The rules by which things change that stand on their own, each in one place, so that they are easy to test and to
// change. Where each comes from is in state/BEHAVIOUR.md.
#ifndef SEPTIM_STATE_RULES_H
#define SEPTIM_STATE_RULES_H

#include "septim/records/Records.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <tuple>
#include <vector>

namespace septim::state
{
using records::Id;

// Settings of the game that count here.
struct Rules
{
    std::int32_t hoursAway = 72; // A room is set back after more than so many: iHoursToRespawnCell.
    float lockTimes = 1.5f;      // fLeveledLockMult.
};
// With what the data files say about them.
Rules RulesOf(const records::Records& records);

// A value that a script keeps with a thing: which one, and how much.
struct Variable
{
    std::uint32_t number = 0;
    double value = 0;
    bool operator==(const Variable& other) const { return number == other.number && value == other.value; }
};

// ---- Piles ----

// What can make some pieces of a kind other than the ordinary ones. What is left out is as the record of the kind has
// it.
struct PlainMarks
{
    std::optional<float> condition, charge, size;
    std::optional<float> time;        // That a torch still burns, in seconds.
    std::optional<std::uint8_t> uses; // That are left.
    std::optional<std::uint8_t> soul;
    std::optional<std::uint8_t> quickKey;
    std::int32_t ownerRank = 0;
    bool worn = false, wornLeft = false;
    bool fixed = false;   // It cannot be taken off.
    bool bySpell = false; // A spell made it, and it goes with that.
    std::vector<Variable> variables;

    auto All() const
    {
        return std::tie(condition, charge, size, time, uses, soul, quickKey, ownerRank, worn, wornLeft, fixed, bySpell,
                        variables);
    }
};
// `Number` is how a form is named: an Id outside of this part.
template <class Number> struct MarksOf : PlainMarks
{
    Number owner{}, ownerGlobal{}; // Whose it is; for the player this means stolen.
    Number poison{};
    Number list{};  // It was drawn from this list by level.
    Number thing{}; // It is this very thing, one that is always there. Such a pile is always a single piece.

    bool operator==(const MarksOf& o) const
    {
        return All() == o.All() && std::tie(owner, ownerGlobal, poison, list, thing) ==
                                       std::tie(o.owner, o.ownerGlobal, o.poison, o.list, o.thing);
    }
    bool operator!=(const MarksOf& o) const { return !(*this == o); }
    bool Nothing() const { return *this == MarksOf(); }
};
using Marks = MarksOf<Id>;

// Whether new pieces go into this pile. It looks one way only: what the pile has, the new ones must have too. What
// only the new ones have is not looked at, and is lost: a stolen sword is not stolen any more when it joins an honest
// one. That is a fault of the old game that stays.
template <class Number> bool Joins(const MarksOf<Number>& pile, const MarksOf<Number>& added)
{
    if (pile.owner != Number() || pile.ownerGlobal != Number() || !pile.variables.empty())
        return false;
    if (pile.thing != Number() || added.thing != Number())
        return false;
    const auto same = [](const auto& has, const auto& other) { return !has || has == other; };
    const auto both = [](bool has, bool other) { return !has || other; };
    const auto number = [](const Number& has, const Number& other) { return has == Number() || has == other; };
    return same(pile.condition, added.condition) && same(pile.charge, added.charge) && same(pile.size, added.size) &&
           same(pile.time, added.time) && same(pile.uses, added.uses) && same(pile.soul, added.soul) &&
           same(pile.quickKey, added.quickKey) && (pile.ownerRank == 0 || pile.ownerRank == added.ownerRank) &&
           number(pile.poison, added.poison) && number(pile.list, added.list) && both(pile.worn, added.worn) &&
           both(pile.wornLeft, added.wornLeft) && both(pile.fixed, added.fixed) && both(pile.bySpell, added.bySpell);
}
constexpr std::int32_t MOST_IN_PILE = 32767;

// How pieces come into a bag.
enum class Source
{
    World, // Taken from the world: a heap in one go.
    Bag    // Out of a chest or another bag, or given by a script.
};
// Lays new pieces of one kind into the piles of that kind. The caller adds the count to the difference of the line, so
// what goes into no pile here is ordinary. `known` is whether there was a line for the kind before.
//
// With a heap from the world the old game counts its number as something special, and that gives two faults that stay:
// the first heap of a kind is a pile, also when nothing else is special, and that pile takes in all that comes after
// it; and of a special heap that finds no pile only one piece stays special, when there is a line already.
template <class Pile> void Lay(std::vector<Pile>& piles, bool known, const Pile& added, Source from)
{
    const bool plain = added.marks.Nothing();
    if (plain && (from == Source::Bag || added.count == 1))
        return;
    for (Pile& pile : piles)
        if (std::int64_t{pile.count} + added.count <= MOST_IN_PILE && Joins(pile.marks, added.marks))
        {
            pile.count += added.count;
            return;
        }
    if (plain && known)
        return;
    Pile own = added;
    // One that is always there is a single piece, whatever its count says.
    if ((from == Source::World && known) || added.marks.thing != decltype(added.marks.thing)())
        own.count = 1;
    for (std::int32_t left = own.count; left > 0; left -= MOST_IN_PILE)
    {
        own.count = left < MOST_IN_PILE ? left : MOST_IN_PILE;
        piles.push_back(own);
    }
}

// How many of a kind a chest has. `record` is what its record says, or nothing when that does not name the kind;
// `inPiles` is how many of them are in piles. Those never vanish when a mod makes the record smaller.
inline std::int32_t HowMany(std::optional<std::int32_t> record, std::int64_t difference, std::int32_t inPiles)
{
    // A fault of the old game that stays: a line about nothing counts as one.
    if (!record && difference == 0 && inPiles == 0)
        return 1;
    const std::int64_t many = record.value_or(0) + difference;
    return static_cast<std::int32_t>(std::clamp<std::int64_t>(many, inPiles, INT32_MAX));
}

// ---- Locks ----

constexpr int ONLY_WITH_KEY = 100;
// How hard a lock is for somebody of this level, or ONLY_WITH_KEY. It is worked out each time somebody asks.
int LevelNow(const records::Lock& lock, int level, const Rules& rules);

// ---- Days ----

// The clock in whole hours, minutes cut: 24 times the day, and the hour of that day.
std::int64_t WholeHours(std::int64_t day, float hour);
inline bool IsDue(std::int64_t left, std::int64_t now, const Rules& rules) { return now - left > rules.hoursAway; }
} // namespace septim::state

#endif
