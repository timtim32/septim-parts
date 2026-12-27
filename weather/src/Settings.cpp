#include "septim/weather/Settings.h"

#include <cmath>

namespace septim::weather
{
namespace
{
#define SETTING(name, member)                                                                                          \
    {                                                                                                                  \
        name, name[0] == 'i', [](Settings& s) -> float& { return s.member; }                                           \
    }

const Setting ALL[] = {
    SETTING("fWeatherTransMin", shortestChange),
    SETTING("fWeatherTransMax", longestChange),
    SETTING("fWeatherTransAccel", hurry),
    SETTING("fDaytimeColorExtension", longerDay),
    SETTING("fUnderwaterFullDepth", deepWater),
    SETTING("fNearDistance", nearestDrawn),
    SETTING("fSunAlphaTransTime", sunFades),
    SETTING("fSunXExtreme", sunAcross),
    SETTING("fSunYExtreme", sunAside),
    SETTING("fSunZExtreme", sunDown),
    SETTING("fSunReduceGlareSpeed", glareChanges),
    SETTING("fSunMinimumGlareScale", glareLeast),
    SETTING("fWeatherCloudSpeedMax", cloudSpeed),
    SETTING("fWeatherFlashDirectional", flashOnSunlight),
    SETTING("fWeatherFlashAmbient", flashOnAmbient),
    SETTING("fWeatherFlashDuration", flashLasts),
    SETTING("fMagicSunDamageBaseDamage", sunHarm),
    SETTING("fMagicSunDamageWaterScale", sunHarmUnderWater),
    SETTING("iCrimeDaysInPrisonMod", goldForADay),
};
#undef SETTING

char Small(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }
bool Same(std::string_view a, std::string_view b)
{
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (Small(a[i]) != Small(b[i]))
            return false;
    return true;
}
} // namespace

const Setting* AllSettings(std::size_t& count) noexcept
{
    count = sizeof(ALL) / sizeof(ALL[0]);
    return ALL;
}

bool Set(Settings& settings, std::string_view name, float value) noexcept
{
    if (!std::isfinite(value))
        return false;
    for (const Setting& one : ALL)
        if (Same(one.name, name))
        {
            one.of(settings) = one.whole ? std::trunc(value) : value;
            return true;
        }
    return false;
}
} // namespace septim::weather
