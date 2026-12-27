#include "septim/records/Weather.h"

#include "Table.h"

#include <cmath>

namespace septim::records
{
namespace
{
using files::F32;
using files::U32;

struct Entry
{
    Kind kind;
    const std::uint8_t* bytes;
    std::size_t size;
    std::uint8_t file;
};

// Gives each field to `take`, and counts those that it does not know.
template <class To, class Take>
bool ReadAs(const Records& records, Id id, Kind kind, const char* name, To& to, std::string& error,
            const Take& take) noexcept
{
    const auto work = [&]
    {
        to = To();
        const std::optional<Form> form = records.Find(id);
        if (!form || form->kind != kind)
        {
            error = std::string("no ") + name + " " + Hex(id);
            return false;
        }
        to.id = id;
        FormFields fields;
        if (!records.ReadFields(id, fields, error))
            return false;
        for (const FormFields::One& one : fields.all)
            if (!take(Entry{one.kind, fields.bytes.data() + one.at, one.size, one.file}))
                Count(to.skippedFields, one.kind);
        return true;
    };
    return Guarded(error, work);
}

std::string TextIn(const Entry& field)
{
    const auto* const begin = reinterpret_cast<const char*>(field.bytes);
    return std::string(begin, std::find(begin, begin + field.size, '\0'));
}

// Numbers of 4 bytes each, as many as there are and as there is room for. One that is no number changes nothing.
void Floats(const Entry& field, float* const* to, std::size_t count)
{
    for (std::size_t i = 0; i < count && 4 * i + 4 <= field.size; ++i)
        if (const float value = F32(field.bytes + 4 * i); std::isfinite(value))
            *to[i] = value;
}

void Chances(const Records& records, const Entry& field, std::vector<WeatherChance>& to)
{
    to.clear();
    for (std::size_t at = 0; at + 8 <= field.size; at += 8)
        to.push_back({records.NumberIn(field.file, U32(field.bytes + at)),
                      static_cast<std::int32_t>(U32(field.bytes + at + 4))});
}

void Colours(const Entry& field, Weather& weather)
{
    for (std::size_t i = 0; i < Weather::COLOURS * Weather::TIMES && 4 * i + 4 <= field.size; ++i)
        for (std::size_t c = 0; c < 3; ++c)
            weather.colours[i / Weather::TIMES][i % Weather::TIMES][c] = field.bytes[4 * i + c];
}

void Data(const Entry& field, Weather& weather)
{
    std::uint8_t* const all[] = {&weather.wind,         &weather.lowerCloudSpeed, &weather.upperCloudSpeed,
                                 &weather.change,       &weather.glare,           &weather.sunHarm,
                                 &weather.rainBegins,   &weather.rainEnds,        &weather.thunderBegins,
                                 &weather.thunderEnds,  &weather.thunderRare,     &weather.kind,
                                 &weather.lightning[0], &weather.lightning[1],    &weather.lightning[2]};
    // An older one ends before the lightning, which stays white.
    const std::size_t count = field.size >= 15 ? 15 : std::min<std::size_t>(field.size, 12);
    for (std::size_t i = 0; i < count; ++i)
        *all[i] = field.bytes[i];
}

void Outline(const Entry& field, std::vector<Region::Point>& points)
{
    for (std::size_t at = 0; at + 8 <= field.size; at += 8)
        if (const Region::Point point{F32(field.bytes + at), F32(field.bytes + at + 4)};
            std::isfinite(point[0]) && std::isfinite(point[1]))
            points.push_back(point);
}
} // namespace

bool Read(const Records& records, Id id, Weather& weather, std::string& error) noexcept
{
    const auto take = [&](const Entry& field)
    {
        if (field.kind == Letters("EDID"))
            weather.editorName = TextIn(field);
        else if (field.kind == Letters("CNAM"))
            weather.lowerClouds = TextIn(field);
        else if (field.kind == Letters("DNAM"))
            weather.upperClouds = TextIn(field);
        else if (field.kind == Letters("MODL"))
            weather.falls = TextIn(field);
        else if (field.kind == Letters("NAM0"))
            Colours(field, weather);
        else if (field.kind == Letters("FNAM"))
        {
            float* const to[] = {&weather.fogNearByDay, &weather.fogFarByDay, &weather.fogNearByNight,
                                 &weather.fogFarByNight};
            Floats(field, to, 4);
        }
        else if (field.kind == Letters("HNAM"))
        {
            std::array<float*, Weather::EYE> to;
            for (std::size_t i = 0; i < to.size(); ++i)
                to[i] = &weather.eye[i];
            Floats(field, to.data(), to.size());
        }
        else if (field.kind == Letters("DATA"))
            Data(field, weather);
        else if (field.kind == Letters("SNAM") && field.size == 8)
            weather.sounds.push_back({records.NumberIn(field.file, U32(field.bytes)), U32(field.bytes + 4)});
        else
            return false;
        return true;
    };
    return ReadAs(records, id, Letters("WTHR"), "weather", weather, error, take);
}

bool Read(const Records& records, Id id, Climate& climate, std::string& error) noexcept
{
    const auto take = [&](const Entry& field)
    {
        const std::uint8_t* const p = field.bytes;
        if (field.kind == Letters("EDID"))
            climate.editorName = TextIn(field);
        else if (field.kind == Letters("WLST"))
            Chances(records, field, climate.weathers);
        else if (field.kind == Letters("FNAM"))
            climate.sun = TextIn(field);
        else if (field.kind == Letters("GNAM"))
            climate.sunGlare = TextIn(field);
        else if (field.kind == Letters("MODL"))
            climate.stars = TextIn(field);
        else if (field.kind == Letters("TNAM") && field.size == 6)
        {
            const auto hour = [p](std::size_t i) { return static_cast<float>(p[i]) / 6; };
            climate.sunriseBegins = hour(0);
            climate.sunriseEnds = hour(1);
            climate.sunsetBegins = hour(2);
            climate.sunsetEnds = hour(3);
            climate.changeable = p[4];
            climate.largeMoon = (p[5] & 0x80) != 0;
            climate.smallMoon = (p[5] & 0x40) != 0;
            climate.daysPerPhase = p[5] & 0x3F;
        }
        else
            return false;
        return true;
    };
    return ReadAs(records, id, Letters("CLMT"), "climate", climate, error, take);
}

bool Read(const Records& records, Id id, Region& region, std::string& error) noexcept
{
    constexpr std::uint32_t OF_WEATHER = 3;
    // RDAT stands before each part, and says what the part is about.
    bool before = false;
    std::uint8_t priority = 0;
    const auto take = [&](const Entry& field)
    {
        const std::uint8_t* const p = field.bytes;
        if (field.kind == Letters("EDID"))
            region.editorName = TextIn(field);
        else if (field.kind == Letters("WNAM") && field.size == 4)
            region.world = records.NumberIn(field.file, U32(p));
        else if (field.kind == Letters("RPLD"))
            Outline(field, region.outlines.emplace_back());
        else if (field.kind == Letters("RDAT") && field.size == 8 && U32(p) == OF_WEATHER)
        {
            before = (p[4] & 1) != 0;
            priority = p[5];
        }
        else if (field.kind == Letters("RDWT"))
        {
            region.goesBeforeOthers = before;
            region.priority = priority;
            Chances(records, field, region.weathers);
        }
        else
            return false;
        return true;
    };
    return ReadAs(records, id, Letters("REGN"), "region", region, error, take);
}
} // namespace septim::records
