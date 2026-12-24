// The form of a body: pieces such as boxes, capsules and hulls, or triangles, once made and then shared by every body
// that has it.
//
// Lengths are game units, 70 to a metre; z is up.
#ifndef SEPTIM_BODIES_SHAPE_H
#define SEPTIM_BODIES_SHAPE_H

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace septim
{
namespace bodies
{
struct Vec
{
    float x = 0, y = 0, z = 0;
};

struct Turn
{
    float x = 0, y = 0, z = 0, w = 1; // Need not be of length 1, only not 0.
};

struct Place
{
    Vec at;
    Turn turn;
};

struct Piece
{
    enum class Kind
    {
        Sphere,
        Box,
        Capsule,
        Cylinder,
        Hull, // The smallest thing without hollows around some points.
        Mesh, // Triangles. They stop things from both sides, whichever way they face; for rays see `fronts`.
    };

    Kind kind = Kind::Box;
    std::uint32_t material = 0; // For the game: it comes back with what is hit.
    Place place;                // In the body.

    Vec half;                             // Box.
    Vec ends[2];                          // Capsule: the middles of its round ends. Cylinder: of its flat ends.
    float radius = 0;                     // Sphere, capsule, cylinder.
    float rounding = 0;                   // Box, cylinder, hull, mesh: a skin this thick outside the size given.
    std::vector<Vec> points;              // Hull, mesh.
    std::vector<std::uint32_t> corners;   // Mesh: three numbers of points for each triangle.
    std::vector<std::uint32_t> materials; // Mesh: one for each triangle, at most 32 different ones; empty: `material`.
    // Mesh: one direction for each triangle. A ray meets it only when it runs against that direction, whatever the
    // order of the corners; all else is stopped from both sides. A direction of 0, or none at all: rays too.
    std::vector<Vec> fronts;
};

class Shape
{
public:
    enum class For
    {
        Still, // The world and what the game moves.
        Loose, // What falls and rolls. Two meshes cannot meet, so a mesh becomes the hull around it.
    };

    Shape() = default; // Nothing.

    // What is not a number, has no size or cannot be made gives nothing, and `wrong` says why. Triangles without a size
    // are left out. `unit` is one game unit in metres, the same as that of the world.
    static Shape Make(const std::vector<Piece>& pieces, For use, std::string* wrong = nullptr,
                      float unit = 1.0f / 70.0f);

    explicit operator bool() const { return data != nullptr; }

    struct Data;
    const Data* Inside() const { return data.get(); } // For the part itself.

private:
    std::shared_ptr<const Data> data;
};
} // namespace bodies
} // namespace septim

#endif
