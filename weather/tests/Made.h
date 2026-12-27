// Made-up weathers, climates and regions. None of it is from the game.
#ifndef SEPTIM_WEATHER_TESTS_MADE_H
#define SEPTIM_WEATHER_TESTS_MADE_H

#include "Check.h"
#include "septim/weather/Falling.h"

#include <algorithm>
#include <cmath>

using namespace septim::weather;

inline bool Near(double value, double page, double off) { return std::fabs(value - page) <= off; }
#define CHECK_NEAR(value, page, off)                                                                                   \
    check::Report(Near(value, page, off), #value, __FILE__, __LINE__, check::Values(value, page))
#define CHECK_LIKE(value, page) CHECK_NEAR(value, page, 0.00051)

inline const Settings GAME;
inline const Eye NO_INI{};

enum : Id
{
    CLEAR = 0x901,
    CLOUDS,
    RAINY,
    STORM,
    SNOWY,
    LAND_CLIMATE = 0x910,
    WILD_CLIMATE,
    TOWN = 0x920,
    COAST,
    WORLD = 0x930,
    THUNDER_A = 0x940,
    THUNDER_B,
    WIND_SOUND,
    RAIN_SOUND
};

// The same colour at all four times but for its red: 0, 100, 200 and 50.
inline Weather MakeWeather(Id id, std::uint8_t kind, std::uint8_t change = 255)
{
    Weather one;
    one.id = id;
    one.kind = kind;
    one.change = change;
    for (auto& colour : one.colours)
    {
        const std::uint8_t red[TIMES] = {0, 100, 200, 50};
        for (std::size_t t = 0; t < TIMES; ++t)
        {
            colour[t][0] = red[t];
            colour[t][1] = 51;
        }
    }
    one.fogNearByDay = 100;
    one.fogFarByDay = 1000;
    one.fogNearByNight = 0;
    one.fogFarByNight = 500;
    return one;
}

// Rain, snow and storm begin and end as the page has it for those of the game.
inline Almanac Make()
{
    Almanac all;
    all.weathers = {MakeWeather(CLEAR, PLEASANT), MakeWeather(CLOUDS, CLOUDY, 230), MakeWeather(RAINY, RAIN),
                    MakeWeather(STORM, RAIN, 173), MakeWeather(SNOWY, SNOW)};
    const auto falls = [&](std::size_t which, std::uint8_t begins, std::uint8_t ends)
    {
        all.weathers[which].rainBegins = begins;
        all.weathers[which].rainEnds = ends;
    };
    falls(2, 203, 52);
    falls(3, 229, 26);
    falls(4, 205, 50);
    all.weathers[0].wind = 51;
    all.weathers[0].sounds = {{WIND_SOUND, SoundSort::Wind}};
    all.weathers[2].wind = 255;
    all.weathers[2].sounds = {{WIND_SOUND, SoundSort::Wind}, {RAIN_SOUND, SoundSort::Rain}};
    Weather& storm = all.weathers[3];
    storm.thunderBegins = 205;
    storm.thunderEnds = 50;
    storm.thunderRare = 188;
    storm.sounds = {{THUNDER_A, SoundSort::Thunder}, {THUNDER_B, SoundSort::Thunder}};
    Climate land;
    land.id = LAND_CLIMATE;
    land.largeMoon = land.smallMoon = true;
    land.weathers = {{CLEAR, 100}};
    Climate wild = land;
    wild.id = WILD_CLIMATE;
    wild.changeable = 255;
    wild.weathers = {{RAINY, 60}, {CLOUDS, 30}, {SNOWY, 10}};
    all.climates = {land, wild};
    Region town;
    town.id = TOWN;
    town.world = WORLD;
    town.outlines = {{{0, 0}, {100, 0}, {100, 100}, {0, 100}}};
    town.weathers = {{CLOUDS, 100}};
    Region coast = town;
    coast.id = COAST;
    coast.outlines = {{{50, 0}, {200, 0}, {200, 100}, {50, 100}}};
    coast.weathers = {{RAINY, 100}};
    all.regions = {town, coast};
    return all;
}

// Dice that count up in great steps: no chance, and every run is the same.
inline Dice Even(std::uint32_t begin = 1)
{
    return [state = std::uint64_t{begin}]() mutable
    {
        state += 0x9E3779B97F4A7C15u;
        std::uint64_t x = (state ^ state >> 30) * 0xBF58476D1CE4E5B9u;
        x = (x ^ x >> 27) * 0x94D049BB133111EBu;
        return static_cast<std::uint32_t>(x >> 32);
    };
}

#endif
