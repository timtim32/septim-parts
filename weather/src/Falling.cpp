#include "septim/weather/Falling.h"

#include "Sums.h"

namespace septim::weather
{
namespace
{
// The old and the new weather with their share. The old one is null when no change is under way.
struct Part
{
    const Weather* weather;
    double share;
    bool isNew;

    double Strength(std::uint8_t begins, std::uint8_t ends) const
    {
        return isNew ? StrengthOfNew(Short(share), begins) : StrengthOfOld(Short(1 - share), ends);
    }
};
std::array<Part, 2> PartsOf(const Sky& sky, const Almanac& almanac)
{
    const double share = Share(sky.share);
    return {Part{almanac.FindWeather(sky.before), 1 - share, false},
            Part{almanac.FindWeather(sky.now), sky.Changing() ? share : 1, true}};
}
bool Has(const std::vector<Id>& all, Id one) { return std::find(all.begin(), all.end(), one) != all.end(); }
} // namespace

float StrengthOfNew(float share, std::uint8_t begins) noexcept
{
    const double begin = OfByte(begins) * 0.999;
    return share > begin ? Short(Share((share - begin) / (1 - begin))) : 0.0f;
}

float StrengthOfOld(float share, std::uint8_t ends) noexcept
{
    return Short(Share(1 - share / (0.001 + OfByte(ends) * 0.999)));
}

std::array<Fall, 2> FallsNow(const Sky& sky, const Almanac& almanac) noexcept
{
    std::array<Fall, 2> falls;
    const std::array<Part, 2> parts = PartsOf(sky, almanac);
    for (std::size_t i = 0; i < parts.size(); ++i)
        if (const Weather* const one = parts[i].weather; one != nullptr && (one->kind & (RAIN | SNOW)) != 0)
            falls[i] = {one->id, (one->kind & RAIN) == 0, Short(parts[i].Strength(one->rainBegins, one->rainEnds))};
    return falls;
}

std::uint32_t DropsOf(float strength, std::uint32_t inModel) noexcept
{
    return static_cast<std::uint32_t>(Share(strength) * inModel);
}

std::vector<Stroke> Go(Thunder& thunder, const Sky& sky, const Almanac& almanac, double seconds,
                       const std::vector<Id>& sounding, const Dice& dice, const Settings& settings)
{
    std::vector<Stroke> strokes;
    // After a long picture there is no thunder for what was missed.
    const double passed = Held(seconds, 0, 1);
    const double every = Held(settings.thunderEvery, 0.001, 1000);
    thunder.flash = Short(Share(thunder.flash - thunder.fades * passed));
    thunder.waited = Held(thunder.waited, 0, every) + passed;
    int tries = static_cast<int>(thunder.waited / every);
    thunder.waited -= tries * every;
    if (sky.where == Where::Room)
        tries = 0;

    for (const Part& part : PartsOf(sky, almanac))
    {
        const Weather* const weather = part.weather;
        if (weather == nullptr)
            continue;
        std::uint64_t among = weather->thunderRare;
        const auto isThunder = [](const Weather::Sound& one) { return one.sort == SoundSort::Thunder; };
        among *= static_cast<std::uint64_t>(std::count_if(weather->sounds.begin(), weather->sounds.end(), isThunder));
        const float strength = Short(part.Strength(weather->thunderBegins, weather->thunderEnds));
        // With a rarity of 0 the game divides by zero. Here it never thunders.
        if (among == 0 || !(strength > 0) || !dice)
            continue;
        for (const Weather::Sound& one : weather->sounds)
        {
            const auto same = [&](const Stroke& other) { return other.sound == one.sound; };
            if (!isThunder(one) || Has(sounding, one.sound) || std::any_of(strokes.begin(), strokes.end(), same))
                continue;
            for (int i = 0; i < tries; ++i)
                if (dice() % among == 0)
                {
                    strokes.push_back({one.sound, weather->id, strength});
                    if (settings.flashLasts > 0 && strength >= thunder.flash)
                    {
                        thunder.flash = strength;
                        thunder.fades = Short(static_cast<double>(strength) / settings.flashLasts);
                        for (std::size_t c = 0; c < 3; ++c)
                            thunder.lightning[c] = OfByte(weather->lightning[c]);
                    }
                    break;
                }
        }
    }
    return strokes;
}

void LightUp(Look& look, const Thunder& thunder, const Settings& settings) noexcept
{
    const auto lay = [&](ColourOf which, float much)
    {
        for (std::size_t c = 0; c < 3; ++c)
        {
            float& colour = look.colours[which][c];
            const double most = thunder.lightning[c];
            const double lit = colour + Held(static_cast<double>(much) * thunder.flash, 0, 1e6) * most;
            colour = std::max(colour, Short(std::min(lit, most))); // Never above the colour of the lightning.
        }
    };
    lay(SUNLIGHT, settings.flashOnSunlight);
    lay(AMBIENT, settings.flashOnAmbient);
    lay(LOWER_CLOUDS, settings.flashOnClouds);
}

std::vector<Loud> SoundsNow(const Sky& sky, const Almanac& almanac, bool eyeUnderWater)
{
    std::vector<Loud> all;
    if (!SeesFalls(sky, eyeUnderWater))
        return all;
    for (const Part& part : PartsOf(sky, almanac))
        if (part.weather != nullptr)
            for (const Weather::Sound& one : part.weather->sounds)
            {
                if (one.sort == SoundSort::Thunder)
                    continue;
                const float loudness = one.sort == SoundSort::Rain
                                           ? Short(part.Strength(part.weather->rainBegins, part.weather->rainEnds))
                                           : Short(part.share);
                const auto same = [&](const Loud& other) { return other.sound == one.sound; };
                const auto found = std::find_if(all.begin(), all.end(), same);
                if (found != all.end())
                    found->loudness = std::max(found->loudness, loudness);
                else if (loudness > 0)
                    all.push_back({one.sound, loudness});
            }
    return all;
}

Answers Ask(const Sky& sky, const Almanac& almanac) noexcept
{
    Answers answers;
    answers.weather = sky.now;
    answers.share = sky.share;
    for (const Fall& fall : FallsNow(sky, almanac))
        if (fall.strength > 0)
            (fall.snow ? answers.snowing : answers.raining) = true;
    double pleasant = 0, cloudy = 0, wind = 0;
    for (const Part& part : PartsOf(sky, almanac))
        if (part.weather != nullptr)
        {
            pleasant += (part.weather->kind & PLEASANT) != 0 ? part.share : 0;
            cloudy += (part.weather->kind & CLOUDY) != 0 ? part.share : 0;
            wind += OfByte(part.weather->wind) * part.share;
        }
    answers.pleasant = Short(Share(pleasant));
    answers.cloudy = Short(Share(cloudy));
    answers.wind = sky.where == Where::Room ? 0.0f : Short(Share(wind));
    return answers;
}

float SunHarm(float spell, double hour, const Climate& climate, float harm, Where where, bool underWater,
              const Settings& settings) noexcept
{
    constexpr double NOON = 12;
    const double h = HourOfDay(hour);
    const bool outside = where == Where::Outside || where == Where::RoomLikeOutside;
    if (!outside || !(h >= climate.sunriseBegins) || !(h <= climate.sunsetEnds))
        return 0;
    const double end = h < NOON ? climate.sunriseBegins : climate.sunsetEnds;
    const double way = h == NOON ? 0 : (NOON - h) / (NOON - end); // The end is beyond the hour, so not at noon.
    return Short(static_cast<double>(settings.sunHarm) * spell * Share(1 - std::pow(way, 4)) * Share(harm) *
                 (underWater ? settings.sunHarmUnderWater : 1));
}
} // namespace septim::weather
