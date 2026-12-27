#include "septim/weather/Sky.h"

#include "Sums.h"

namespace septim::weather
{
namespace
{
// Whether a line from the place to the east crosses the edge between two corners.
bool Crosses(const Region::Point& a, const Region::Point& b, double x, double y)
{
    if ((a[1] > y) == (b[1] > y))
        return false;
    const double along = (y - a[1]) / (static_cast<double>(b[1]) - a[1]);
    return x < a[0] + along * (static_cast<double>(b[0]) - a[0]);
}
bool Inside(const std::vector<Region::Point>& outline, double x, double y)
{
    bool inside = false;
    for (std::size_t i = 0; i < outline.size(); ++i)
        if (Crosses(outline[i], outline[(i + 1) % outline.size()], x, y))
            inside = !inside;
    return inside;
}

// Whether `a` counts rather than `b`, which was found before.
bool GoesBefore(const Region& a, const Region& b)
{
    if (a.weathers.empty() != b.weathers.empty())
        return !a.weathers.empty();
    if (a.goesBeforeOthers != b.goesBeforeOthers)
        return a.goesBeforeOthers;
    return a.priority > b.priority;
}

Id OfRegion(const Sky& sky, Id region)
{
    if (region != 0)
        for (const Sky::OfRegion& one : sky.regions)
            if (one.region == region)
                return one.weather;
    return 0;
}

void Finish(Sky& sky)
{
    sky.before = 0;
    sky.share = 1;
    sky.hurried = false;
    sky.hurriedAt = 0;
}

void GoOn(Sky& sky, const Almanac& almanac, const Settings& settings)
{
    const Weather* const next = almanac.FindWeather(sky.now);
    const double length = HoursOfChange(next != nullptr ? next->change : 0, settings);
    double share = length > 0 ? HoursSinceChange(sky) / length : 1;
    if (sky.hurried)
        share = sky.hurriedAt + (share - sky.hurriedAt) * (1 + Held(settings.hurry, 0, 1e6));
    sky.share = Short(Share(share));
    if (sky.share >= 1)
        Finish(sky);
}

void DrawAll(Sky& sky, const Almanac& almanac, const Dice& dice, const Settings& settings)
{
    const auto draw = [&](const std::vector<Chance>& chances)
    {
        const Id drawn = chances.empty() ? 0 : Draw(chances, dice ? dice() : 0);
        return almanac.FindWeather(drawn) != nullptr ? drawn : 0;
    };
    const Climate* const climate = almanac.FindClimate(sky.climate);
    sky.usual = climate != nullptr ? draw(climate->weathers) : 0;
    if (sky.usual == 0) // Or it would draw again and again.
        sky.usual = settings.usualWeather;
    sky.regions.clear();
    for (const Region& region : almanac.regions)
        if (!region.weathers.empty())
            sky.regions.push_back({region.id, draw(region.weathers)});
}

// A script comes first, then his region, then the climate.
Id Wanted(const Sky& sky, const Almanac& almanac, const Settings& settings)
{
    const Id ofRegion = sky.where == Where::RoomLikeOutside ? 0 : OfRegion(sky, sky.region);
    for (const Id one : {sky.forced, ofRegion, sky.usual})
        if (almanac.FindWeather(one) != nullptr)
            return one;
    return settings.usualWeather;
}
} // namespace

Id ClimateHere(Where where, Id own, Id before, const Settings& settings) noexcept
{
    if (where == Where::Outside || where == Where::RoomLikeOutside)
        return own != 0 ? own : settings.usualClimate;
    return before != 0 ? before : settings.usualClimate;
}

Id RegionAt(const Almanac& almanac, const std::vector<Id>& named, Id world, float x, float y) noexcept
{
    const Region* best = nullptr;
    for (const Id id : named)
    {
        const Region* const one = almanac.FindRegion(id);
        if (one == nullptr || one->world != world || (best != nullptr && !GoesBefore(*one, *best)))
            continue;
        for (const std::vector<Region::Point>& outline : one->outlines)
            if (Inside(outline, x, y))
            {
                best = one;
                break;
            }
    }
    return best != nullptr ? best->id : 0;
}

void GoTo(Sky& sky, Where where, Id climate, Id region, const Settings& settings) noexcept
{
    const Id there = ClimateHere(where, climate, sky.climate, settings);
    sky.where = where;
    if (where == Where::Outside)
        sky.region = region;
    if (there == sky.climate)
        return;
    sky.climate = there;
    sky.now = sky.usual = sky.forced = 0;
    sky.regions.clear();
    Finish(sky);
}

float HoursToWait(std::uint8_t changeable, const Settings& settings) noexcept
{
    return settings.shortestWait + static_cast<float>(255 - changeable) * settings.longerWait / 255;
}

float HoursOfChange(std::uint8_t change, const Settings& settings) noexcept
{
    return settings.shortestChange + OfByte(change) * (settings.longestChange - settings.shortestChange);
}

double HoursSinceChange(const Sky& sky) noexcept
{
    // A script that puts the hour back by nearly nothing has not waited for a day.
    constexpr double NOTHING = 1e-4;
    const double since = sky.hour - sky.lastChange;
    return since < 0 && since > -NOTHING ? 0 : Round(since, 24);
}

void Update(Sky& sky, double hour, const Almanac& almanac, const Dice& dice, const Settings& settings, bool arrives)
{
    sky.hour = HourOfDay(hour);
    if (sky.Changing())
        GoOn(sky, almanac, settings);
    if (arrives)
    {
        sky.forced = 0;
        Finish(sky);
    }
    if (sky.Changing()) // What is wanted now waits until this is done.
        return;

    const Climate* const climate = almanac.FindClimate(sky.climate);
    const float wait = HoursToWait(climate != nullptr ? climate->changeable : 0, settings);
    // Fault, stays: when the same weather comes out nothing changes, so there is a new draw at the next picture, until
    // it is another one. So a weather with a great chance is there less often than the file says.
    if (sky.now == 0 || sky.usual == 0 || HoursSinceChange(sky) >= wait)
        DrawAll(sky, almanac, dice, settings);
    const Id wanted = Wanted(sky, almanac, settings);
    if (wanted == sky.now)
        return;
    const bool atOnce = arrives || sky.now == 0;
    sky.before = atOnce ? 0 : sky.now;
    sky.share = atOnce ? 1.0f : 0.0f;
    sky.now = wanted;
    sky.lastChange = sky.hour;
}

Id Draw(const std::vector<Chance>& chances, std::uint32_t dice)
{
    std::vector<Chance> order;
    std::uint64_t sum = 0;
    for (const Chance& one : chances)
        if (one.chance > 0)
        {
            order.push_back(one);
            sum += static_cast<std::uint64_t>(one.chance);
        }
    if (sum == 0)
        return 0;
    std::stable_sort(order.begin(), order.end(), [](const Chance& a, const Chance& b) { return a.chance > b.chance; });
    std::uint64_t left = dice % sum;
    for (const Chance& one : order)
    {
        if (left < static_cast<std::uint64_t>(one.chance))
            return one.weather;
        left -= static_cast<std::uint64_t>(one.chance);
    }
    return 0;
}

void SetWeather(Sky& sky, Id weather, bool forced) noexcept
{
    if (weather == 0)
        return;
    if (sky.now == 0)
        return ForceWeather(sky, weather, forced);
    if (forced)
        sky.forced = weather;
    else
    {
        sky.usual = weather;
        sky.region = 0;
    }
    if (sky.Changing() && !sky.hurried)
    {
        sky.hurried = true;
        sky.hurriedAt = sky.share;
    }
}

void ForceWeather(Sky& sky, Id weather, bool forced) noexcept
{
    if (weather == 0)
        return;
    sky.now = weather;
    sky.usual = forced ? 0 : weather;
    sky.forced = forced ? weather : 0;
    sky.region = 0;
    sky.lastChange = sky.hour;
    Finish(sky);
}

void Release(Sky& sky) noexcept { sky.forced = 0; }

SavedSky Save(const Sky& sky) noexcept
{
    SavedSky saved;
    saved.now = sky.now;
    saved.before = sky.before;
    saved.usual = sky.usual;
    saved.forced = sky.forced;
    saved.hour = Short(sky.hour);
    saved.lastChange = Short(sky.lastChange);
    saved.share = sky.share;
    saved.where = sky.where;
    saved.hurried = sky.hurried;
    saved.hurriedAt = sky.hurriedAt;
    saved.region = sky.region;
    saved.weatherOfRegion = OfRegion(sky, sky.region);
    return saved;
}

Sky Load(const SavedSky& saved, Id climate)
{
    Sky sky;
    sky.now = saved.now;
    sky.before = saved.before;
    sky.usual = saved.usual;
    sky.forced = saved.forced;
    sky.hour = HourOfDay(saved.hour);
    sky.lastChange = HourOfDay(saved.lastChange);
    sky.share = saved.before != 0 ? Short(Share(saved.share)) : 1.0f;
    sky.where = saved.where;
    sky.hurried = saved.hurried && saved.before != 0;
    sky.hurriedAt = sky.hurried ? Short(Share(saved.hurriedAt)) : 0.0f;
    sky.climate = climate;
    sky.region = saved.region;
    if (saved.region != 0 && saved.weatherOfRegion != 0)
        sky.regions.push_back({saved.region, saved.weatherOfRegion});
    return sky;
}
} // namespace septim::weather
