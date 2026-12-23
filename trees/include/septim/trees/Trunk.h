// Grows the trunk of a tree from its file and a seed: the line of rings it follows, and the mesh around it.
// trees/GROWING.md says how this was found and how close it comes.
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

struct Ring
{
    double along = 0; // Where it stands, from 0 at the foot to 1 at the end.
    Place centre;
    // Where the trunk or branch goes from here, and two directions of length 1 at right angles to it and to each other.
    // They turn along with every bend. The first point of a ring lies toward `side`, the next ones away from `front`.
    Place forward, front, side;
    double radius = 0; // Without bulges. Can be a little below 0 at the end, when it varies there.
};

struct Trunk
{
    std::uint32_t seed = 0;
    double size = 0; // Of the whole tree. Lengths and radii in a file are parts of it.
    double length = 0;
    double width = 0;     // Of the first ring, without bulges. The game makes the collision from this and the height.
    double height = 0;    // Up to where the first branch can start.
    double direction = 0; // In which it leans at first, from -180 to 180 degrees.
    double wind = 0;      // How strongly it follows the wind.
    std::vector<Ring> rings;
};

// Gives nothing and fills `error` when the file asks for a trunk that cannot be made. The same input gives the same
// bits on every computer. Keeps no state and may run on several threads at once.
std::optional<Trunk> GrowTrunk(const TreeFile& file, std::uint32_t seed, std::string& error) noexcept;

struct MeshPoint
{
    Vec3 position, normal, tangent, secondTangent;
    float across = 0, along = 0; // The place in the bark picture, which repeats.
    float windWeight = 0;
};

struct Mesh
{
    std::vector<MeshPoint> points;
    std::vector<std::uint32_t> triangles; // Three points each.
    std::uint32_t windGroup = 0;          // 0 to 3.
};

// The mesh of the trunk in its finest level, with the bulges at its foot. Empty when there is no memory for it.
Mesh MakeTrunkMesh(const TreeFile& file, const Trunk& trunk) noexcept;
} // namespace septim::trees

#endif
