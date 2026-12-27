// What a weather, a climate and a region are, as whoever read them hands them over. The bytes are those of the file.
#ifndef SEPTIM_WEATHER_WEATHER_H
#define SEPTIM_WEATHER_WEATHER_H

#include "septim/weather/Settings.h"

#include <array>
#include <vector>

namespace septim::weather
{
// In the order of the file. The names are those that the part `sky` has for them, where it has one.
enum ColourOf
{
    HIGH, // The sky above.
    FOG,
    LOWER_CLOUDS,
    AMBIENT, // Light from all sides.
    SUNLIGHT,
    SUN, // The sun itself.
    STARS,
    LOW, // The sky below.
    NEAR_HORIZON,
    UPPER_CLOUDS,
    COLOURS
};
enum TimeOfDay
{
    SUNRISE,
    DAYTIME,
    SUNSET,
    NIGHT,
    TIMES
};
// The numbers for the eye. 0 stands for what the player's ini file says. The tenth and the eleventh are not used.
enum EyeNumber
{
    EYE_SPEED,
    GLOW_WIDTH,
    GLOW_ROUNDS,
    SHINES_BY_ITSELF,
    LIGHT_AIMED_AT,
    UPPER_LIMIT,
    BRIGHT_STRENGTH,
    BRIGHT_FROM,
    SKY_BRIGHTNESS, // This one is never in the ini file: Settings::skyBrightness stands for 0.
    EYE_SUN = 11,
    EYE_GRASS,
    EYE_TREES,
    EYE_NUMBERS
};
using Eye = std::array<float, EYE_NUMBERS>;

enum Kind : std::uint8_t
{
    PLEASANT = 1,
    CLOUDY = 2,
    RAIN = 4,
    SNOW = 8
};
enum class SoundSort : std::uint32_t
{
    Usual,
    Rain,
    Wind,
    Thunder
};

struct Weather
{
    struct Sound
    {
        Id sound;
        SoundSort sort;
    };

    Id id = 0;
    std::uint8_t colours[COLOURS][TIMES][3] = {}; // Red, green, blue.
    float fogNearByDay = 0, fogFarByDay = 0, fogNearByNight = 0, fogFarByNight = 0;
    Eye eye{};
    std::uint8_t wind = 0, lowerCloudSpeed = 0, upperCloudSpeed = 0;
    std::uint8_t change = 0;
    std::uint8_t glare = 0, sunHarm = 0;
    std::uint8_t rainBegins = 0, rainEnds = 0, thunderBegins = 0, thunderEnds = 0;
    std::uint8_t thunderRare = 0;
    std::uint8_t kind = 0; // Kind. The other bits do not count.
    std::array<std::uint8_t, 3> lightning{255, 255, 255};
    std::vector<Sound> sounds;
};

struct Chance
{
    Id weather;
    std::int32_t chance; // 0 and below: never.
};

struct Climate
{
    Id id = 0;
    float sunriseBegins = 6, sunriseEnds = 10, sunsetBegins = 16, sunsetEnds = 20;
    std::uint8_t changeable = 0;
    bool largeMoon = false, smallMoon = false;
    std::uint8_t daysPerPhase = 3;
    std::vector<Chance> weathers;
};

struct Region
{
    using Point = std::array<float, 2>;

    Id id = 0, world = 0;
    std::vector<std::vector<Point>> outlines;
    bool goesBeforeOthers = false;
    std::uint8_t priority = 0;
    std::vector<Chance> weathers;
};

// All that there are.
struct Almanac
{
    std::vector<Weather> weathers;
    std::vector<Climate> climates;
    std::vector<Region> regions;

    // Null when there is none.
    const Weather* FindWeather(Id id) const noexcept;
    const Climate* FindClimate(Id id) const noexcept;
    const Region* FindRegion(Id id) const noexcept;
};
} // namespace septim::weather

#endif
