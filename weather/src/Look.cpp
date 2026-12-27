#include "septim/weather/Look.h"

#include "Sums.h"

namespace septim::weather
{
namespace
{
// The morning and the evening, longer than the sun needs. In a climate where all is 0 there is no morning, and an
// evening of one hour: then it is night the whole day.
struct Hours
{
    double morning, day, evening, night;
};
Hours HoursOf(const Climate& climate, const Settings& settings)
{
    static constexpr double LAST = 23.99; // Static, or MSVC without /permissive- does not see it in the lambda.
    const auto held = [](double hour) { return Held(hour, 0, LAST); };
    const double longer = settings.longerDay;
    return {held(climate.sunriseBegins - longer), held(climate.sunriseEnds), held(climate.sunsetBegins),
            held(climate.sunsetEnds + longer)};
}

float Between(double from, double to, double share) { return Short(from + (to - from) * share); }

// Up between the first two angles and down between the last two.
double MoonSeen(double angle, const MoonSettings& moon)
{
    return std::min(Ramp(angle, moon.inFrom, moon.inTo), 1 - Ramp(angle, moon.outFrom, moon.outTo));
}

void Direct(double x, double y, double z, float (&to)[3])
{
    const double length = std::sqrt(x * x + y * y + z * z);
    const bool good = std::isfinite(length) && length > 0;
    to[0] = good ? Short(x / length) : 0.0f;
    to[1] = good ? Short(y / length) : 0.0f;
    to[2] = good ? Short(z / length) : -1.0f;
}
} // namespace

std::array<float, TIMES> SharesOf(double hour, const Climate& climate, const Settings& settings) noexcept
{
    const Hours hours = HoursOf(climate, settings);
    const double h = HourOfDay(hour);
    std::array<float, TIMES> shares{};
    // From one time to the next, and in the middle to a third one.
    const auto over = [&](double from, double to, TimeOfDay first, TimeOfDay middle, TimeOfDay last)
    {
        const double way = 2 * (h - from) / (to - from);
        const float rest = Short(way < 1 ? way : way - 1);
        shares[way < 1 ? first : middle] = 1 - rest;
        shares[way < 1 ? middle : last] = rest;
    };
    if (h < hours.morning)
        shares[NIGHT] = 1;
    else if (h < hours.day)
        over(hours.morning, hours.day, NIGHT, SUNRISE, DAYTIME);
    else if (h < hours.evening)
        shares[DAYTIME] = 1;
    else if (h < hours.night)
        over(hours.evening, hours.night, DAYTIME, SUNSET, NIGHT);
    else
        shares[NIGHT] = 1;
    return shares;
}

float DayShare(double hour, const Climate& climate, const Settings& settings) noexcept
{
    const Hours hours = HoursOf(climate, settings);
    const double h = HourOfDay(hour);
    if (h < hours.day)
        return Short(Ramp(h, hours.morning, hours.day));
    return Short(1 - Ramp(h, hours.evening, hours.night));
}

float WaterOfDay(double hour, const Climate& climate) noexcept
{
    const double h = HourOfDay(hour);
    if (h < climate.sunriseEnds)
        return Short(Ramp(h, climate.sunriseBegins, climate.sunriseEnds));
    return Short(1 - Ramp(h, climate.sunsetBegins, climate.sunsetEnds));
}

Look LookOf(const Weather& weather, double hour, const Climate& climate, const Eye& ini,
            const Settings& settings) noexcept
{
    Look look;
    const std::array<float, TIMES> shares = SharesOf(hour, climate, settings);
    for (std::size_t i = 0; i < COLOURS; ++i)
        for (std::size_t c = 0; c < 3; ++c)
        {
            float all = 0;
            for (std::size_t t = 0; t < TIMES; ++t)
                all += shares[t] * OfByte(weather.colours[i][t][c]);
            look.colours[i][c] = Short(Share(all));
        }
    const float day = DayShare(hour, climate, settings);
    look.fogNear = Between(weather.fogNearByNight, weather.fogNearByDay, day);
    look.fogFar = Between(weather.fogFarByNight, weather.fogFarByDay, day);
    look.wind = OfByte(weather.wind);
    look.lowerCloudSpeed = OfByte(weather.lowerCloudSpeed);
    look.upperCloudSpeed = OfByte(weather.upperCloudSpeed);
    look.glare = OfByte(weather.glare);
    look.sunHarm = OfByte(weather.sunHarm);
    for (std::size_t i = 0; i < look.eye.size(); ++i)
    {
        const bool own = weather.eye[i] != 0 && std::isfinite(weather.eye[i]);
        look.eye[i] = Short(own ? weather.eye[i] : i == SKY_BRIGHTNESS ? settings.skyBrightness : ini[i]);
    }
    look.eye[GLOW_ROUNDS] = std::trunc(look.eye[GLOW_ROUNDS]);
    look.brightness = settings.brightLight ? look.eye[SKY_BRIGHTNESS] : 1;
    return look;
}

Look Mixed(const Look& from, const Look& to, float share) noexcept
{
    const double s = Share(share);
    Look look;
    for (std::size_t i = 0; i < COLOURS; ++i)
        for (std::size_t c = 0; c < 3; ++c)
            look.colours[i][c] = Between(from.colours[i][c], to.colours[i][c], s);
    for (float Look::*const one : {&Look::fogNear, &Look::fogFar, &Look::wind, &Look::lowerCloudSpeed,
                                   &Look::upperCloudSpeed, &Look::glare, &Look::sunHarm, &Look::brightness})
        look.*one = Between(from.*one, to.*one, s);
    for (std::size_t i = 0; i < look.eye.size(); ++i)
        look.eye[i] = Between(from.eye[i], to.eye[i], s);
    look.eye[GLOW_ROUNDS] = std::trunc(look.eye[GLOW_ROUNDS]);
    return look;
}

Look LookNow(const Sky& sky, const Almanac& almanac, const Eye& ini, const Settings& settings) noexcept
{
    const Climate usual;
    const Climate* const found = almanac.FindClimate(sky.climate);
    const Climate& climate = found != nullptr ? *found : usual;
    const Weather* const now = almanac.FindWeather(sky.now);
    const Weather* const before = almanac.FindWeather(sky.before);
    Look look;
    if (now != nullptr)
        look = LookOf(*now, sky.hour, climate, ini, settings);
    if (before != nullptr)
        look = Mixed(LookOf(*before, sky.hour, climate, ini, settings), look, sky.share);
    if (sky.where == Where::Room)
        look.wind = 0;
    return look;
}

Fog FogOfRoom(float fogNear, float fogFar, const Settings& settings) noexcept
{
    const float far = fogFar > 0 && fogFar <= settings.farthestFog ? fogFar : settings.farthestFog;
    const bool good = fogNear > 0 && fogNear <= far;
    return {Short(good ? fogNear : settings.roomFogBegins * static_cast<double>(far)), Short(far)};
}

Fog FogDrawnIn(const Fog& fog, float sight, const Settings& settings) noexcept
{
    if (!(sight > 0) || !(fog.fogFar > sight))
        return fog;
    const double near = Held(settings.nearestDrawn, 0, sight);
    const double share = Share((static_cast<double>(fog.fogFar) - sight) / (fog.fogFar - near));
    return {Between(fog.fogNear, near, share), sight};
}

UnderWater FogUnderWater(const float (&shallow)[3], const float (&deep)[3], float depth, const float (*sunlight)[3],
                         const Settings& settings) noexcept
{
    UnderWater under{};
    const double share = Ramp(depth, 0, settings.deepWater);
    for (std::size_t c = 0; c < 3; ++c)
        under.colour[c] =
            Short(Between(shallow[c], deep[c], share) * static_cast<double>(sunlight != nullptr ? (*sunlight)[c] : 1));
    under.sky = !(share > 0.5);
    return under;
}

SunNow SunAt(double hour, const Climate& climate, const Settings& settings) noexcept
{
    // Half of the fading lies before sunrise, and half of it after sunset.
    const double fades = Held(settings.sunFades, 0, 24);
    const double rises = Held(climate.sunriseBegins, 0, 24) - fades / 2;
    const double day = Held(Held(climate.sunsetEnds, 0, 24) + fades / 2 - rises, 0, 24);
    const double since = Round(HourOfDay(hour) - rises, 24);
    const bool up = since < day;
    const double way = up ? since / day : (since - day) / (24 - day); // Not both can be 0.
    const double across = Held(settings.sunAcross, -1e6, 1e6);
    const double x = across * (up ? 2 * way - 1 : 1 - 2 * way);

    SunNow sun{};
    sun.place[0] = Short(x);
    sun.place[1] = Short(settings.sunAside);
    sun.place[2] = Short(std::fabs(across) - std::fabs(x));
    sun.solid = up ? Short(std::min(Ramp(since, 0, fades), Ramp(day - since, 0, fades))) : 0.0f;
    Direct(-x, settings.sunAside, settings.sunDown, sun.light);
    return sun;
}

float GlareScale(float scale, bool hidden, float seconds, const Settings& settings) noexcept
{
    const double step = Held(static_cast<double>(settings.glareChanges) * seconds, 0, 1);
    const double after = Share(scale + (hidden ? -step : step));
    return hidden && after < settings.glareLeast ? 0 : Short(after);
}

MoonNow MoonAt(const Clock& clock, const Climate& climate, bool large, const Settings& settings) noexcept
{
    MoonNow moon;
    if (!(large ? climate.largeMoon : climate.smallMoon))
        return moon;
    const MoonSettings& own = large ? settings.largeMoon : settings.smallMoon;
    const double days = std::isfinite(clock.values.daysPassed) ? std::floor(clock.values.daysPassed) : 0;
    const double hours = (days - 1) * 24 + clock.Hour();
    const double angle = Round(90 + own.speed * 60 * hours, 360);
    moon.angle = Short(angle);
    moon.turned = Short(own.turned);
    moon.size = Short(own.size);
    moon.solid = Short(MoonSeen(angle, own));
    const double disc = MoonSeen(angle + Held(settings.discFadesEarlier, 0, 360), own);
    moon.disc = std::min(Short(disc), StarsAt(clock.Hour(), climate, settings));
    if (climate.daysPerPhase > 0)
        moon.phase = static_cast<int>(Round(days, 8.0 * climate.daysPerPhase) / climate.daysPerPhase);
    return moon;
}

float StarsAt(double hour, const Climate& climate, const Settings& settings) noexcept
{
    return SharesOf(hour, climate, settings)[NIGHT];
}

double CloudsMoved(double moved, float wind, float speed, double seconds, const Settings& settings) noexcept
{
    const double way = static_cast<double>(wind) * speed * settings.cloudSpeed * seconds;
    return Round((std::isfinite(moved) ? moved : 0) + (std::isfinite(way) ? way : 0), 1);
}
} // namespace septim::weather
