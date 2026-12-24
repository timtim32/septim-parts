#include "septim/faces/Sums.h"

#include <algorithm>
#include <cmath>

namespace septim::faces
{
namespace
{
// ---- Shape ----

// So many numbers at a time that they stay near the processor while all directions go over them.
constexpr std::size_t NEAR = 1536;

struct Push
{
    float strength;
    const std::int16_t* steps;
};

// Every number has the same steps in the same order, wherever it stands: equal points stay equal.
void Add(const Push (&push)[4], float* numbers, std::size_t from, std::size_t count)
{
    const float a = push[0].strength, b = push[1].strength, c = push[2].strength, d = push[3].strength;
    const std::int16_t *as = push[0].steps + from, *bs = push[1].steps + from;
    const std::int16_t *cs = push[2].steps + from, *ds = push[3].steps + from;
    for (std::size_t i = 0; i < count; ++i)
    {
        float number = numbers[i];
        number += a * static_cast<float>(as[i]);
        number += b * static_cast<float>(bs[i]);
        number += c * static_cast<float>(cs[i]);
        number += d * static_cast<float>(ds[i]);
        numbers[i] = number;
    }
}

void Add(const Push& push, float* numbers, std::size_t from, std::size_t count)
{
    const float strength = push.strength;
    const std::int16_t* steps = push.steps + from;
    for (std::size_t i = 0; i < count; ++i)
        numbers[i] += strength * static_cast<float>(steps[i]);
}

// ---- Colour ----

constexpr std::size_t PLACES = 1024; // At a time.

// value x 256 without what is behind the point. What does not fit in 32 bits becomes the nearest that does.
std::int32_t Cut(float value)
{
    const float large = value * 256.0f;
    if (std::isnan(large))
        return 0;
    if (large >= 2147483648.0f)
        return INT32_MAX;
    if (large <= -2147483648.0f)
        return INT32_MIN;
    return static_cast<std::int32_t>(large);
}

struct Tint
{
    std::uint32_t strength; // Without a sign, as sums may go around.
    const std::int8_t* colours;
};

void Add(const Tint (&tint)[2], std::uint32_t* sums, std::size_t from, std::size_t count)
{
    const std::uint32_t a = tint[0].strength, b = tint[1].strength;
    const std::int8_t *as = tint[0].colours + from, *bs = tint[1].colours + from;
    for (std::size_t i = 0; i < count; ++i)
        sums[i] += a * static_cast<std::uint32_t>(as[i]) + b * static_cast<std::uint32_t>(bs[i]);
}

// The byte that stands for a sum: 1/65536 of it, rounded down, between -255 and 255, and that put in 0 to 255.
std::uint8_t Shade(std::uint32_t sum)
{
    const std::int32_t whole = static_cast<std::int32_t>(sum) >> 16; // Rounds down with every compiler that we use.
    return static_cast<std::uint8_t>((std::clamp(whole, -255, 255) + 255) >> 1);
}

// ---- The rest ----

double Dot(const float* a, const float* b, std::size_t count)
{
    double sum = 0;
    for (std::size_t i = 0; i < count; ++i)
        sum += static_cast<double>(a[i]) * b[i];
    return sum;
}

bool Moves(float strength) { return strength > 0 && strength <= 1; }

double Exact(const Trait& trait, const float* person, std::size_t count)
{
    const std::size_t numbers = trait.direction.size();
    return trait.base + (count < numbers ? 0 : Dot(trait.direction.data(), person, numbers));
}

double Exact(const Sliders& sliders, std::size_t slider, const float* person)
{
    return Dot(sliders.directions.data() + slider * sliders.numbers, person, sliders.numbers);
}

bool Fits(const Sliders& sliders, std::size_t slider, std::size_t count)
{
    return slider < sliders.names.size() && count >= sliders.numbers;
}
} // namespace

bool MoveToShape(const ShapeFile* file, Row even, Row uneven, float* points, std::size_t count) noexcept
{
    if (!file)
        return true;
    if (even.count < file->even || uneven.count < file->uneven || file->points < count)
        return false;
    const std::size_t directions = file->scales.size(), numbers = count * 3, stride = std::size_t{file->points} * 3;
    const auto push = [&](std::size_t i)
    {
        const float number = i < file->even ? even.numbers[i] : uneven.numbers[i - file->even];
        return Push{number * file->scales[i], file->steps.data() + i * stride};
    };
    for (std::size_t from = 0; from < numbers; from += NEAR)
    {
        const std::size_t some = std::min(NEAR, numbers - from);
        std::size_t i = 0;
        for (; i + 4 <= directions; i += 4)
            Add({push(i), push(i + 1), push(i + 2), push(i + 3)}, points + from, from, some);
        for (; i < directions; ++i)
            Add(push(i), points + from, from, some);
    }
    return true;
}

bool MakeColours(const ColourFile* file, Row colour, std::uint32_t most, std::uint8_t* rgba, std::size_t room) noexcept
{
    if (!file || file->even == 0 || file->uneven != 0 || colour.count < file->even)
        return false;
    const std::size_t directions = std::min(most ? most : COLOUR_DIRECTIONS, file->even);
    const std::size_t places = std::size_t{file->rows} * file->columns;
    if (places == 0 || directions > file->scales.size() || room / 4 < places)
        return false;
    const auto tint = [&](std::size_t i, std::size_t which)
    {
        const std::uint32_t strength =
            static_cast<std::uint32_t>(Cut(colour.numbers[i])) * static_cast<std::uint32_t>(Cut(file->scales[i]));
        return Tint{strength, file->colours.data() + (i * 3 + which) * places};
    };
    const std::int8_t nothing[PLACES] = {};
    for (std::size_t from = 0; from < places; from += PLACES)
    {
        const std::size_t some = std::min(PLACES, places - from);
        std::uint8_t shades[3][PLACES];
        for (std::size_t which = 0; which < 3; ++which)
        {
            std::uint32_t sums[PLACES] = {};
            for (std::size_t i = 0; i < directions; i += 2)
                if (i + 1 < directions)
                    Add({tint(i, which), tint(i + 1, which)}, sums, from, some);
                else
                {
                    Tint last = tint(i, which);
                    last.colours += from;
                    Add({last, {0, nothing}}, sums, 0, some);
                }
            for (std::size_t i = 0; i < some; ++i)
                shades[which][i] = Shade(sums[i]);
        }
        std::uint8_t* to = rgba + from * 4;
        for (std::size_t i = 0; i < some; ++i)
        {
            to[i * 4] = shades[0][i];
            to[i * 4 + 1] = shades[1][i];
            to[i * 4 + 2] = shades[2][i];
            to[i * 4 + 3] = 127;
        }
    }
    return true;
}

void AddDifference(const MovementFile& file, std::size_t difference, float strength, float* points,
                   std::size_t count) noexcept
{
    if (!Moves(strength) || difference >= file.differences.size())
        return;
    const float scale = file.differences[difference].scale;
    const std::int16_t* steps = file.steps.data() + difference * file.points * 3;
    const std::size_t numbers = std::min<std::size_t>(count, file.points) * 3;
    for (std::size_t i = 0; i < numbers; ++i)
        points[i] += static_cast<float>(steps[i]) * scale * strength;
}

void AddPosition(const MovementFile& file, std::size_t position, float strength, const float* rest,
                 std::size_t restCount, float* points, std::size_t count) noexcept
{
    if (!Moves(strength) || position >= file.positions.size() || restCount < file.places.size() / 3)
        return;
    const Position& move = file.positions[position];
    const std::uint32_t* which = file.which.data() + (move.first - file.points);
    const std::size_t points3 = std::min<std::size_t>(count, file.points);
    for (std::size_t i = 0; i < move.count; ++i)
    {
        const std::size_t point = which[i];
        if (point >= points3)
            continue;
        const float* to = rest + (move.first + i) * 3;
        for (std::size_t axis = 0; axis < 3; ++axis)
            points[point * 3 + axis] += (to[axis] - rest[point * 3 + axis]) * strength;
    }
}

float ValueOf(const Sliders& sliders, std::size_t slider, Row person) noexcept
{
    return Fits(sliders, slider, person.count) ? static_cast<float>(Exact(sliders, slider, person.numbers)) : 0;
}

void SetSlider(const Sliders& sliders, std::size_t slider, float wanted, float* person, std::size_t count) noexcept
{
    if (!Fits(sliders, slider, count))
        return;
    const double change = wanted - Exact(sliders, slider, person);
    const float* direction = sliders.directions.data() + slider * sliders.numbers;
    for (std::size_t i = 0; i < sliders.numbers; ++i)
        person[i] = static_cast<float>(person[i] + direction[i] * change);
}

float ValueOf(const Trait& trait, Row person) noexcept
{
    return static_cast<float>(Exact(trait, person.numbers, person.count));
}

void SetTraits(const Traits& traits, float age, float gender, float* person, std::size_t count) noexcept
{
    const std::vector<float>&a = traits.age.direction, &g = traits.gender.direction;
    const std::size_t numbers = a.size();
    if (g.size() != numbers || count < numbers)
        return;
    const double older = std::clamp(age, YOUNGEST, OLDEST) - Exact(traits.age, person, count);
    const double female = std::clamp(gender, MOST_MAN, MOST_WOMAN) - Exact(traits.gender, person, count);
    const double aa = Dot(a.data(), a.data(), numbers), ag = Dot(a.data(), g.data(), numbers);
    const double gg = Dot(g.data(), g.data(), numbers), n = aa * gg - ag * ag;
    // Directions of floats that ought to be the same leave a little more than nothing. It is false for no number too.
    if (!(n > aa * gg * 1e-10))
        return;
    const double p = (gg * older - ag * female) / n, q = (aa * female - ag * older) / n;
    if (!std::isfinite(p) || !std::isfinite(q))
        return;
    for (std::size_t i = 0; i < numbers; ++i)
        person[i] = static_cast<float>(person[i] + p * a[i] + q * g[i]);
}

void AddChance(Chance chance, float strength, float* person, std::size_t count) noexcept
{
    if (!chance.next)
        return;
    // Box and Muller: a pair of even chances gives a pair from the normal distribution.
    constexpr double TURN = 6.283185307179586, STEP = 1.0 / 4294967296.0;
    for (std::size_t i = 0; i < count; i += 2)
    {
        const double far = std::sqrt(-2 * std::log((chance.next(chance.source) + 1.0) * STEP));
        const double angle = chance.next(chance.source) * STEP * TURN;
        const double large = far * strength * 1.5;
        person[i] = static_cast<float>(person[i] + large * std::cos(angle));
        if (i + 1 < count)
            person[i + 1] = static_cast<float>(person[i + 1] + large * std::sin(angle));
    }
}
} // namespace septim::faces
