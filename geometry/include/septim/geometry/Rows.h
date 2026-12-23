// From the separate lists of a mesh to one row of bytes per vertex, and what to draw of it. Everything here only reads
// what it is given and keeps nothing, so any number of threads may do it at the same time.
#ifndef SEPTIM_GEOMETRY_ROWS_H
#define SEPTIM_GEOMETRY_ROWS_H

#include "septim/geometry/Layout.h"

namespace septim::geometry
{

// More vertices than this in one mesh are refused.
inline constexpr std::uint32_t MOST_VERTICES = 65535;

// A list of the caller: 1 to 4 floats for each vertex, without gaps. No numbers: the mesh does not have it.
struct Floats
{
    const float* numbers = nullptr;
    std::size_t size = 0; // How many floats, not how many vertices.
    std::uint8_t width = 0;
};

struct Triangles
{
    const std::uint16_t* numbers = nullptr;
    std::size_t size = 0; // How many numbers.
    bool strip = false;   // Otherwise three for each triangle.
};

struct Mesh
{
    std::uint32_t vertices = 0;
    std::uint32_t inUse = 0; // Particles and text use fewer than there are.
    Floats place, normal, tangent, bitangent, colour;
    Floats pictures[PICTURE_SETS];
    Floats extras[EXTRA_LISTS];
    Triangles triangles; // Not for a mesh that is cut into parts.
};

// A piece of a mesh on a skeleton. It has rows of its own and shares none with other parts.
struct BodyPart
{
    const std::uint16_t* vertices = nullptr; // Which of the mesh's vertices these are.
    std::uint32_t vertexCount = 0;
    Floats weights;                      // For each vertex of the part.
    const std::uint8_t* bones = nullptr; // For each vertex of the part as many as bonesWidth: 1 to 4.
    std::size_t boneNumbers = 0;         // How many numbers that are.
    std::uint8_t bonesWidth = 0;
    std::uint32_t boneCount = 0; // Every bone number must be below this, unless its own weight is 0: then it becomes 0.
    Triangles triangles;         // They count the vertices of the part.
};

// What can change in a mesh. Weights and bone numbers never change by themselves.
using Groups = std::uint32_t;
inline constexpr Groups PLACES = 1, NORMALS = 2, COLOURS = 4, PICTURES = 8, EXTRAS = 16, TRIANGLES = 32;
inline constexpr Groups NOTHING = 0, EVERYTHING = 0xFFFFFFFF; // The second with weights and bone numbers.

// How many rows the mesh or the part has now.
std::uint32_t RowCount(const Mesh& mesh, const BodyPart* part = nullptr);

// Whether the mesh, and the part if there is one, can be used: no list is too short, and no number points past the last
// vertex or bone. WriteRows does this itself.
bool Check(const Mesh& mesh, const BodyPart* part, std::string& error);

// The layout for a mesh that has none, such as those of menus: its place, its normal and colour if it has them, and its
// places in the picture, at least one set.
Layout LayoutWithout(const Mesh& mesh);

struct RowsWanted
{
    Groups groups = EVERYTHING; // With less than everything the other bytes of the rows are not touched.
    std::uint32_t first = 0;    // From this row on,
    std::uint32_t count = 0xFFFFFFFF; // so many, or as many as there are.
};

// Writes rows to `out`, where the first wanted row goes. Each byte is written at most once, in rising order, and never
// read. False, with nothing written, when something is wrong with the mesh or `size` is too small for the rows. A value
// that the mesh does not have becomes 1 for colours and 0 for the rest; the picture must not depend on it.
bool WriteRows(const Mesh& mesh, const BodyPart* part, const Layout& layout, const RowsWanted& wanted,
               std::uint8_t* out, std::size_t size, std::string& error);

// ---- What to make again ----

enum class Changes : std::uint8_t
{
    Never,
    NowAndThen,
    EveryFrame
};

// What the caller remembers of the rows it has.
struct Made
{
    Layout layout;
    std::uint32_t rows = 0;
    std::size_t triangleNumbers = 0;
};

struct ToMake
{
    Groups groups = NOTHING;
    bool anew = false; // The old rows and triangle numbers are of no use: the mesh needs a new place for them.
};

// `made` is null the first time. `changed` is what the caller says that changed, and counts only for NowAndThen.
ToMake WhatToMake(const Made* made, const Mesh& mesh, const BodyPart* part, const Layout& layout, Changes changes,
                  Groups changed);

// ---- What to draw ----

struct Draw
{
    bool strip = false;
    std::uint32_t firstNumber = 0; // In the buffer with triangle numbers.
    std::uint32_t numberCount = 0; // 0: there is nothing to draw.
    std::uint32_t firstRow = 0;    // The row that counts as vertex 0.
};

// firstRow and firstNumber: where the rows and the triangle numbers of this mesh begin in their buffers. The numbers
// themselves are copied to the second as they are.
Draw WhatToDraw(const Mesh& mesh, const BodyPart* part, std::uint32_t firstRow, std::uint32_t firstNumber);

} // namespace septim::geometry

#endif
