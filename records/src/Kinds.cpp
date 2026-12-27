#include "septim/records/Kinds.h"

#include "Table.h"

#include <cmath>

namespace septim::records
{
namespace
{
using files::F32;
using files::U16;
using files::U32;

struct One
{
    Kind kind;
    const std::uint8_t* bytes;
    std::uint32_t size;
    std::uint8_t file;
};

// Reads a form of one of these kinds, and gives each of its fields to `see`.
template <class To, class See>
bool Each(const Records& records, Id id, std::initializer_list<Kind> kinds, const char* name, To& to,
          std::string& error, const See& see) noexcept
{
    const auto work = [&]
    {
        to = To();
        const std::optional<Form> form = records.Find(id);
        if (!form || std::find(kinds.begin(), kinds.end(), form->kind) == kinds.end())
        {
            error = std::string("no ") + name + " " + Hex(id);
            return false;
        }
        to.id = id;
        FormFields fields;
        if (!records.ReadFields(id, fields, error))
            return false;
        for (const FormFields::One& one : fields.all)
            see(One{one.kind, fields.bytes.data() + one.at, one.size, one.file});
        return true;
    };
    return Guarded(error, work);
}

std::string Text(const One& field) { return TextOf({field.kind, field.bytes, field.size}); }
Id Number(const Records& records, const One& field, std::size_t at = 0)
{
    return records.NumberIn(field.file, U32(field.bytes + at));
}
// The number, or what was there when the bytes are none.
float FloatOr(const std::uint8_t* p, float other) { return std::isfinite(F32(p)) ? F32(p) : other; }
Way WayOf(std::uint32_t number) { return number <= 2 ? static_cast<Way>(number) : Way::Combat; }

bool IsNumber(const One& field, Kind kind) { return field.kind == kind && field.size == 4; }

std::vector<float> Floats(const One& field)
{
    std::vector<float> all;
    for (std::size_t at = 0; at + 4 <= field.size; at += 4)
        all.push_back(FloatOr(field.bytes + at, 0));
    return all;
}

void ReadRaceData(const std::uint8_t* p, Race& race)
{
    for (int i = 0; i < 7; ++i)
        if (p[2 * i] != NO_SKILL)
            race.bonuses.push_back({p[2 * i], static_cast<std::int8_t>(p[2 * i + 1])});
    for (std::size_t i = 0; i < 2; ++i)
    {
        race.height[i] = FloatOr(p + 16 + 4 * i, 1);
        race.weight[i] = FloatOr(p + 24 + 4 * i, 1);
    }
    race.playable = (U32(p + 32) & 1) != 0;
}

// Steps from point to point, added up: the first of a row goes on from the first of the row before.
bool ReadHeights(const std::uint8_t* p, std::vector<float>& heights)
{
    const float begin = F32(p);
    constexpr float FAR = 1e6f; // With the steps this stays whole.
    if (!(std::fabs(begin) < FAR))
        return false;
    float row = begin;
    for (std::size_t y = 0; y < Land::SIDE; ++y)
    {
        float height = 0;
        for (std::size_t x = 0; x < Land::SIDE; ++x)
        {
            const float step = static_cast<std::int8_t>(p[4 + y * Land::SIDE + x]);
            height = x == 0 ? row += step : height + step;
            heights[y * Land::SIDE + x] = height * 8;
        }
    }
    return true;
}

// The shares of a layer: which point, and how much.
void ReadShares(const One& field, std::vector<float>& shares)
{
    for (std::size_t at = 0; at + 8 <= field.size; at += 8)
    {
        const std::size_t point = U16(field.bytes + at);
        float share = FloatOr(field.bytes + at + 4, 0);
        if (share > 1)
            share /= 100;
        if (point < shares.size())
            shares[point] = std::clamp(share, 0.0f, 1.0f);
    }
}

// The values that are there. In a short one the last two bytes do not count, and the harm is 0.
void ReadWaterData(const One& field, Water& water)
{
    constexpr std::size_t VALUES = 100;
    const std::size_t good = std::min<std::size_t>(field.size < 2 ? 0 : (field.size - 2) / 4 * 4, VALUES);
    const auto number = [&](std::size_t at, float& to)
    {
        if (at + 4 <= good)
            to = FloatOr(field.bytes + at, to);
    };
    const auto colour = [&](std::size_t at, Colour& to)
    {
        if (at + 4 <= good)
            to = {field.bytes[at], field.bytes[at + 1], field.bytes[at + 2]};
    };
    const auto waves = [&](std::size_t at, Water::Waves& to)
    {
        for (float* const one : {&to.force, &to.speed, &to.fading, &to.damping, &to.size})
        {
            number(at, *one);
            at += 4;
        }
    };
    number(0, water.windSpeed);
    number(4, water.windTurn);
    number(8, water.waveHeight);
    number(12, water.waveOften);
    number(16, water.sunStrength);
    number(20, water.mirror);
    number(24, water.mirrorFlat);
    number(28, water.pictureMoves[0]);
    number(32, water.pictureMoves[1]);
    number(36, water.fogNear);
    number(40, water.fogFar);
    colour(44, water.shallow);
    colour(48, water.deep);
    colour(52, water.mirrored);
    if (60 <= good)
        water.pictureMix = field.bytes[56];
    waves(60, water.rain);
    waves(80, water.inside);
    if (field.size >= VALUES + 2)
        water.harm = U16(field.bytes + VALUES);
}
} // namespace

bool Read(const Records& records, Id id, Contents& contents, std::string& error) noexcept
{
    const auto see = [&](const One& field)
    {
        if (field.kind == Letters("CNTO") && field.size == 8)
        {
            const auto count = static_cast<std::int32_t>(U32(field.bytes + 4));
            contents.lines.push_back({Number(records, field), count == INT32_MIN ? 0 : std::abs(count)});
        }
        else if (field.kind == Letters("DATA") && field.size == 5) // Only a chest has so many.
            contents.comesBack = (field.bytes[0] & 2) != 0;
    };
    return Each(records, id, {Letters("CONT"), Letters("NPC_"), Letters("CREA")}, "chest or person", contents, error,
                see);
}

bool Read(const Records& records, Id id, Global& global, std::string& error) noexcept
{
    return Each(records, id, {Letters("GLOB")}, "global number", global, error,
                [&](const One& field)
                {
                    if (field.kind == Letters("EDID"))
                        global.editorName = Text(field);
                    else if (field.kind == Letters("FNAM") && field.size == 1)
                        global.type = static_cast<char>(field.bytes[0]);
                    else if (IsNumber(field, Letters("FLTV")))
                        global.value = FloatOr(field.bytes, 0);
                });
}

bool Read(const Records& records, Id id, Race& race, std::string& error) noexcept
{
    // What INDX and the fields behind it mean: the face after NAM0, the body after NAM1.
    enum
    {
        NOTHING,
        FACE,
        BODY
    } where = NOTHING;
    std::size_t who = 0;
    Race::Part* part = nullptr;
    const auto see = [&](const One& field)
    {
        const std::uint8_t* const p = field.bytes;
        const auto both = [&](OfBoth<Id>& to) { to = {Number(records, field), Number(records, field, 4)}; };
        const auto toChoose = [&](std::vector<Id>& to)
        {
            to.clear();
            for (std::size_t at = 0; at + 4 <= field.size; at += 4)
                if (const Id one = Number(records, field, at); records.Find(one))
                    to.push_back(one);
        };
        if (field.kind == Letters("EDID"))
            race.editorName = Text(field);
        else if (field.kind == Letters("FULL"))
            race.name = Text(field);
        else if (field.kind == Letters("DESC"))
            race.text = Text(field);
        else if (IsNumber(field, Letters("SPLO")))
            race.spells.push_back(Number(records, field));
        else if (field.kind == Letters("XNAM") && field.size == 8)
            race.likings.push_back({Number(records, field), static_cast<std::int32_t>(U32(p + 4))});
        else if (field.kind == Letters("DATA") && field.size == 36)
            ReadRaceData(p, race);
        else if (field.kind == Letters("ATTR") && field.size == 16)
            for (std::size_t i = 0; i < 16; ++i)
                race.attributes[i / 8][i % 8] = p[i];
        else if (field.kind == Letters("VNAM") && field.size == 8) // With 4 bytes it means: their own.
            both(race.voice);
        else if (field.kind == Letters("DNAM") && field.size == 8)
            both(race.hair);
        else if (field.kind == Letters("CNAM") && field.size == 1)
            race.hairColour = p[0];
        else if (IsNumber(field, Letters("PNAM")))
            race.faceMost = FloatOr(p, race.faceMost);
        else if (IsNumber(field, Letters("UNAM")))
            race.faceMostOther = FloatOr(p, race.faceMostOther);
        else if (field.kind == Letters("NAM0") || field.kind == Letters("NAM1"))
        {
            where = field.kind == Letters("NAM0") ? FACE : BODY;
            who = 0;
            part = nullptr;
        }
        else if (where == BODY && (field.kind == Letters("MNAM") || field.kind == Letters("FNAM")))
        {
            who = field.kind == Letters("MNAM") ? 0 : 1;
            part = nullptr;
        }
        else if (IsNumber(field, Letters("INDX")))
        {
            const std::uint32_t which = U32(p);
            part = where == FACE && which < race.face.size()        ? &race.face[which]
                   : where == BODY && which < race.body[who].size() ? &race.body[who][which]
                                                                    : nullptr;
        }
        else if (part != nullptr && field.kind == Letters("MODL"))
            part->model = Text(field);
        else if (part != nullptr && field.kind == Letters("ICON"))
            part->picture = Text(field);
        else if (field.kind == Letters("HNAM"))
            toChoose(race.hairs);
        else if (field.kind == Letters("ENAM"))
            toChoose(race.eyes);
        else if (field.kind == Letters("FGGS"))
            race.faceShape = Floats(field);
        else if (field.kind == Letters("FGGA"))
            race.faceUneven = Floats(field);
        else if (field.kind == Letters("FGTS"))
            race.faceTone = Floats(field);
    };
    return Each(records, id, {Letters("RACE")}, "race", race, error, see);
}

bool Read(const Records& records, Id id, Class& one, std::string& error) noexcept
{
    const auto see = [&](const One& field)
    {
        const std::uint8_t* const p = field.bytes;
        if (field.kind == Letters("EDID"))
            one.editorName = Text(field);
        else if (field.kind == Letters("FULL"))
            one.name = Text(field);
        else if (field.kind == Letters("DESC"))
            one.text = Text(field);
        else if (field.kind == Letters("ICON"))
            one.picture = Text(field);
        else if (field.kind == Letters("DATA") && field.size >= 48)
        {
            one.attributes = {U32(p), U32(p + 4)};
            one.way = WayOf(U32(p + 8));
            for (std::size_t i = 0; i < one.skills.size(); ++i)
                one.skills[i] = U32(p + 12 + 4 * i);
            one.playable = (p[40] & 1) != 0;
            one.guard = (p[40] & 2) != 0;
            one.services = U32(p + 44);
            // Older ones end here.
            one.teaches = field.size >= 50 ? p[48] : 0;
            one.teachesUpTo = field.size >= 50 ? p[49] : 0;
        }
    };
    return Each(records, id, {Letters("CLAS")}, "class", one, error, see);
}

bool Read(const Records& records, Id id, Skill& skill, std::string& error) noexcept
{
    const auto see = [&](const One& field)
    {
        const std::uint8_t* const p = field.bytes;
        constexpr std::array<Kind, 4> RANKS = {Letters("ANAM"), Letters("JNAM"), Letters("ENAM"), Letters("MNAM")};
        if (field.kind == Letters("EDID"))
            skill.editorName = Text(field);
        else if (field.kind == Letters("DESC"))
            skill.text = Text(field);
        else if (field.kind == Letters("ICON"))
            skill.picture = Text(field);
        else if (field.kind == Letters("DATA") && field.size == 20)
        {
            skill.skill = U32(p);
            skill.attribute = U32(p + 4);
            skill.way = WayOf(U32(p + 8));
            skill.uses = {FloatOr(p + 12, 0), FloatOr(p + 16, 0)};
        }
        for (std::size_t i = 0; i < RANKS.size(); ++i)
            if (field.kind == RANKS[i])
                skill.ranks[i] = Text(field);
    };
    return Each(records, id, {Letters("SKIL")}, "skill", skill, error, see);
}

bool Read(const Records& records, Id id, BirthSign& sign, std::string& error) noexcept
{
    const auto see = [&](const One& field)
    {
        if (field.kind == Letters("EDID"))
            sign.editorName = Text(field);
        else if (field.kind == Letters("FULL"))
            sign.name = Text(field);
        else if (field.kind == Letters("DESC"))
            sign.text = Text(field);
        else if (field.kind == Letters("ICON"))
            sign.picture = Text(field);
        else if (IsNumber(field, Letters("SPLO")))
            sign.spells.push_back(Number(records, field));
    };
    return Each(records, id, {Letters("BSGN")}, "birth sign", sign, error, see);
}

bool Read(const Records& records, Id id, GroundKind& kind, std::string& error) noexcept
{
    const auto see = [&](const One& field)
    {
        const std::uint8_t* const p = field.bytes;
        if (field.kind == Letters("EDID"))
            kind.editorName = Text(field);
        else if (field.kind == Letters("ICON"))
            kind.picture = Text(field);
        else if (field.kind == Letters("HNAM") && field.size == 3)
        {
            kind.material = p[0];
            kind.rough = p[1];
            kind.bounce = p[2];
        }
        else if (field.kind == Letters("SNAM") && field.size == 1)
            kind.shine = p[0];
        else if (IsNumber(field, Letters("GNAM")))
            kind.grasses.push_back(Number(records, field));
    };
    return Each(records, id, {Letters("LTEX")}, "kind of ground", kind, error, see);
}

bool Read(const Records& records, Id id, Land& land, std::string& error) noexcept
{
    struct Placed
    {
        std::uint16_t number;
        std::size_t part;
        Land::Layer layer;
    };
    std::vector<Placed> layers;
    bool shares = false; // Whether the field before was an ATXT.
    bool good = true;
    const auto see = [&](const One& field)
    {
        const std::uint8_t* const p = field.bytes;
        const bool afterLayer = shares;
        shares = false;
        if (field.kind == Letters("VHGT") && field.size >= 4 + Land::POINTS)
        {
            land.flat = false;
            land.heights.resize(Land::POINTS);
            good = ReadHeights(p, land.heights);
        }
        else if (field.kind == Letters("VNML") && field.size == 3 * Land::POINTS)
        {
            land.normals.resize(Land::POINTS);
            for (std::size_t i = 0; i < Land::POINTS; ++i)
            {
                const float x = static_cast<std::int8_t>(p[3 * i]), y = static_cast<std::int8_t>(p[3 * i + 1]),
                            z = static_cast<std::int8_t>(p[3 * i + 2]);
                const float length = std::sqrt(x * x + y * y + z * z);
                land.normals[i] = length > 0 ? std::array<float, 3>{x / length, y / length, z / length}
                                             : std::array<float, 3>{0, 0, 1};
            }
        }
        else if (field.kind == Letters("VCLR") && field.size == 3 * Land::POINTS)
        {
            land.colours.resize(Land::POINTS);
            for (std::size_t i = 0; i < Land::POINTS; ++i)
                land.colours[i] = {p[3 * i], p[3 * i + 1], p[3 * i + 2]};
        }
        else if (field.kind == Letters("BTXT") && field.size == 8 && p[4] < 4)
            land.parts[p[4]].ground = Number(records, field);
        else if (field.kind == Letters("ATXT") && field.size == 8 && p[4] < 4)
        {
            layers.push_back({U16(p + 6), p[4], {Number(records, field), std::vector<float>(Land::PART_POINTS)}});
            shares = true;
        }
        else if (field.kind == Letters("VTXT") && afterLayer)
            ReadShares(field, layers.back().layer.shares);
    };
    if (id == 0)
    {
        const auto none = [&]
        {
            land = Land();
            land.heights.assign(Land::POINTS, Land::FLAT);
            return true;
        };
        return Guarded(error, none);
    }
    if (!Each(records, id, {Letters("LAND")}, "ground", land, error, see))
        return false;
    if (!good)
    {
        error = "the heights of the ground " + Hex(id) + " are damaged";
        return false;
    }
    const auto place = [&]
    {
        std::stable_sort(layers.begin(), layers.end(),
                         [](const Placed& a, const Placed& b) { return a.number < b.number; });
        for (Placed& one : layers)
            land.parts[one.part].layers.push_back(std::move(one.layer));
        if (land.flat)
            land.heights.assign(Land::POINTS, Land::FLAT);
        return true;
    };
    return Guarded(error, place);
}

bool Read(const Records& records, Id id, Water& water, std::string& error) noexcept
{
    const auto see = [&](const One& field)
    {
        const std::uint8_t* const p = field.bytes;
        if (field.kind == Letters("EDID"))
            water.editorName = Text(field);
        else if (field.kind == Letters("TNAM"))
            water.picture = Text(field);
        else if (field.kind == Letters("MNAM"))
            water.material = Text(field);
        else if (field.kind == Letters("ANAM") && field.size == 1)
            water.covers = p[0];
        else if (field.kind == Letters("FNAM") && field.size == 1)
        {
            water.hurts = (p[0] & 1) != 0;
            water.mirrors = (p[0] & 2) != 0;
        }
        else if (IsNumber(field, Letters("SNAM")))
            water.sound = Number(records, field);
        else if (field.kind == Letters("GNAM") && field.size == 12)
        {
            water.byDay = Number(records, field);
            water.byNight = Number(records, field, 4);
            water.fromBelow = Number(records, field, 8);
        }
        else if (field.kind == Letters("DATA"))
            ReadWaterData(field, water);
    };
    return Each(records, id, {Letters("WATR")}, "water", water, error, see);
}

bool Read(const Records& records, Id id, World& world, std::string& error) noexcept
{
    std::string picture;
    const auto see = [&](const One& field)
    {
        const std::uint8_t* const p = field.bytes;
        const auto corner = [&](std::array<float, 2>& to) { to = {FloatOr(p, 0), FloatOr(p + 4, 0)}; };
        if (field.kind == Letters("EDID"))
            world.editorName = Text(field);
        else if (field.kind == Letters("FULL"))
            world.name = Text(field);
        else if (IsNumber(field, Letters("WNAM")))
            world.within = Number(records, field);
        else if (IsNumber(field, Letters("CNAM")))
            world.climate = Number(records, field);
        else if (field.kind == Letters("ICON"))
            picture = Text(field);
        else if (field.kind == Letters("MNAM") && field.size == 16)
        {
            const auto land = [p](std::size_t at) { return static_cast<std::int16_t>(U16(p + at)); };
            world.map = World::Map{{},
                                   static_cast<std::int32_t>(U32(p)),
                                   static_cast<std::int32_t>(U32(p + 4)),
                                   {land(8), land(10)},
                                   {land(12), land(14)}};
        }
        else if (field.kind == Letters("DATA") && field.size == 1)
        {
            world.small = (p[0] & 0x1) != 0;
            world.noTravel = (p[0] & 0x2) != 0;
            world.oblivion = (p[0] & 0x4) != 0;
            world.noWaterFarAway = (p[0] & 0x10) != 0;
        }
        else if (field.kind == Letters("NAM0") && field.size == 8)
            corner(world.southWest);
        else if (field.kind == Letters("NAM9") && field.size == 8)
            corner(world.northEast);
        else if (IsNumber(field, Letters("SNAM")))
            world.music = U32(p);
    };
    if (!Each(records, id, {Letters("WRLD")}, "world", world, error, see))
        return false;
    if (world.map)
        world.map->picture = std::move(picture);
    world.water = records.WaterOfWorld(id);
    return true;
}
} // namespace septim::records
