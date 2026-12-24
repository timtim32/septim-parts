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

// Sets somebody down at random: half or wholly inside what stands around one of the places, and where he stands well.
struct SetDowns
{
    long inside = 0;                // So often there was no room, or he could not go on.
    int outside = 0; // He was put where most surfaces are seen from behind: on a ceiling, or behind the walls.
    int out = 0;                    // Of those he has room after one step and can go on after a second.
    int fell = 0;                   // He fell out of the scene: he was set down behind its walls.
    int left = 0;                   // Neither.
    long well = 0;                  // So often he stood well before,
    int moved = 0;                  // and he did not stay there.
    std::vector<double> lettingOut; // Microseconds of each step that lets him out,
    double later = 0;               // and of the steps after it.
    long steps = 0;
    std::vector<std::string> first;
};
void SetDown(const Scene& place, const std::vector<septim::walking::Vec>& starts,
             const septim::walking::Settings& settings, std::uint32_t seed, SetDowns& report);
} // namespace scene

#endif
