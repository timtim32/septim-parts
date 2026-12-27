// What a weather gives at an hour, and where sun, moons and stars are.
//
//     const Look look = LookNow(sky, almanac, eyeOfTheIniFile, settings);
//     sky::SetColours(dome, look.colours[NEAR_HORIZON], look.colours[LOW], look.colours[HIGH], look.brightness);
#ifndef SEPTIM_WEATHER_LOOK_H
#define SEPTIM_WEATHER_LOOK_H

#include "septim/weather/Clock.h"
#include "septim/weather/Sky.h"

namespace septim::weather
{
// ---- The hour ----

// Which share each of the four times has at an hour; together 1. Everything that has a colour goes by this one
// function. Held against the game at 158 times of a day. [measured]
std::array<float, TIMES> SharesOf(double hour, const Climate& climate, const Settings& settings) noexcept;
// 0 at night, 1 by day. The fog goes straight from the one to the other, over the whole morning and the whole evening.
float DayShare(double hour, const Climate& climate, const Settings& settings) noexcept;
// How much of a water is the one of the day, where it is another one at night. By the hours of the climate as they are:
// an hour less than all that has a colour.
float WaterOfDay(double hour, const Climate& climate) noexcept;

// ---- Colours and numbers ----

struct Look
{
    float colours[COLOURS][3] = {}; // 0 to 1; by ColourOf.
    float fogNear = 0, fogFar = 0;  // The near one may be below 0.
    float wind = 0;                 // 0 to 1.
    float lowerCloudSpeed = 0, upperCloudSpeed = 0;
    float glare = 0;   // Times how much of the sun is seen.
    float sunHarm = 0; // For vampires.
    // Times red, green and blue of dome, clouds, sun, glare and moons with their discs. The stars do not take it.
    // Repaired: in a change it goes evenly for all, and in the game for the clouds only.
    float brightness = 1;
    Eye eye{};
};
// `ini`: what counts where the weather has 0.
Look LookOf(const Weather& weather, double hour, const Climate& climate, const Eye& ini,
            const Settings& settings) noexcept;
Look Mixed(const Look& from, const Look& to, float share) noexcept;
// Of the weather now, or on the way to it. In an ordinary room there is no wind; its light and fog are its own.
Look LookNow(const Sky& sky, const Almanac& almanac, const Eye& ini, const Settings& settings) noexcept;

// ---- Fog ----

inline bool HasFog(float fogNear, float fogFar) noexcept { return fogFar > fogNear; }
struct Fog
{
    float fogNear, fogFar;
};
// Of an ordinary room, from what its light says.
Fog FogOfRoom(float fogNear, float fogFar, const Settings& settings) noexcept;
// When the far land is off: all of it is drawn together towards the eye, so that it ends where one can see. In rooms
// too, and not under water.
Fog FogDrawnIn(const Fog& fog, float sight, const Settings& settings) noexcept;
struct UnderWater
{
    float colour[3];
    bool sky; // Deeper than half of the full depth it is not drawn.
};
// `sunlight` is null inside.
UnderWater FogUnderWater(const float (&shallow)[3], const float (&deep)[3], float depth, const float (*sunlight)[3],
                         const Settings& settings) noexcept;

// ---- Sun, moons, stars and clouds ----

struct SunNow
{
    float place[3]; // East, to the side, up. Below the horizon the height is not true: it is not seen then.
    float solid;    // How much it is seen, 0 to 1.
    float light[3]; // Where its light goes, of length 1.
};
// The light does not come from the picture of the sun, and at night it runs back the same way. That stays in the old
// look. Where another look wants the light of a moon at night, `light` is the one place to change.
SunNow SunAt(double hour, const Climate& climate, const Settings& settings) noexcept;
// How large the glare is after so many seconds, when something stands before all of the sun or not. 1 is all of
// it. Below Settings::glareLeast it is 0 and not drawn, and then it grows from 0 again.
float GlareScale(float scale, bool hidden, float seconds, const Settings& settings) noexcept;

struct MoonNow
{
    float angle = 0;  // On its way: 90 is the highest.
    float turned = 0; // To the side.
    float size = 0;
    float solid = 0; // How much it is seen, 0 to 1.
    float disc = 0;  // The dark disc behind it, in the colour HIGH, so that no star shines through. None by day.
    int phase = 0;   // 0 full, 4 new, 7 three quarters and growing.
};
// Worked out from the clock each time. The game adds up instead, and loses whole days on a journey: repaired.
MoonNow MoonAt(const Clock& clock, const Climate& climate, bool large, const Settings& settings) noexcept;
// Which phase its picture shows: a new one comes only while the moon is not seen, or at once after loading.
inline int PhaseShown(int shown, const MoonNow& moon, bool loaded) noexcept
{
    return loaded || moon.solid <= 0 ? moon.phase : shown;
}

// 0 to 1.
float StarsAt(double hour, const Climate& climate, const Settings& settings) noexcept;

// How far a layer of clouds has moved, 0 to 1: the picture repeats. `speed` is one of the two of a Look.
double CloudsMoved(double moved, float wind, float speed, double seconds, const Settings& settings) noexcept;
} // namespace septim::weather

#endif
