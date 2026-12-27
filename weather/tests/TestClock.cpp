#include "Made.h"

namespace
{
ClockValues At(float day, float month, float hour, float days = 1, float year = 433)
{
    ClockValues values;
    values.day = day;
    values.month = month;
    values.hour = hour;
    values.daysPassed = days;
    values.year = year;
    return values;
}
} // namespace

TEST_CASE("clock: the examples of the page")
{
    Clock clock(At(27, 7, 23.5f));
    clock.Go(120);
    CHECK(clock.values.day == 28 && clock.values.daysPassed == 2 && clock.values.month == 7);
    CHECK_LIKE(clock.values.hour, 0.5);
    clock = Clock(At(31, 7, 23.5f));
    clock.Go(120);
    CHECK(clock.values.day == 1 && clock.values.month == 8 && clock.values.year == 433);
    clock = Clock(At(31, 11, 23.5f));
    clock.Go(120);
    CHECK(clock.values.day == 1 && clock.values.month == 0 && clock.values.year == 434);

    clock = Clock(At(1, 1, 10));
    clock.Travel(3.7);
    CHECK_EQ(clock.values.hour, 13.0f); // Fault that stays.
    clock = Clock(At(1, 1, 10));
    clock.Travel(0.7);
    CHECK_LIKE(clock.values.hour, 10.7);
    clock = Clock(At(1, 1, 10));
    CHECK_EQ(DaysInPrison(250, GAME), 2);
    for (int i = 0; i < 24 * DaysInPrison(250, GAME); ++i)
        clock.PassHour();
    CHECK(clock.values.hour == 10 && clock.values.daysPassed == 3 && clock.values.day == 3);
}

TEST_CASE("clock: at exactly 24 the day is not over yet")
{
    Clock clock(At(5, 3, 23));
    clock.PassHour();
    CHECK(clock.values.hour == 24 && clock.values.day == 5 && clock.values.daysPassed == 1);
    clock.Go(1);
    CHECK(clock.values.day == 6 && clock.values.daysPassed == 2);
    CHECK_LIKE(clock.values.hour, 30.0 / 3600);
}

TEST_CASE("clock: months, seasons, days of the week")
{
    const int lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const Season seasons[] = {Season::Winter, Season::Winter, Season::Spring, Season::Spring,
                              Season::Spring, Season::Summer, Season::Summer, Season::Summer,
                              Season::Autumn, Season::Autumn, Season::Autumn, Season::Winter};
    for (int month = 0; month < 12; ++month)
    {
        const auto m = static_cast<float>(month);
        CHECK_EQ(DaysOfMonth(m), lengths[month]);
        CHECK(SeasonOf(At(1, m, 0)) == seasons[month]);
        // The last day is still in the month, the next one is not.
        Clock clock(At(static_cast<float>(lengths[month] - 1), m, 23.9f));
        clock.PassHour();
        CHECK(clock.values.month == m);
        clock.Travel(24);
        CHECK(clock.values.day == 1 && clock.values.month == static_cast<float>((month + 1) % 12));
    }
    CHECK_EQ(DayOfWeek(At(1, 1, 0, 6.9f)), 6);
    CHECK_EQ(DayOfWeek(At(1, 1, 0, 7)), 0);
    // One month in one step, when a script made up a day.
    Clock clock(At(70, 0, 1));
    clock.Go(1);
    CHECK(clock.values.day == 39 && clock.values.month == 1);
    clock.Go(1);
    CHECK(clock.values.day == 11 && clock.values.month == 2);
}

TEST_CASE("clock: a script writes")
{
    Clock clock(At(5, 3, 20));
    clock.Go(1);
    clock.values.hour = 8; // Back, and the day stays.
    CHECK_EQ(clock.Hour(), 8.0);
    clock.Go(120);
    CHECK_LIKE(clock.values.hour, 9);
    CHECK(clock.values.day == 5 && clock.values.daysPassed == 1);
    clock.values.speed = 60;
    clock.Go(60);
    CHECK_LIKE(clock.Hour(), 10);
    clock.values.day = 9;
    clock.values.hour = 23.9f;
    clock.PassHour();
    CHECK_EQ(clock.values.day, 10.0f);
    CHECK_LIKE(DaysAndHours(clock), 2 + 0.9 / 24);
    // What is no number is passed over.
    clock.values.hour = NAN;
    clock.Go(60);
    CHECK_LIKE(clock.values.hour, 1.9);
}

TEST_CASE("clock: a year is as long at every speed, and an hour with any number of pictures")
{
    for (const float speed : {30.0f, 10000.0f})
    {
        Clock clock(At(1, 0, 12, 1));
        clock.values.speed = speed;
        const auto pictures = static_cast<long>(365.0 * 24 * 3600 / static_cast<double>(speed) * 20 + 0.5);
        for (long i = 0; i < pictures; ++i)
            clock.Go(0.05);
        CHECK(clock.values.daysPassed == 366 && clock.values.year == 434);
        CHECK(clock.values.month == 0 && clock.values.day == 1);
        CHECK_NEAR(clock.Hour(), 12, 0.001);
    }
    // Near 24 the short number is at its worst.
    Clock slow(At(1, 0, 22)), fast(At(1, 0, 22));
    for (int i = 0; i < 200 * 200; ++i)
        fast.Go(0.005);
    for (int i = 0; i < 200 * 20; ++i)
        slow.Go(0.05);
    CHECK_NEAR(slow.Hour(), fast.Hour(), 0.001);
    CHECK_NEAR(fast.values.hour, 22 + 200 * 30 / 3600.0, 0.001);
}

TEST_CASE("clock: waiting, prison and journeys")
{
    CHECK_EQ(SecondsOfAnHour(30), 120.0);
    CHECK_EQ(SecondsOfAnHour(0), 3600.0); // The game divides by zero.
    CHECK_EQ(SecondsOfAnHour(-5), 3600.0);
    Clock still(At(1, 0, 10));
    still.values.speed = 0;
    still.Go(1000);
    CHECK_EQ(still.values.hour, 10.0f);
    still.PassHour();
    CHECK_EQ(still.values.hour, 11.0f);

    CHECK(DaysInPrison(0, GAME) == 1 && DaysInPrison(199, GAME) == 1 && DaysInPrison(200, GAME) == 2);
    CHECK_LIKE(HoursOfJourney(360000, 200, 30, false), 15);
    CHECK_LIKE(HoursOfJourney(360000, 200, 30, true), 7.5);
    CHECK(HoursOfJourney(100, 0, 30, false) == 0 && HoursOfJourney(100, 200, 0, false) == 0);
    Clock clock(At(1, 0, 10));
    clock.Travel(1); // From one hour on they are whole.
    CHECK_EQ(clock.values.hour, 11.0f);
    clock.Travel(0.999);
    CHECK_LIKE(clock.values.hour, 11.999);
    clock = Clock(At(1, 0, 10));
    clock.Travel(24 * 60 + 5.5);
    CHECK(clock.values.daysPassed == 61 && clock.values.month == 2 && clock.values.day == 2);
    CHECK_EQ(clock.values.hour, 15.0f);
}
