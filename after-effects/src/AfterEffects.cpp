#include "septim/after_effects/AfterEffects.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace septim
{
namespace after_effects
{
namespace
{
constexpr float LONGEST = 1.0f / 15;
constexpr int MOST_REACH = 2 * static_cast<int>(Blur::MOST_PAIRS);

// To one side of its middle, which is weights[0].
struct Spot
{
    float weights[MOST_REACH + 1] = {};
    int reach = 0;

    float At(int i) const noexcept { return std::abs(i) > reach ? 0 : weights[std::abs(i)]; }
};

// A bell that has 0.135 of its middle left where it ends.
Spot Bell(float reach) noexcept
{
    Spot spot;
    spot.reach = std::min(static_cast<int>(reach), MOST_REACH);
    float all = 0;
    for (int i = -spot.reach; i <= spot.reach; ++i)
    {
        const float far = static_cast<float>(i) / reach;
        spot.weights[std::abs(i)] = std::exp(-2 * far * far);
        all += spot.At(i);
    }
    for (float& w : spot.weights)
        w /= all;
    return spot;
}

// The one blur that does the same as this one twice.
Spot Twice(const Spot& once) noexcept
{
    Spot spot;
    spot.reach = std::min(2 * once.reach, MOST_REACH);
    for (int i = 0; i <= spot.reach; ++i)
        for (int k = -once.reach; k <= once.reach; ++k)
            spot.weights[i] += once.At(k) * once.At(i - k);
    return spot;
}

// The nine points of the older glow, spread evenly over so much of the picture.
void SetNine(Blur& blur, float share) noexcept
{
    constexpr float WEIGHTS[4] = {0.15f, 0.075f, 0.05f, 0.025f};
    blur.middle = 0.3f;
    blur.count = 4;
    for (int i = 0; i < 4; ++i)
    {
        blur.pairs[i][0] = static_cast<float>(i + 1) * share / 9;
        blur.pairs[i][1] = WEIGHTS[i];
    }
}
} // namespace

float AverageLeft(const Eye& eye, float seconds) noexcept
{
    return std::pow(eye.left, std::min(std::max(seconds, 0.0f), LONGEST) / LONGEST);
}

void SetBrightPart(BrightPartNumbers& numbers, const Eye& eye, float more) noexcept
{
    numbers.limit = eye.limit / more;
    numbers.times = eye.times * more;
}

bool SetGlow(Blur& blur, const Eye& eye, std::uint32_t size) noexcept
{
    if (size < SMALL || size > 3 * SMALL)
        return false;
    const Spot once = Bell(eye.reach * static_cast<float>(size) / SMALL);
    const Spot spot = eye.rounds > 1 ? Twice(once) : once;
    // One smooth reading between two pixels takes both.
    blur.middle = spot.weights[0];
    blur.count = 0;
    for (int i = 1; i <= spot.reach; i += 2)
    {
        const float both = spot.At(i) + spot.At(i + 1);
        blur.pairs[blur.count][0] = (static_cast<float>(i) + spot.At(i + 1) / both) / static_cast<float>(size);
        blur.pairs[blur.count][1] = both;
        ++blur.count;
    }
    return true;
}

float Rise(float more, bool burns, float seconds, float most) noexcept
{
    return std::min(std::max(more + (burns ? seconds : -seconds), 1.0f), most);
}

void SetOlderBlur(Blur& blur) noexcept { SetNine(blur, 0.06f); }

void SetHitBlur(Blur& blur) noexcept { SetNine(blur, 0.02f); }

void Hit::Pass(float seconds) noexcept
{
    shift = std::max(shift - 0.02f * seconds, 0.0f);
    blur = std::max(blur - 0.5f * seconds, 0.0f);
}

Hit HitByExplosion(float away) noexcept
{
    constexpr float FURTHEST = 5000;
    Hit hit;
    if (!(away <= FURTHEST))
        return hit;
    const float share = std::max(away, 0.0f) / FURTHEST;
    hit.shift = 0.025f - 0.0245f * share;
    hit.blur = 1.4f - 0.49f * share;
    return hit;
}

void SetHit(HitNumbers& numbers, const Hit& hit, float turned) noexcept
{
    const float angle = turned * 3.14159265f / 180;
    numbers.shift[0] = std::sin(angle) * hit.shift;
    numbers.shift[1] = std::cos(angle) * hit.shift;
    numbers.blur = hit.blur;
}
} // namespace after_effects
} // namespace septim
