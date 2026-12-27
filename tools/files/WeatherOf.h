// Fills what the part `weather` wants with what the part `records` read. Neither knows the other.
#ifndef SEPTIM_TOOLS_FILES_WEATHEROF_H
#define SEPTIM_TOOLS_FILES_WEATHEROF_H

#include "septim/records/Kinds.h"
#include "septim/records/Weather.h"
#include "septim/weather/Weather.h"

#include <algorithm>
#include <string>

namespace septim
{
inline std::vector<weather::Chance> ChancesOf(const std::vector<records::WeatherChance>& from)
{
    std::vector<weather::Chance> to;
    for (const records::WeatherChance& one : from)
        to.push_back({one.weather, one.chance});
    return to;
}

inline weather::Weather WeatherOf(const records::Weather& from)
{
    weather::Weather to;
    to.id = from.id;
    for (std::size_t i = 0; i < weather::COLOURS; ++i)
        for (std::size_t t = 0; t < weather::TIMES; ++t)
            std::copy(from.colours[i][t].begin(), from.colours[i][t].end(), to.colours[i][t]);
    to.fogNearByDay = from.fogNearByDay;
    to.fogFarByDay = from.fogFarByDay;
    to.fogNearByNight = from.fogNearByNight;
    to.fogFarByNight = from.fogFarByNight;
    to.eye = from.eye;
    to.wind = from.wind;
    to.lowerCloudSpeed = from.lowerCloudSpeed;
    to.upperCloudSpeed = from.upperCloudSpeed;
    to.change = from.change;
    to.glare = from.glare;
    to.sunHarm = from.sunHarm;
    to.rainBegins = from.rainBegins;
    to.rainEnds = from.rainEnds;
    to.thunderBegins = from.thunderBegins;
    to.thunderEnds = from.thunderEnds;
    to.thunderRare = from.thunderRare;
    to.kind = from.kind;
    to.lightning = from.lightning;
    for (const records::Weather::Sound& one : from.sounds)
        to.sounds.push_back({one.sound, static_cast<weather::SoundSort>(one.sort)});
    return to;
}

inline weather::Climate ClimateOf(const records::Climate& from)
{
    weather::Climate to;
    to.id = from.id;
    to.sunriseBegins = from.sunriseBegins;
    to.sunriseEnds = from.sunriseEnds;
    to.sunsetBegins = from.sunsetBegins;
    to.sunsetEnds = from.sunsetEnds;
    to.changeable = from.changeable;
    to.largeMoon = from.largeMoon;
    to.smallMoon = from.smallMoon;
    to.daysPerPhase = from.daysPerPhase;
    to.weathers = ChancesOf(from.weathers);
    return to;
}

inline weather::Region RegionOf(const records::Region& from)
{
    weather::Region to;
    to.id = from.id;
    to.world = from.world;
    to.outlines = from.outlines;
    to.goesBeforeOthers = from.goesBeforeOthers;
    to.priority = from.priority;
    to.weathers = ChancesOf(from.weathers);
    return to;
}

// All of a game. False with the reason in `error` when one of them is damaged.
inline bool AlmanacOf(const records::Records& game, weather::Almanac& almanac, std::string& error)
{
    using records::Letters;
    const auto all = [&](auto form, records::Kind kind, auto& to, const auto& fill)
    {
        for (const records::Id id : game.OfKind(kind))
        {
            if (!records::Read(game, id, form, error))
                return false;
            to.push_back(fill(form));
        }
        return true;
    };
    almanac = {};
    return all(records::Weather(), Letters("WTHR"), almanac.weathers, WeatherOf) &&
           all(records::Climate(), Letters("CLMT"), almanac.climates, ClimateOf) &&
           all(records::Region(), Letters("REGN"), almanac.regions, RegionOf);
}
} // namespace septim

#endif
