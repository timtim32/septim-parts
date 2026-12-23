// Which numbers can be worked with. Anything else would spread through every sum it is in.
#ifndef SEPTIM_PARTICLES_CHECKS_H
#define SEPTIM_PARTICLES_CHECKS_H

#include "septim/particles/Description.h"

#include <cmath>

namespace septim::particles::detail
{
// Far above anything in the game's files, and so far below the largest number that products of a few still fit.
constexpr float LARGEST = 1e9f;

inline bool Usable(float v)
{
    return std::fabs(v) <= LARGEST; // False for what is not a number.
}
inline bool Usable(const Vec3& v) { return Usable(v.x) && Usable(v.y) && Usable(v.z); }
inline bool Usable(const Colour& c) { return Usable(c.r) && Usable(c.g) && Usable(c.b) && Usable(c.a); }
inline bool Usable(const Place& p)
{
    for (const double v : p.at)
        if (!(std::fabs(v) <= LARGEST))
            return false;
    for (const float v : p.turned)
        if (!(std::fabs(v) <= 2)) // The rows of a turn are 1 long.
            return false;
    return std::fabs(p.scale) <= 1e6f;
}
inline bool Usable(const SourceNumbers& n)
{
    return Usable(n.speed) && Usable(n.speedVariation) && Usable(n.angleFromUp) && Usable(n.angleFromUpVariation) &&
           Usable(n.angleAround) && Usable(n.angleAroundVariation) && Usable(n.size) && Usable(n.sizeVariation) &&
           Usable(n.life) && Usable(n.lifeVariation);
}

inline float LongestLife(const SourceNumbers& n, float lifeScale)
{
    return n.life * lifeScale + std::fabs(n.lifeVariation) / 2;
}
} // namespace septim::particles::detail

#endif
