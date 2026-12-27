// What the records of weathers, climates and regions say: the bytes of the file with a name. What they do is for the
// part `weather`.
//
//     Climate climate;
//     if (Read(game, world.climate, climate, error))
//         for (const WeatherChance& one : climate.weathers)
//             ...
//
// As in Kinds.h: false with the reason in `error` when there is no such form, when it is of another kind, or when its
// bytes are damaged.
#ifndef SEPTIM_RECORDS_WEATHER_H
#define SEPTIM_RECORDS_WEATHER_H

#include "septim/records/Records.h"

namespace septim::records
{
struct WeatherChance
{
    Id weather;
    std::int32_t chance; // The sum of a list need not be 100.
};

// WTHR.
struct Weather
{
    // Each colour stands there for four times: sunrise, day, sunset, night.
    static constexpr std::size_t COLOURS = 10, TIMES = 4, EYE = 14;
    struct Sound
    {
        Id sound;
        std::uint32_t sort; // 0 usual, 1 rain, 2 wind, 3 thunder.
    };

    Id id = 0;
    std::string editorName;
    std::string lowerClouds, upperClouds; // Pictures.
    std::string falls;                    // The model of the rain or snow. Empty: none.
    // Sky above, fog, lower clouds, light from all sides, sunlight, the sun itself, stars, sky below, horizon, upper
    // clouds.
    std::array<std::array<Colour, TIMES>, COLOURS> colours{};
    float fogNearByDay = 0, fogFarByDay = 0, fogNearByNight = 0, fogFarByNight = 0;
    std::array<float, EYE> eye{0, 0, 0, 0, 0, 0, 0, 0, 1.1f}; // Numbers for the eye.
    std::uint8_t wind = 0, lowerCloudSpeed = 0, upperCloudSpeed = 0;
    std::uint8_t change = 0; // How long it takes until it is there.
    std::uint8_t glare = 0, sunHarm = 0;
    std::uint8_t rainBegins = 0, rainEnds = 0, thunderBegins = 0, thunderEnds = 0;
    std::uint8_t thunderRare = 0;
    std::uint8_t kind = 0; // Bits: 1 pleasant, 2 cloudy, 4 rain, 8 snow.
    Colour lightning{255, 255, 255};
    std::vector<Sound> sounds;
    std::vector<Counted> skippedFields; // What stands there too and is not read.
};

// CLMT.
struct Climate
{
    Id id = 0;
    std::string editorName;
    // Hours, in steps of 10 minutes.
    float sunriseBegins = 0, sunriseEnds = 0, sunsetBegins = 0, sunsetEnds = 0;
    std::uint8_t changeable = 0;
    bool largeMoon = false, smallMoon = false;
    std::uint8_t daysPerPhase = 0;
    std::vector<WeatherChance> weathers;
    std::string sun, sunGlare; // Pictures.
    std::string stars;         // A model.
    std::vector<Counted> skippedFields;
};

// REGN: where it is, and what it says about weather.
struct Region
{
    using Point = std::array<float, 2>;

    Id id = 0;
    std::string editorName;
    Id world = 0;
    std::vector<std::vector<Point>> outlines;
    // Of the part about weather.
    bool goesBeforeOthers = false;
    std::uint8_t priority = 0;
    std::vector<WeatherChance> weathers; // Empty: it says nothing about weather.
    std::vector<Counted> skippedFields;  // Grass, sounds, names on the map and so on.
};

bool Read(const Records& records, Id id, Weather& weather, std::string& error) noexcept;
bool Read(const Records& records, Id id, Climate& climate, std::string& error) noexcept;
bool Read(const Records& records, Id id, Region& region, std::string& error) noexcept;
} // namespace septim::records

#endif
