// Which weather it is, and how one becomes the next.
//
//     Sky sky;
//     GoTo(sky, Where::Outside, ClimateHere(...), RegionAt(...), settings); // At every new room or land.
//     Update(sky, clock.Hour(), almanac, dice, settings);                   // At every picture, and each hour of
//     waiting. sky.now, sky.before, sky.share
#ifndef SEPTIM_WEATHER_SKY_H
#define SEPTIM_WEATHER_SKY_H

#include "septim/weather/Weather.h"

#include <functional>

namespace septim::weather
{
// Any whole number, by chance. The same dice give the same weather.
using Dice = std::function<std::uint32_t()>;

enum class Where : std::uint8_t // The numbers are those of a save.
{
    Nowhere,
    Room,
    RoomLikeOutside,
    Outside
};

struct Sky
{
    struct OfRegion
    {
        Id region, weather;
    };

    Id now = 0;    // From the first moment of a change on this is the new one. 0: there is none yet.
    Id before = 0; // While a change is under way. 0: none is.
    Id usual = 0;  // What the climate drew, or a script made the usual one. 0: draw at the next picture.
    Id forced = 0; // By a script.
    double hour = 0, lastChange = 0; // Of the clock: when the last change began.
    float share = 1;                 // Of the new one.
    bool hurried = false;
    float hurriedAt = 0; // The share at which that began.
    Where where = Where::Nowhere;
    Id climate = 0, region = 0;
    // The weather of every region that has a list of its own, also where the player is not.
    std::vector<OfRegion> regions;

    bool Changing() const noexcept { return before != 0; }
};

// ---- Where he is ----

// `own` is the climate of the room, or of the outermost world around a land. In an ordinary room the one from before
// stays.
Id ClimateHere(Where where, Id own, Id before, const Settings& settings) noexcept;
// The region that counts at a place, out of those that the land names, in that order. 0: none.
Id RegionAt(const Almanac& almanac, const std::vector<Id>& named, Id world, float x, float y) noexcept;
// For each new room and land that he enters, and not in between: a script may have taken the region away until then.
// The region counts only outside; in a room the one from before stays. With another climate everything starts again.
void GoTo(Sky& sky, Where where, Id climate, Id region, const Settings& settings) noexcept;

// ---- Time goes on ----

float HoursToWait(std::uint8_t changeable, const Settings& settings) noexcept;
float HoursOfChange(std::uint8_t change, const Settings& settings) noexcept; // Of the new weather.
// Hours since the last change, modulo 24. Fault, stays: so a long wait can jump over the hour in which a new weather is
// drawn, and the old one stays for another day.
double HoursSinceChange(const Sky& sky) noexcept;

// `arrives`: from a journey on the map. Then no script forces a weather any more, and the new one is there at once.
void Update(Sky& sky, double hour, const Almanac& almanac, const Dice& dice, const Settings& settings,
            bool arrives = false);

// One out of a list, 0 when nothing in it has a chance.
Id Draw(const std::vector<Chance>& chances, std::uint32_t dice);

// ---- What scripts order ----

// SetWeather: it becomes the usual one, or with `forced` the one that counts until it is let go.
void SetWeather(Sky& sky, Id weather, bool forced) noexcept;
// ForceWeather: it is there at once, and any change ends. Without `forced` it is the usual one, and what a script
// forced is let go. With it the usual one is emptied: there is a new draw at the next picture, also for all regions,
// and that is what comes after Release.
void ForceWeather(Sky& sky, Id weather, bool forced) noexcept;
// ReleaseWeatherOverride.
void Release(Sky& sky) noexcept;

// ---- Saves ----

// What a save keeps. Fault, stays: the weathers of the other regions are not in it. Until the next draw the climate's
// weather counts there.
struct SavedSky
{
    Id now = 0, before = 0, usual = 0, forced = 0;
    float hour = 0, lastChange = 0, share = 1;
    Where where = Where::Nowhere;
    bool hurried = false;
    float hurriedAt = 0;
    Id region = 0, weatherOfRegion = 0; // These stand with the player.
};
SavedSky Save(const Sky& sky) noexcept;
Sky Load(const SavedSky& saved, Id climate);
} // namespace septim::weather

#endif
