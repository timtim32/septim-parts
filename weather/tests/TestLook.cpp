#include "Made.h"

namespace
{
// The hours of the usual climate: 6 to 10, 16 to 20.
const Climate USUAL = []
{
    Climate one;
    one.largeMoon = one.smallMoon = true;
    return one;
}();
Climate Hours(float a, float b, float c, float d)
{
    Climate one = USUAL;
    one.sunriseBegins = a;
    one.sunriseEnds = b;
    one.sunsetBegins = c;
    one.sunsetEnds = d;
    return one;
}
Clock At(float days, float hour)
{
    ClockValues values;
    values.daysPassed = days;
    values.hour = hour;
    return Clock(values);
}
} // namespace

// The last five are hours that were measured in the game. [measured]
TEST_CASE("look: the shares of the four times")
{
    const struct
    {
        double hour;
        float sunrise, day, sunset, night;
    } table[] = {
        {0, 0, 0, 0, 1},         {4.99, 0, 0, 0, 1},     {5, 0, 0, 0, 1},       {5.5, 0.2f, 0, 0, 0.8f},
        {6.5, 0.6f, 0, 0, 0.4f}, {7.5, 1, 0, 0, 0},      {8, 0.8f, 0.2f, 0, 0}, {9.5, 0.2f, 0.8f, 0, 0},
        {10, 0, 1, 0, 0},        {13, 0, 1, 0, 0},       {16, 0, 1, 0, 0},      {18, 0, 0.2f, 0.8f, 0},
        {18.5, 0, 0, 1, 0},      {19, 0, 0, 0.8f, 0.2f}, {21, 0, 0, 0, 1},      {24, 0, 0, 0, 1},
        {6, 0.4f, 0, 0, 0.6f},   {7, 0.8f, 0, 0, 0.2f},  {9, 0.4f, 0.6f, 0, 0}, {17, 0, 0.6f, 0.4f, 0},
        {20, 0, 0, 0.4f, 0.6f},
    };
    for (const auto& row : table)
    {
        const std::array<float, TIMES> shares = SharesOf(row.hour, USUAL, GAME);
        CHECK_LIKE(shares[SUNRISE], row.sunrise);
        CHECK_LIKE(shares[DAYTIME], row.day);
        CHECK_LIKE(shares[SUNSET], row.sunset);
        CHECK_LIKE(shares[NIGHT], row.night);
    }
}

TEST_CASE("look: climates that need care")
{
    // All hours at 0: night the whole day, apart from the first hour.
    const Climate none = Hours(0, 0, 0, 0);
    CHECK_LIKE(SharesOf(0, none, GAME)[DAYTIME], 1);
    CHECK_LIKE(SharesOf(0.5, none, GAME)[SUNSET], 1);
    for (const double hour : {1.0, 12.0, 23.99})
        CHECK_LIKE(SharesOf(hour, none, GAME)[NIGHT], 1);
    // Not below 0, and not above 23.99.
    const Climate wide = Hours(0.5f, 2, 20, 23.5f);
    CHECK_LIKE(SharesOf(0, wide, GAME)[NIGHT], 1);
    CHECK_LIKE(SharesOf(1, wide, GAME)[SUNRISE], 1);
    CHECK_LIKE(SharesOf((20 + 23.99) / 2, wide, GAME)[SUNSET], 1);
    // At every hour of any climate they are together 1.
    for (const Climate& climate : {USUAL, none, wide, Hours(12, 6, 3, 1), Hours(NAN, 5, 1e30f, -3)})
        for (double hour = 0; hour <= 24; hour += 0.01)
        {
            const std::array<float, TIMES> shares = SharesOf(hour, climate, GAME);
            const float all = shares[0] + shares[1] + shares[2] + shares[3];
            if (!Near(all, 1, 1e-5) || *std::min_element(shares.begin(), shares.end()) < 0)
                CHECK_EQ(hour, -1.0);
        }
}

TEST_CASE("look: colours and fog by the hour")
{
    const Weather one = MakeWeather(CLEAR, PLEASANT);
    const auto red = [&](double hour) { return LookOf(one, hour, USUAL, NO_INI, GAME).colours[HIGH][0] * 255; };
    CHECK_NEAR(red(3), 50, 0.01);
    CHECK_NEAR(red(5.5), 40, 0.01);
    CHECK_NEAR(red(8), 20, 0.01);
    CHECK_NEAR(red(12), 100, 0.01);
    CHECK_NEAR(red(18), 180, 0.01);
    CHECK_NEAR(red(19), 170, 0.01);
    CHECK_LIKE(LookOf(one, 19, USUAL, NO_INI, GAME).colours[UPPER_CLOUDS][1], 0.2);
    // The fog goes straight from night to day over the whole morning, and back over the whole evening.
    const struct
    {
        double hour, share;
    } table[] = {{3, 0},  {5, 0},  {5.5, 0.1}, {6.5, 0.3}, {8, 0.6}, {10, 1},
                 {12, 1}, {16, 1}, {18, 0.6},  {19, 0.4},  {21, 0},  {22, 0}};
    for (const auto& row : table)
    {
        CHECK_LIKE(DayShare(row.hour, USUAL, GAME), row.share);
        const Look look = LookOf(one, row.hour, USUAL, NO_INI, GAME);
        CHECK_NEAR(look.fogNear, 100 * row.share, 0.01);
        CHECK_NEAR(look.fogFar, 500 + 500 * row.share, 0.01);
    }
}

TEST_CASE("look: water that is another one at night")
{
    const double table[][2] = {{0, 0},  {5.5, 0}, {6, 0},     {7, 0.25}, {8, 0.5}, {10, 1},
                               {13, 1}, {16, 1},  {17, 0.75}, {18, 0.5}, {20, 0},  {21, 0}};
    for (const auto& row : table)
        CHECK_LIKE(WaterOfDay(row[0], USUAL), row[1]);
}

TEST_CASE("look: the brightness of the sky")
{
    Almanac all = Make();
    all.weathers[0].eye[SKY_BRIGHTNESS] = 1;
    all.weathers[0].eye[GLOW_ROUNDS] = 3;
    Eye ini{};
    ini[SKY_BRIGHTNESS] = 9; // Not asked for.
    ini[GLOW_ROUNDS] = 5;
    Sky sky;
    sky.where = Where::Outside;
    sky.hour = 12;
    sky.now = CLEAR;
    CHECK_LIKE(LookNow(sky, all, ini, GAME).brightness, 1);
    sky.now = RAINY; // It says 0.
    CHECK_LIKE(LookNow(sky, all, ini, GAME).brightness, 1.1);
    CHECK_LIKE(LookNow(sky, all, ini, GAME).eye[SKY_BRIGHTNESS], 1.1);
    sky.before = CLEAR;
    sky.share = 0.25f;
    CHECK_LIKE(LookNow(sky, all, ini, GAME).brightness, 1.025);    // Evenly for all.
    CHECK_EQ(LookNow(sky, all, ini, GAME).eye[GLOW_ROUNDS], 3.0f); // 3.5: a whole number, cut.
    Settings plain;
    plain.brightLight = false;
    CHECK_LIKE(LookNow(sky, all, ini, plain).brightness, 1);
    sky.now = sky.before = 0;
    CHECK_LIKE(LookNow(sky, all, ini, GAME).brightness, 1);
}

TEST_CASE("look: a change goes evenly")
{
    Almanac all = Make();
    all.weathers[2].fogNearByDay = -300;
    all.weathers[0].glare = 255;
    all.weathers[0].eye[EYE_SUN] = 2;
    Eye ini{};
    ini[EYE_SUN] = 1;
    Sky sky;
    sky.now = RAINY;
    sky.before = CLEAR;
    sky.share = 0.25f;
    sky.hour = 12;
    sky.where = Where::Outside;
    const Look look = LookNow(sky, all, ini, GAME);
    CHECK_LIKE(look.fogNear, 0);
    CHECK_LIKE(look.wind, 0.4);
    CHECK_LIKE(look.glare, 0.75);
    CHECK_LIKE(look.eye[EYE_SUN], 1.75); // 0 is what the ini file has.
    sky.where = Where::Room;
    CHECK_EQ(LookNow(sky, all, ini, GAME).wind, 0.0f);
    sky.before = 0;
    CHECK_LIKE(LookNow(sky, all, ini, GAME).fogNear, -300);
    sky.now = 0x999;
    CHECK_EQ(LookNow(sky, all, ini, GAME).fogFar, 0.0f);
}

TEST_CASE("look: fog in rooms and under water")
{
    CHECK(HasFog(-5, 10) && !HasFog(10, 10) && !HasFog(10, 5));
    const auto room = [](float from, float to, float begin, float end)
    {
        const Fog fog = FogOfRoom(from, to, GAME);
        CHECK_NEAR(fog.fogNear, begin, 0.01);
        CHECK_NEAR(fog.fogFar, end, 0.01);
    };
    room(10, 2000, 10, 2000);
    room(0, 2000, 340, 2000);
    room(3000, 2000, 340, 2000);
    room(2000, 2000, 2000, 2000);
    room(-1, 0, 0.17f * 163840, 163840);
    room(5, 163840, 5, 163840);
    room(5, 163841, 5, 163840);
    // Clear weather at noon with a view of 20,000: a share of 0.882.
    const Fog drawn = FogDrawnIn({4096, 170000}, 20000, GAME);
    CHECK_NEAR(drawn.fogNear, 490.49, 0.05);
    CHECK_EQ(drawn.fogFar, 20000.0f);
    CHECK_NEAR(FogDrawnIn({-750, 10000}, 5005, GAME).fogNear, -370, 0.01); // Half of the way to 10.
    CHECK_NEAR(FogDrawnIn({100, 1000}, 5, GAME).fogNear, 5, 0.01);
    CHECK_EQ(FogDrawnIn({100, 400}, 500, GAME).fogFar, 400.0f);
    CHECK_EQ(FogDrawnIn({100, 400}, 500, GAME).fogNear, 100.0f);

    const float shallow[3] = {1, 0.5f, 0}, deep[3] = {0, 0, 1}, sun[3] = {0.5f, 1, 1};
    const UnderWater inside = FogUnderWater(shallow, deep, 250, nullptr, GAME);
    CHECK_LIKE(inside.colour[0], 0.75);
    CHECK_LIKE(inside.colour[2], 0.25);
    CHECK_LIKE(FogUnderWater(shallow, deep, 250, &sun, GAME).colour[0], 0.375);
    CHECK(FogUnderWater(shallow, deep, 500, nullptr, GAME).sky);
    CHECK(!FogUnderWater(shallow, deep, 501, nullptr, GAME).sky);
    CHECK_LIKE(FogUnderWater(shallow, deep, 5000, nullptr, GAME).colour[2], 1);
}

TEST_CASE("look: the sun")
{
    const struct
    {
        double hour, x, height, seen;
    } table[] = {{6.5, 359, 41, 1}, {8, 276, 124, 1},   {12, 55, 345, 1},
                 {13, 0, 400, 1},   {18, -276, 124, 1}, {19, -331, 69, 1}};
    for (const auto& row : table)
    {
        const SunNow sun = SunAt(row.hour, USUAL, GAME);
        CHECK_NEAR(sun.place[0], row.x, 0.5);
        CHECK_EQ(sun.place[1], 25.0f);
        CHECK_NEAR(sun.place[2], row.height, 0.5);
        CHECK_LIKE(sun.solid, row.seen);
    }
    CHECK_LIKE(SunAt(5.75, USUAL, GAME).solid, 0);
    CHECK_LIKE(SunAt(6, USUAL, GAME).solid, 0.5);
    CHECK_LIKE(SunAt(6.25, USUAL, GAME).solid, 1);
    CHECK_LIKE(SunAt(19.75, USUAL, GAME).solid, 1);
    CHECK_LIKE(SunAt(20, USUAL, GAME).solid, 0.5);
    CHECK_LIKE(SunAt(20.25, USUAL, GAME).solid, 0);
    CHECK_EQ(SunAt(3, USUAL, GAME).solid, 0.0f);

    // Its light: at most 0.97 straight down, and 14 degrees above the ground at sunrise.
    const SunNow noon = SunAt(13, USUAL, GAME), dawn = SunAt(5.75, USUAL, GAME);
    CHECK_NEAR(noon.light[2], -0.970, 0.0005);
    CHECK_LIKE(noon.light[1], 0.2425);
    CHECK_NEAR(std::asin(-dawn.light[2]) * 180 / 3.14159265, 14.0, 0.05);
    CHECK_LIKE(dawn.light[0], -0.9684); // From the east.
    // At night it runs back: that stays in the old look.
    const SunNow evening = SunAt(20.3, USUAL, GAME), middle = SunAt(1, USUAL, GAME), end = SunAt(5.7, USUAL, GAME);
    CHECK(evening.place[0] < -395 && end.place[0] > 395);
    CHECK_NEAR(middle.place[0], 0, 0.01);
    CHECK_LIKE(middle.solid, 0);
    CHECK_LIKE(middle.light[2], noon.light[2]);

    CHECK_LIKE(GlareScale(1, true, 0.05f, GAME), 0.7);
    CHECK_LIKE(GlareScale(0.3f, true, 0.02f, GAME), 0.18);
    CHECK_EQ(GlareScale(0.3f, true, 0.03f, GAME), 0.0f); // 0.12 is too small to draw.
    CHECK_EQ(GlareScale(0, true, 0, GAME), 0.0f);
    CHECK_LIKE(GlareScale(0, false, 0.01f, GAME), 0.06); // It grows again from 0.
    CHECK_LIKE(Mixed({}, {}, 5).fogFar, 0);
    CHECK_LIKE(GlareScale(0.4f, false, 0.05f, GAME), 0.7);
    CHECK_LIKE(GlareScale(0.9f, false, 1, GAME), 1);
}

TEST_CASE("look: the moons")
{
    const struct
    {
        float days, hour;
        int phase;
        double large, largeSeen, small, smallSeen;
    } table[] = {
        {1, 1, 0, 105, 1, 108, 0.467}, {1, 23, 0, 75, 1, 144, 0},    {2, 0, 0, 90, 1, 162, 0},
        {4, 0, 1, 90, 1, 306, 0},      {5, 3, 1, 135, 0, 72, 0.467},
    };
    for (const auto& row : table)
    {
        const MoonNow large = MoonAt(At(row.days, row.hour), USUAL, true, GAME);
        const MoonNow small = MoonAt(At(row.days, row.hour), USUAL, false, GAME);
        CHECK(large.phase == row.phase && small.phase == row.phase);
        CHECK_NEAR(large.angle, row.large, 0.01);
        CHECK_NEAR(small.angle, row.small, 0.01);
        CHECK_LIKE(large.solid, row.largeSeen);
        CHECK_LIKE(small.solid, row.smallSeen);
    }
    CHECK(MoonAt(At(1, 0), USUAL, true, GAME).size == 100 && MoonAt(At(1, 0), USUAL, false, GAME).turned == 50);
    // Repaired: the large one fades, from 22 to 23 hours and from 1 to 2.
    CHECK_LIKE(MoonAt(At(1, 22), USUAL, true, GAME).solid, 0);
    CHECK_LIKE(MoonAt(At(1, 22.5f), USUAL, true, GAME).solid, 0.5);
    CHECK_LIKE(MoonAt(At(2, 1.5f), USUAL, true, GAME).solid, 0.5);
    CHECK_LIKE(MoonAt(At(2, 2), USUAL, true, GAME).solid, 0);
    // The small one is at the same place again after 5 days, however the time went.
    Clock walked = At(1, 0), jumped = At(1, 0);
    for (int i = 0; i < 24 * 5; ++i)
        walked.PassHour();
    jumped.Travel(24 * 5);
    CHECK_NEAR(MoonAt(walked, USUAL, false, GAME).angle, 90, 0.01);
    CHECK_NEAR(MoonAt(jumped, USUAL, false, GAME).angle, 90, 0.01);

    // Whole days count, and the hour stands beside them.
    CHECK_NEAR(MoonAt(At(4.75f, 0), USUAL, false, GAME).angle, 306, 0.01);

    // All phases: 24 days.
    for (int day = 0; day < 48; ++day)
        CHECK_EQ(MoonAt(At(static_cast<float>(day), 0), USUAL, true, GAME).phase, day / 3 % 8);
    // The picture waits until nobody sees it.
    MoonNow moon = MoonAt(At(6, 0), USUAL, true, GAME);
    CHECK(moon.phase == 2 && PhaseShown(1, moon, false) == 1 && PhaseShown(1, moon, true) == 2);
    moon.solid = 0;
    CHECK_EQ(PhaseShown(1, moon, false), 2);
    // Without a moon, and without days.
    Climate none;
    CHECK_EQ(MoonAt(At(1, 0), none, true, GAME).size, 0.0f);
    none.smallMoon = true;
    none.daysPerPhase = 0;
    CHECK(MoonAt(At(9, 0), none, true, GAME).size == 0 && MoonAt(At(9, 0), none, false, GAME).phase == 0);
}

TEST_CASE("look: the disc behind a moon")
{
    // It goes 4 degrees earlier, and is never stronger than the stars.
    const MoonNow rising = MoonAt(At(1, 22.5f), USUAL, true, GAME);
    CHECK_LIKE(rising.solid, 0.5);
    CHECK_LIKE(rising.disc, 0.5 + 4 / 15.0);
    CHECK_LIKE(MoonAt(At(2, 0), USUAL, true, GAME).disc, 1);
    Climate light = USUAL; // The moon is up while it gets dark.
    light.sunsetBegins = 20;
    light.sunsetEnds = 23;
    CHECK_LIKE(MoonAt(At(1, 22.5f), light, true, GAME).disc, StarsAt(22.5, light, GAME));
    CHECK_LIKE(StarsAt(22.5, light, GAME), 0.253);
    light.sunsetBegins = 23; // And by day there is none.
    CHECK(MoonAt(At(1, 22.5f), light, true, GAME).solid > 0.4f && MoonAt(At(1, 22.5f), light, true, GAME).disc == 0);
    // With the moon down there is none, and at the end it is gone before the moon.
    CHECK_LIKE(MoonAt(At(1, 3), USUAL, true, GAME).disc, 0);
    const MoonNow going = MoonAt(At(2, 1.9f), USUAL, true, GAME);
    CHECK_LIKE(going.solid, 0.1);
    CHECK_LIKE(going.disc, 0);
}

TEST_CASE("look: stars and clouds")
{
    const double table[][2] = {{3, 1},  {5, 1},    {5.5, 0.8}, {6.5, 0.4}, {7.5, 0},
                               {12, 0}, {18.5, 0}, {19, 0.2},  {21, 1}};
    for (const auto& row : table)
        CHECK_LIKE(StarsAt(row[0], USUAL, GAME), row[1]);
    CHECK_LIKE(CloudsMoved(0.5, 0.5f, 0.4f, 10, GAME), 0.7);
    CHECK_LIKE(CloudsMoved(0.9, 0.5f, 0.4f, 10, GAME), 0.1); // The picture repeats.
    CHECK_LIKE(CloudsMoved(0.5, 0, 1, 10, GAME), 0.5);
}
