// Grows the trunk of a tree from its file and a seed. trees/GROWING.md says how this was found and how close it comes.
//
// The first piece of growing: a line of rings, without points, branches or the bulges at the foot.
#ifndef SEPTIM_TREES_TRUNK_H
#define SEPTIM_TREES_TRUNK_H

#include "septim/trees/TreeFile.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace septim::trees
{
// In the game's units, with z up and the foot of the tree at 0.
struct Place
{
    double x = 0, y = 0, z = 0;
};

struct TrunkRing
{
    Place centre;
    // Where the trunk goes from here, and two directions of length 1 at right angles to it and to each other. They turn
    // along with every bend. The first point of the ring at the foot lies at the other end of `side`.
    Place along, front, side;
    double radius = 0; // Can be a little below 0 at the top, when it varies there.
};

struct Trunk
{
    double length = 0;
    double width = 0; // At the foot.
    std::vector<TrunkRing> rings;
};

// Gives nothing and fills `error` when the file asks for a trunk that cannot be made. The same input gives the same
// bits on every computer. Keeps no state and may run on several threads at once.
std::optional<Trunk> GrowTrunk(const TreeFile& file, std::uint32_t seed, std::string& error) noexcept;
} // namespace septim::trees

#endif
