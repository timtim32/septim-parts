// The clock of the game: six numbers that anybody may write at any moment, and a finer hour beside them.
//
//     Clock clock(valuesOfTheGlobalNumbers);
//     clock.Go(secondsOfThisPicture);   // Not while a menu stops the world.
//     clock.values.hour = 14;           // A script. The clock goes on from there.
//     sky hour = clock.Hour();
#ifndef SEPTIM_WEATHER_CLOCK_H
#define SEPTIM_WEATHER_CLOCK_H

#include "septim/weather/Settings.h"

namespace septim::weather
{
// The global numbers of the game, 35 to 3A. As they are here when one is missing.
struct ClockValues
{
    float year = 427;
    float month = 7; // From 0.
    float day = 17;  // From 1.
    float hour = 12; // 0 to 24, with its fraction.
    float daysPassed = 1;
    float speed = 30; // How many times as fast as real time.
};
enum ClockNumber : Id
{
    YEAR = 0x35,
    MONTH,
    DAY,
    HOUR,
    DAYS_PASSED,
    SPEED
};

enum class Season
{
    Winter,
    Spring,
    Summer,
    Autumn
};

class Clock
{
public:
    explicit Clock(const ClockValues& begin = {}) noexcept;

    ClockValues values; // For all to read and to write.

    // Play goes on. With a speed of 0, below 0 or that is no number it stands still.
    void Go(double seconds) noexcept;
    // One hour of waiting, sleeping or prison, whatever the speed is. Work out the sky after each.
    void PassHour() noexcept { Pass(1); }
    // Arriving from a journey of so many hours. From one hour on only the whole ones count: a fault of the game that
    // stays. No longer than ten years.
    void Travel(double hours) noexcept;

    // The hour in finer steps than the global number has: that is a short number, and at 200 pictures a second near 24
    // the steps are too small for it. A value that is no number is passed over.
    double Hour() const noexcept;

private:
    void Pass(double hours) noexcept;
    double finer;
    float put; // What stands in `values.hour` when nobody else wrote there.
};

int DaysOfMonth(float month) noexcept;
int DayOfWeek(const ClockValues& values) noexcept; // 0 to 6.
Season SeasonOf(const ClockValues& values) noexcept;
// Days with their fraction, as the head of a save has them.
double DaysAndHours(const Clock& clock) noexcept;

// How many seconds of play one hour is, for all that counts in seconds while the player waits. Where the speed is 0 the
// game divides by zero; here such an hour has 3600.
double SecondsOfAnHour(float speed) noexcept;
// One hour each, 24 of them for a day.
int DaysInPrison(float bounty, const Settings& settings) noexcept;
// For Clock::Travel. `length` in units, `running` in units a second. 0 for somebody who cannot run.
double HoursOfJourney(double length, double running, float speed, bool rides) noexcept;
} // namespace septim::weather

#endif
