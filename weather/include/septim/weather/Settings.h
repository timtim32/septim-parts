// The numbers that the clock and the weather count with. Those with a name in the game can be laid over by that name,
// as in the part `rules`. [measured] where a name stands behind them; the others are [code].
//
//     Settings settings;
//     for (const auto& [name, value] : playersFiles)
//         Set(settings, name, value); // False for a name that is not used here.
#ifndef SEPTIM_WEATHER_SETTINGS_H
#define SEPTIM_WEATHER_SETTINGS_H

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace septim::weather
{
using Id = std::uint32_t; // The number of a weather, a climate, a region or a sound. 0: none.

// Angles in degrees: 0 rises, 90 is the highest.
struct MoonSettings
{
    double speed;         // Degrees in a minute of the game.
    float size, turned;   // To the side.
    float inFrom, inTo;   // Fades in between these,
    float outFrom, outTo; // and out between these.
};

struct Settings
{
    // The change from one weather to the next, in hours.
    float shortestChange = 0.01f, longestChange = 0.99f; // fWeatherTransMin, fWeatherTransMax
    float hurry = 4;                                     // fWeatherTransAccel
    // Until a new weather is drawn, in hours: for a climate that changes all the time, and how much more for one that
    // does not.
    float shortestWait = 1, longerWait = 22;

    float longerDay = 1;    // fDaytimeColorExtension: the sky has colour this long before sunrise and after sunset.
    float deepWater = 1000; // fUnderwaterFullDepth
    float farthestFog = 163840, roomFogBegins = 0.17f;
    float nearestDrawn = 10; // fNearDistance

    // Colours above 1. The player chooses it. Without it the sky has a brightness of 1.
    bool brightLight = true;
    float skyBrightness = 1.1f; // Of a weather that says 0 or nothing.

    float sunFades = 0.5f;                                 // fSunAlphaTransTime, hours
    float sunAcross = -400, sunAside = 25, sunDown = -100; // fSunXExtreme, fSunYExtreme, fSunZExtreme
    float glareChanges = 6, glareLeast = 0.175f;           // fSunReduceGlareSpeed, fSunMinimumGlareScale
    // The page gives no name of the game for these. The large moon does not fade in the game, because two of its
    // numbers are the wrong way round there. Repaired: only seen.
    MoonSettings largeMoon{0.25, 100, 35, 60, 75, 105, 120};
    MoonSettings smallMoon{0.30, 40, 50, 65, 80, 100, 115};
    float discFadesEarlier = 4; // Degrees.

    float cloudSpeed = 0.1f; // fWeatherCloudSpeedMax

    float flashOnSunlight = 1, flashOnAmbient = 0.05f; // fWeatherFlashDirectional, fWeatherFlashAmbient
    float flashOnClouds = 1;
    float flashLasts = 0.3f;    // fWeatherFlashDuration, seconds
    float thunderEvery = 0.03f; // Seconds between two tries.

    float sunHarm = 2, sunHarmUnderWater = 0.2f; // fMagicSunDamageBaseDamage, fMagicSunDamageWaterScale
    float goldForADay = 100;                     // iCrimeDaysInPrisonMod

    Id usualClimate = 0x15F, usualWeather = 0x15E; // Where there is none.
};

// The settings that have a name in the game.
struct Setting
{
    const char* name;
    bool whole; // A whole number.
    float& (*of)(Settings& settings);
};
const Setting* AllSettings(std::size_t& count) noexcept;

// Capitals do not matter. False, and nothing changes, for a name that is not here or a value that is not a number.
bool Set(Settings& settings, std::string_view name, float value) noexcept;
} // namespace septim::weather

#endif
