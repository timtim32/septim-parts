// The start of everything for the part `state`, from the part `records`. Neither of the two knows the other, so whoever
// uses both takes this file along: tools/files does, and a program may.
#ifndef SEPTIM_TOOLS_FILES_FROMRECORDS_H
#define SEPTIM_TOOLS_FILES_FROMRECORDS_H

#include "septim/records/Kinds.h"
#include "septim/state/Rules.h"
#include "septim/state/Start.h"

#include <algorithm>
#include <cmath>

namespace fromrecords
{
using namespace septim;

// The settings that count for the state.
inline state::Rules RulesOf(const records::Records& records)
{
    state::Rules rules;
    if (const records::Setting* const hours = records.FindSetting("iHoursToRespawnCell"))
        if (const auto* const value = std::get_if<std::int32_t>(&hours->value))
            rules.hoursAway = *value;
    if (const records::Setting* const times = records.FindSetting("fLeveledLockMult"))
        if (const auto* const value = std::get_if<float>(&times->value); value != nullptr && std::isfinite(*value))
            rules.lockTimes = *value;
    return rules;
}

inline state::Thing ThingOf(const records::Thing& thing)
{
    state::Thing its;
    its.id = thing.id;
    its.base = thing.base;
    its.what = thing.what == records::What::Person     ? state::What::Person
               : thing.what == records::What::Creature ? state::What::Creature
                                                       : state::What::Object;
    its.always = (thing.flags & records::FORM_ALWAYS) != 0;
    its.place = thing.place;
    its.turn = thing.turn;
    its.size = thing.size;
    its.startsOff = (thing.flags & records::FORM_STARTS_OFF) != 0;
    its.off = thing.off;
    its.follows = thing.follows;
    its.against = thing.against;
    its.leadsTo = thing.exit ? thing.exit->door : 0;
    if (thing.lock)
        its.lock = state::Lock{thing.lock->level, thing.lock->key, thing.lock->leveled};
    its.owner = {thing.owner, thing.ownerGlobal, thing.ownerRank};
    its.count = thing.count;
    its.open = thing.open;
    return its;
}

// The records have to stay as long as this.
class Start final : public state::Start
{
public:
    explicit Start(const records::Records& from) : records(from) {}

    std::vector<std::string> Files() const override
    {
        std::vector<std::string> names;
        for (const records::FileOn& file : records.Files())
            names.push_back(file.name);
        return names;
    }
    bool ReadThing(state::Id id, state::Thing& thing, std::string& error) const override
    {
        records::Thing its;
        if (!records.ReadThing(id, its, error))
            return false;
        thing = ThingOf(its);
        return true;
    }
    bool ReadRoom(state::Id id, std::vector<state::Thing>& things, std::string& error) const override
    {
        records::Room room;
        things.clear();
        if (!records.ReadRoom(id, room, error))
            return false;
        // The room that keeps what is always there in a world has it all in its record; but each stands on some land.
        const records::RoomPlace* const place = records.FindRoom(id);
        const bool keeper = place != nullptr && place->keeper;
        things.reserve(room.things.size());
        for (const records::Thing& thing : room.things)
            if (!keeper || RoomOf(thing.id) == id)
                things.push_back(ThingOf(thing));
        return true;
    }
    state::Id RoomOf(state::Id thing) const override
    {
        const records::RoomPlace* const room = records.RoomOf(thing);
        return room != nullptr ? room->id : 0;
    }
    bool IsRoom(state::Id room) const override { return records.FindRoom(room) != nullptr; }
    state::Owner OwnerOfRoom(state::Id room) const override
    {
        state::Owner owner;
        records::FormFields fields;
        std::string error;
        if (!records.ReadFields(room, fields, error))
            return owner;
        for (const records::FormFields::One& field : fields.all)
        {
            if (field.size != 4)
                continue;
            const std::uint32_t value = files::U32(fields.bytes.data() + field.at);
            if (field.kind == records::Letters("XOWN"))
                owner.who = records.NumberIn(field.file, value);
            else if (field.kind == records::Letters("XGLB"))
                owner.global = records.NumberIn(field.file, value);
            else if (field.kind == records::Letters("XRNK"))
                owner.rank = static_cast<std::int32_t>(value);
        }
        return owner;
    }
    std::optional<state::Kind> KindOf(state::Id base) const override
    {
        const auto form = records.Find(base);
        if (!form)
            return std::nullopt;
        const auto is = [&](const char(&letters)[5]) { return form->kind == records::Letters(letters); };
        state::Kind kind;
        kind.holds = is("CONT") || is("NPC_") || is("CREA");
        kind.list = is("LVLI");
        kind.neverOwned = is("AMMO");
        kind.quest = (form->flags & records::FORM_ALWAYS) != 0;
        records::Base its;
        std::string error;
        kind.food = (is("INGR") || is("ALCH")) && records.ReadBase(base, its, error) && its.food;
        return kind;
    }
    bool ReadContents(state::Id base, state::Contents& contents, std::string& error) const override
    {
        records::Contents its;
        contents = {};
        if (!Read(records, base, its, error))
            return false;
        for (const records::Contents::Line& line : its.lines)
            contents.lines.push_back({line.what, line.count});
        contents.comesBack = its.comesBack;
        return true;
    }

private:
    const records::Records& records;
};
} // namespace fromrecords

#endif
