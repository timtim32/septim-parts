#include "septim/weather/Clock.h"

#include "Sums.h"

namespace septim::weather
{
namespace
{
constexpr double DAY_HOURS = 24;
int MonthOf(float month) { return static_cast<int>(Round(std::trunc(month), 12)); }
double Whole(float days) { return std::isfinite(days) ? std::trunc(static_cast<double>(days)) : 0; }
} // namespace

Clock::Clock(const ClockValues& begin) noexcept
    : values(begin), finer(std::isfinite(begin.hour) ? begin.hour : ClockValues().hour), put(begin.hour)
{
}

double Clock::Hour() const noexcept
{
    return values.hour != put && std::isfinite(values.hour) ? static_cast<double>(values.hour) : finer;
}

void Clock::Pass(double hours) noexcept
{
    finer = Hour() + hours;
    if (finer > DAY_HOURS) // At exactly 24 nothing happens yet.
    {
        const double days = std::ceil(finer / DAY_HOURS) - 1;
        finer = Held(finer - days * DAY_HOURS, 0, DAY_HOURS);
        values.day = Short(values.day + days);
        values.daysPassed = Short(values.daysPassed + days);
    }
    // One month in one step.
    if (const int length = DaysOfMonth(values.month); values.day > static_cast<float>(length))
    {
        values.day -= static_cast<float>(length);
        values.month += 1;
    }
    if (values.month >= 12)
    {
        values.month = 0;
        values.year += 1;
    }
    values.hour = put = Short(finer);
}

void Clock::Go(double seconds) noexcept
{
    const double step = static_cast<double>(values.speed) * seconds / 3600;
    Pass(values.speed > 0 && seconds > 0 ? Held(step, 0, 1e9) : 0);
}

void Clock::Travel(double hours) noexcept
{
    double left = Held(hours, 0, 24 * 3650);
    if (left >= 1)
        left = std::floor(left);
    for (; left > 0; left -= DAY_HOURS)
        Pass(std::min(left, DAY_HOURS));
}

int DaysOfMonth(float month) noexcept
{
    constexpr int DAYS[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return DAYS[MonthOf(month)];
}

int DayOfWeek(const ClockValues& values) noexcept { return static_cast<int>(Round(Whole(values.daysPassed), 7)); }

Season SeasonOf(const ClockValues& values) noexcept
{
    return static_cast<Season>((MonthOf(values.month) + 1) % 12 / 3);
}

double DaysAndHours(const Clock& clock) noexcept
{
    return (std::isfinite(clock.values.daysPassed) ? clock.values.daysPassed : 0) + clock.Hour() / DAY_HOURS;
}

double SecondsOfAnHour(float speed) noexcept
{
    return speed > 0 && std::isfinite(speed) ? 3600 / static_cast<double>(speed) : 3600;
}

int DaysInPrison(float bounty, const Settings& settings) noexcept
{
    const double days = settings.goldForADay > 0 ? static_cast<double>(bounty) / settings.goldForADay : 0;
    return static_cast<int>(Held(std::trunc(days), 1, 1e6));
}

double HoursOfJourney(double length, double running, float speed, bool rides) noexcept
{
    if (!(length > 0) || !(running > 0) || !(speed > 0))
        return 0;
    return Held(length / running / 3600 * speed * (rides ? 0.5 : 1), 0, 1e9);
}
} // namespace septim::weather
