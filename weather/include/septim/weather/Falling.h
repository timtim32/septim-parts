// Rain, snow, thunder and sounds, and the answers for whoever asks about the weather.
#ifndef SEPTIM_WEATHER_FALLING_H
#define SEPTIM_WEATHER_FALLING_H

#include "septim/weather/Look.h"

namespace septim::weather
{
// How strong the rain, snow or thunder of the new and of the old weather is at a share of the change. The bytes are
// those of the weather: when it begins and when it ends.
float StrengthOfNew(float share, std::uint8_t begins) noexcept;
float StrengthOfOld(float share, std::uint8_t ends) noexcept;

struct Fall
{
    Id weather = 0;
    bool snow = false;
    float strength = 0; // 0 to 1. 0: nothing falls.
};
// Of the old and of the new weather, whatever the place. One rain after another: in between it is dry.
std::array<Fall, 2> FallsNow(const Sky& sky, const Almanac& almanac) noexcept;
// Whether to draw them at all.
inline bool SeesFalls(const Sky& sky, bool eyeUnderWater) noexcept
{
    return sky.where != Where::Room && !eyeUnderWater;
}
std::uint32_t DropsOf(float strength, std::uint32_t inModel) noexcept;

struct Stroke
{
    Id sound, weather;
    float strength;
};
// Keep one for the whole game.
struct Thunder
{
    double waited = 0;    // Since the last try, in seconds.
    float flash = 0;      // How strong the light of the last stroke still is, 0 to 1.
    float fades = 0;      // How much of it goes in a second.
    float lightning[3]{}; // Its colour.
};
// The strokes in these seconds of play, no more than one for a sound. `sounding` are the sounds that one hears still:
// they do not begin again. Repairs: tries are counted in time and not in pictures, so with few pictures there is as
// much thunder; and there is a flash also while the weather changes.
std::vector<Stroke> Go(Thunder& thunder, const Sky& sky, const Almanac& almanac, double seconds,
                       const std::vector<Id>& sounding, const Dice& dice, const Settings& settings);
// Lays the flash over sunlight, light from all sides and the lower clouds, up to the colour of the lightning. What is
// brighter than that already stays; the game brings it down as long as the flash lasts. [own]
void LightUp(Look& look, const Thunder& thunder, const Settings& settings) noexcept;

struct Loud
{
    Id sound;
    float loudness; // 0 to 1.
};
// All that sounds without end; thunder is in Go. A sound that both weathers have is there once, with the louder of the
// two.
std::vector<Loud> SoundsNow(const Sky& sky, const Almanac& almanac, bool eyeUnderWater);

struct Answers
{
    bool raining = false, snowing = false; // Only while it really falls.
    float pleasant = 0, cloudy = 0;        // Which share of the weathers is so.
    Id weather = 0;                        // The new one, from the first moment of a change.
    float share = 1;
    float wind = 0;
};
Answers Ask(const Sky& sky, const Almanac& almanac) noexcept;

// What the sun does to a vampire with a spell of this strength, in a second. `harm` is Look::sunHarm. Shade does not
// help: a fault that stays.
float SunHarm(float spell, double hour, const Climate& climate, float harm, Where where, bool underWater,
              const Settings& settings) noexcept;
} // namespace septim::weather

#endif
