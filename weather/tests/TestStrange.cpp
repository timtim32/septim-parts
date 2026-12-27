// Strange numbers, and the settings.
#include "Made.h"

#include <limits>
#include <map>

TEST_CASE("weather: the settings by name")
{
    std::size_t count = 0;
    const Setting* const all = AllSettings(count);
    CHECK_EQ(count, 19u);
    for (std::size_t i = 0; i < count; ++i)
    {
        Settings settings;
        CHECK(Set(settings, all[i].name, 7.5f));
        CHECK_EQ(all[i].of(settings), all[i].whole ? 7.0f : 7.5f);
        // Nothing else changes.
        for (std::size_t k = 0; k < count; ++k)
            if (Settings game; k != i)
                CHECK_EQ(all[k].of(settings), all[k].of(game));
    }
    Settings settings;
    CHECK(Set(settings, "FWEATHERTRANSMIN", 0.5f) && settings.shortestChange == 0.5f);
    CHECK(!Set(settings, "fNoSuchName", 1) && !Set(settings, "fWeatherTransMin", NAN));
    CHECK_EQ(settings.shortestChange, 0.5f);
}

namespace
{
bool Finite(const Look& look)
{
    bool good = std::isfinite(look.fogNear) && std::isfinite(look.fogFar) && std::isfinite(look.wind) &&
                std::isfinite(look.glare) && std::isfinite(look.brightness) && std::isfinite(look.sunHarm);
    for (const auto& colour : look.colours)
        for (const float one : colour)
            good = good && one >= 0 && one <= 1;
    for (const float one : look.eye)
        good = good && std::isfinite(one);
    return good;
}
bool Finite(const SunNow& sun)
{
    bool good = sun.solid >= 0 && sun.solid <= 1;
    for (std::size_t i = 0; i < 3; ++i)
        good = good && std::isfinite(sun.place[i]) && std::isfinite(sun.light[i]);
    return good;
}
bool Finite(const MoonNow& moon)
{
    return moon.angle >= 0 && moon.angle < 360.001f && moon.solid >= 0 && moon.solid <= 1 && moon.disc >= 0 &&
           moon.disc <= 1 && moon.phase >= 0 && moon.phase < 8 && std::isfinite(moon.size + moon.turned);
}
} // namespace

TEST_CASE("weather: strange numbers give finite ones, and an end")
{
    constexpr float NONE = std::numeric_limits<float>::quiet_NaN(), ENDLESS = std::numeric_limits<float>::infinity(),
                    MOST = std::numeric_limits<float>::max();
    const float strange[] = {0,   -0.0f, 1,    -1,     0.5f, 5.99f, 12,   23.99f,  24,      24.5f,
                             255, -1e9f, 1e9f, 1e-30f, MOST, -MOST, NONE, ENDLESS, -ENDLESS};
    const Dice dice = Even(11);
    const auto any = [&] { return strange[dice() % (sizeof(strange) / sizeof(strange[0]))]; };
    const auto maybe = [&](float& value)
    {
        if (dice() % 4 == 0)
            value = any();
    };
    std::map<std::size_t, int> wrong; // Which one, and how often.
    for (int round = 0; round < 20000; ++round)
    {
        Settings settings;
        std::size_t count = 0;
        const Setting* const all = AllSettings(count);
        for (std::size_t i = 0; i < count; ++i)
            maybe(all[i].of(settings));
        for (float* const one :
             {&settings.shortestWait, &settings.longerWait, &settings.farthestFog, &settings.roomFogBegins,
              &settings.flashOnClouds, &settings.thunderEvery, &settings.discFadesEarlier, &settings.largeMoon.inFrom,
              &settings.largeMoon.outTo, &settings.largeMoon.size, &settings.skyBrightness})
            maybe(*one);
        if (dice() % 4 == 0)
            settings.largeMoon.speed = any();

        Almanac almanac = Make();
        for (Climate& climate : almanac.climates)
            for (float* const one :
                 {&climate.sunriseBegins, &climate.sunriseEnds, &climate.sunsetBegins, &climate.sunsetEnds})
                maybe(*one);
        almanac.climates[1].daysPerPhase = static_cast<std::uint8_t>(dice());
        almanac.climates[1].weathers[0].chance = static_cast<std::int32_t>(dice());
        almanac.climates[1].weathers.push_back({STORM, 0x7FFFFFFF});
        for (Weather& weather : almanac.weathers)
        {
            for (float* const one :
                 {&weather.fogNearByDay, &weather.fogFarByNight, &weather.eye[3], &weather.eye[SKY_BRIGHTNESS]})
                maybe(*one);
            weather.change = weather.rainEnds = weather.thunderRare = static_cast<std::uint8_t>(dice() % 3 * 127);
        }
        almanac.regions[0].outlines[0][1] = {any(), any()};

        ClockValues values;
        for (float* const one :
             {&values.year, &values.month, &values.day, &values.hour, &values.daysPassed, &values.speed})
            maybe(*one);
        Clock clock(values);
        Sky sky;
        Thunder thunder;
        const Climate& climate = almanac.climates[1];
        for (int step = 0; step < 6; ++step)
        {
            maybe(clock.values.hour);
            maybe(clock.values.speed);
            clock.Go(any());
            clock.Travel(step == 3 ? any() : 0);
            GoTo(sky, static_cast<Where>(dice() % 4), dice() % 2 == 0 ? WILD_CLIMATE : LAND_CLIMATE,
                 RegionAt(almanac, {TOWN, COAST}, WORLD, any(), any()), settings);
            Update(sky, clock.Hour(), almanac, dice, settings, dice() % 5 == 0);
            if (dice() % 3 == 0)
                SetWeather(sky, SNOWY, dice() % 2 == 0);
            if (dice() % 5 == 0)
                ForceWeather(sky, STORM, dice() % 2 == 0);
            Look look = LookNow(sky, almanac, NO_INI, settings);
            const std::vector<Stroke> strokes = Go(thunder, sky, almanac, any(), {}, dice, settings);
            LightUp(look, thunder, settings);
            const Answers answers = Ask(sky, almanac);
            const Fog fog = FogOfRoom(any(), any(), settings), drawn = FogDrawnIn(fog, any(), settings);
            const float shallow[3] = {1, 1, 1};
            const UnderWater water =
                FogUnderWater(shallow, look.colours[FOG], any(), &look.colours[SUNLIGHT], settings);
            const double moved = CloudsMoved(any(), any(), any(), any(), settings);
            const bool good[] = {Finite(look),
                                 std::isfinite(clock.Hour()),
                                 sky.now != 0,
                                 sky.share >= 0,
                                 sky.share <= 1,
                                 sky.hour >= 0,
                                 sky.hour <= 24,
                                 Finite(SunAt(any(), climate, settings)),
                                 Finite(MoonAt(clock, climate, true, settings)),
                                 Finite(MoonAt(clock, climate, false, settings)),
                                 answers.wind >= 0,
                                 answers.wind <= 1,
                                 thunder.flash >= 0,
                                 thunder.flash <= 1,
                                 strokes.size() <= 2,
                                 std::isfinite(fog.fogNear) && std::isfinite(fog.fogFar),
                                 std::isfinite(drawn.fogNear),
                                 std::isfinite(water.colour[0]),
                                 std::isfinite(WaterOfDay(any(), climate)),
                                 moved >= 0,
                                 moved < 1,
                                 std::isfinite(DaysAndHours(clock)),
                                 DayOfWeek(clock.values) >= 0,
                                 DayOfWeek(clock.values) < 7,
                                 static_cast<int>(SeasonOf(clock.values)) >= 0,
                                 std::isfinite(GlareScale(any(), true, any(), settings)),
                                 std::isfinite(SunHarm(any(), any(), climate, any(), Where::Outside, false, settings)),
                                 std::isfinite(SecondsOfAnHour(any())),
                                 DaysInPrison(any(), settings) >= 1,
                                 std::isfinite(HoursOfJourney(any(), any(), any(), true))};
            for (std::size_t i = 0; i < sizeof(good); ++i)
                if (!good[i])
                    ++wrong[i];
        }
    }
    for (const auto& [which, times] : wrong)
        CHECK_EQ(which, 1000u + static_cast<std::size_t>(times));
    CHECK(wrong.empty());
}

TEST_CASE("weather: with nothing at all")
{
    const Almanac none;
    Sky sky;
    Update(sky, 12, none, {}, GAME);
    CHECK_EQ(sky.now, GAME.usualWeather);
    Thunder thunder;
    CHECK(Go(thunder, sky, none, 1, {}, {}, GAME).empty() && SoundsNow(sky, none, false).empty());
    CHECK(!Ask(sky, none).raining);
    CHECK_EQ(LookNow(sky, none, NO_INI, GAME).fogFar, 0.0f);
}
