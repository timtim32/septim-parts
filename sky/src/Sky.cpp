#include "septim/sky/Sky.h"

#include <algorithm>
#include <cmath>

namespace septim
{
namespace sky
{
namespace
{
constexpr float FADE_HEIGHT = 7;

void Copy(float (&to)[3], const float (&from)[3], float times = 1) noexcept
{
    for (int i = 0; i < 3; ++i)
        to[i] = from[i] * times;
}
} // namespace

void SetColours(DomeNumbers& dome, const float (&nearHorizon)[3], const float (&low)[3], const float (&high)[3],
                float brightness) noexcept
{
    Copy(dome.nearHorizon, nearHorizon, brightness);
    Copy(dome.low, low, brightness);
    Copy(dome.high, high, brightness);
}

void SetTint(PictureNumbers& picture, const float (&tint)[3], float brightness) noexcept
{
    Copy(picture.tint, tint, brightness);
}

void SetFade(PictureNumbers& picture, const float (&heightRow)[4], float from) noexcept
{
    for (int i = 0; i < 4; ++i)
        picture.fade[i] = (heightRow[i] - (i == 3 ? from : 0)) / FADE_HEIGHT;
}

void SetBox(Drops& drops, const float (&low)[3], const float (&high)[3], const double (&moved)[3]) noexcept
{
    for (int i = 0; i < 3; ++i)
    {
        // In boxes, from the low side. Only the part behind the point counts, and that stays small. After many boxes
        // the size must be right to more places than a float has.
        const double size = std::max(double{high[i]} - low[i], 1e-3), boxes = (moved[i] - low[i]) / size;
        drops.edge[i] = low[i];
        drops.size[i] = static_cast<float>(size);
        drops.moved[i] = static_cast<float>(boxes - std::floor(boxes));
    }
}

void Mirror(Drops& drops, int direction) noexcept
{
    drops.edge[direction] += drops.size[direction];
    drops.size[direction] = -drops.size[direction];
}

void StandUpright(Drops& drops, const float (&eye)[3]) noexcept
{
    FaceEye(drops, eye, {0, 0, 1});
    drops.upright = 1;
}

void FaceEye(Drops& drops, const float (&eye)[3], const float (&up)[3]) noexcept
{
    Copy(drops.eye, eye);
    Copy(drops.up, up);
    drops.upright = 0;
}

void SetTurned(Drops& drops, double radians) noexcept
{
    drops.turned = static_cast<float>(std::remainder(radians, 6.283185307179586));
    drops.turns = 1;
}
} // namespace sky
} // namespace septim
