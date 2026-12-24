// People who walk about at random, and what must never happen to them.
#ifndef SEPTIM_WALKING_TOOLS_WANDER_H
#define SEPTIM_WALKING_TOOLS_WANDER_H

#include "Scene.h"

#include <cstdint>
#include <string>
#include <vector>

namespace scene
{
struct Report
{
    long walks = 0, steps = 0;
    int through = 0;                // His middle went through a surface.
    int inside = 0;                 // He was inside something for half a second.
    int stuck = 0;                  // For a second he came nowhere, and no way leads out of there.
    std::vector<std::string> first; // The first of them, in words.

    bool Good() const { return through + inside + stuck == 0; }
};

// Walks, runs, is knocked about and jumps up to `highest`, for so many seconds from one of the places, at even and
// uneven frames. The same seed gives the same walk.
void Wander(const Scene& place, const std::vector<septim::walking::Vec>& starts,
            const septim::walking::Settings& settings, std::uint32_t seed, float seconds, Report& report,
            float highest = 164);
} // namespace scene

#endif
