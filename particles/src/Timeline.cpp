#include "septim/particles/Timeline.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace septim::particles
{
namespace
{
constexpr double LONGEST = 1e6;         // Seconds from 0 to any moment.
constexpr double SHORTEST_ROUND = 1e-3; // A shorter one would mean thousands of rounds in a frame.
constexpr double MOST_A_SECOND = 1e9;   // The game's files go to ten million.
constexpr std::size_t MOST_MOMENTS = 100000;
// For what the sums here lose.
constexpr double NEARLY = 1e-9;

bool InOrder(const std::vector<TimedValue>& values)
{
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        if (!(std::fabs(values[i].moment) <= LONGEST) || !std::isfinite(values[i].value))
            return false;
        if (i > 0 && values[i].moment < values[i - 1].moment)
            return false;
    }
    return true;
}

// The number of the last value at or before a moment; the size when there is none.
std::size_t At(const std::vector<TimedValue>& values, double moment)
{
    const auto after = std::upper_bound(values.begin(), values.end(), moment,
                                        [](double m, const TimedValue& v) { return m < v.moment; });
    return after == values.begin() ? values.size() : static_cast<std::size_t>(after - values.begin()) - 1;
}

// Just after `moment`, on the line that runs up to the next one.
double RateOn(const std::vector<TimedValue>& values, double lineFrom, double moment)
{
    const std::size_t i = At(values, lineFrom);
    double rate = 0;
    if (i == values.size())
        rate = values.front().value;
    else if (i + 1 == values.size())
        rate = values.back().value;
    else
    {
        const TimedValue &a = values[i], &b = values[i + 1];
        const double part = (moment - a.moment) / (b.moment - a.moment);
        rate = a.value + (static_cast<double>(b.value) - a.value) * part;
    }
    return rate;
}

// Half of the last digit that a 32-bit number has just below this one.
double HalfDigit(double v)
{
    const auto number = std::fabs(static_cast<float>(v));
    return (static_cast<double>(number) - static_cast<double>(std::nextafter(number, 0.0f))) / 2;
}

// The number in a round is rounded down: 8.9999991 is 8. But below a whole number, less than half of the last digit of
// a 32-bit number there does not count: 29.9999995 is 30. The files hold many of both. `unsure`: how many births more
// there may be because the moments of a line are rounded.
double Whole(double born, double unsure)
{
    const double above = std::ceil(born);
    return above - born < std::max(HalfDigit(above), unsure) ? above : std::floor(born);
}

bool IsOn(const std::vector<TimedValue>& values, double moment)
{
    if (values.empty())
        return true;
    const std::size_t i = At(values, moment);
    return (i == values.size() ? values.front() : values[i]).value != 0;
}
} // namespace

std::shared_ptr<const Timeline> Timeline::Make(const Births& births, std::string& error) noexcept
{
    try
    {
        error.clear();
        if (births.aSecond.size() > MOST_MOMENTS || births.birthSwitch.size() > MOST_MOMENTS)
            error = "too many moments in the births";
        else if (!InOrder(births.aSecond) || !InOrder(births.birthSwitch))
            error = "the moments of the births are not in order, or not numbers";
        else if (!(std::fabs(births.begin) <= LONGEST && std::fabs(births.end) <= LONGEST))
            error = "the round of the births is not a number, or too long";
        else if (std::isnan(births.mostASecond))
            error = "the limit of the births is not a number";
        else if (births.end - births.begin < (births.once ? 0 : SHORTEST_ROUND))
            error = "the round of the births has no length";
        if (!error.empty())
            return nullptr;

        auto line = std::make_shared<Timeline>();
        line->begin = births.begin;
        line->end = births.end;
        line->once = births.once;
        if (births.aSecond.empty())
            return line;

        std::vector<double> moments{births.begin, births.end};
        for (const std::vector<TimedValue>* values : {&births.aSecond, &births.birthSwitch})
            for (const TimedValue& v : *values)
                if (v.moment > births.begin && v.moment < births.end)
                    moments.push_back(v.moment);
        std::sort(moments.begin(), moments.end());

        const double most =
            births.mostASecond > 0 ? std::min(MOST_A_SECOND, static_cast<double>(births.mostASecond)) : MOST_A_SECOND;
        double born = 0, secondsOn = 0, unsure = 0;
        for (std::size_t i = 0; i + 1 < moments.size(); ++i)
        {
            const double from = moments[i];
            const double to = moments[i + 1];
            if (to <= from || !IsOn(births.birthSwitch, from))
                continue;
            secondsOn += to - from;
            const double first = RateOn(births.aSecond, from, from);
            const double last = RateOn(births.aSecond, from, to);
            // The line may cross 0 or the most there can be. Between those moments it is straight, also when it is cut
            // off there.
            double cuts[4] = {from, to, to, to};
            int count = 1;
            for (const double level : {0.0, most})
                if ((first < level && last > level) || (first > level && last < level))
                    cuts[count++] = std::clamp(from + (level - first) / (last - first) * (to - from), from, to);
            std::sort(cuts, cuts + 4);
            for (int k = 0; k < 3; ++k)
            {
                const double length = cuts[k + 1] - cuts[k];
                const auto rate = [&](double moment)
                { return std::clamp(first + (last - first) * ((moment - from) / (to - from)), 0.0, most); };
                const double a = rate(cuts[k]), b = rate(cuts[k + 1]);
                if (!(length > 0) || (a <= 0 && b <= 0))
                    continue;
                line->stretches.push_back({cuts[k], length, a, (b - a) / length, born});
                born += (a + b) / 2 * length;
                // Moments in a file are 32-bit numbers. A burst that climbs to its last moment late in a long round
                // asks for 1.999998 births and means 2. Births that do not change are counted without this, as
                // measured.
                if (a != b)
                    unsure += (a + b) / 2 * (HalfDigit(from) + HalfDigit(to));
            }
        }
        // The seconds count as the nearest 32-bit number.
        if (secondsOn > 0)
            line->total = Whole(born * (static_cast<double>(static_cast<float>(secondsOn)) / secondsOn), unsure);
        return line;
    }
    catch (...)
    {
        return nullptr; // No memory.
    }
}

double Timeline::BornUntil(double moment) const
{
    if (moment >= end)
        return total;
    const auto after = std::upper_bound(stretches.begin(), stretches.end(), moment,
                                        [](double m, const Stretch& s) { return m < s.from; });
    if (after == stretches.begin())
        return 0;
    const Stretch& s = *(after - 1);
    // The last one may lack the little that the round counts as whole. It is born when the births stop.
    if (after == stretches.end() && moment - s.from >= s.length)
        return total;
    const double in = std::min(moment - s.from, s.length);
    return std::min(total, std::floor(s.before + (s.rate + s.slope * in / 2) * in + NEARLY));
}

double Timeline::MomentOf(double number) const
{
    const auto after = std::lower_bound(stretches.begin(), stretches.end(), number,
                                        [](const Stretch& s, double n) { return s.before < n; });
    if (after == stretches.begin())
        return begin;
    const Stretch& s = *(after - 1);
    // Where the surface under the line reaches what is missing. In this form it also works for a line that is level.
    const double missing = number - s.before;
    const double root = std::sqrt(std::max(0.0, s.rate * s.rate + 2 * s.slope * missing));
    const double divisor = s.rate + root;
    const double in = divisor > 0 ? 2 * missing / divisor : s.length;
    return s.from + std::min(in, s.length);
}

double Timeline::Wrap(double moment) const
{
    if (!(std::fabs(moment) <= 1e12))
        return begin;
    if (once || (moment >= begin && moment <= end))
        return moment;
    const double in = std::fmod(moment - begin, end - begin); // Exact, so the same everywhere.
    return begin + (in < 0 ? in + (end - begin) : in);
}
} // namespace septim::particles
