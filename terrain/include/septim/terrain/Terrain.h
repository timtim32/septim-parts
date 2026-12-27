// Answers for a point of the ground outdoors: in which cell it lies, how high and how steep the ground is there, of
// what kind, and whether there is water over it. Plain numbers in, plain numbers out.
//
//     Cell cell;
//     cell.heights = ...;         // 33 by 33, from the south to the north, in each row from the west to the east.
//     cell.quarters[0].layers.push_back({grass, shares});
//     Prepare(cell);              // Once, before the first question.
//     const Spot spot = SpotOf(x, y);
//     if (const Cell* its = MyCell(spot.cellX, spot.cellY))
//         const Ground ground = At(*its, spot);
//
// Lengths are game units, x goes east, y north and z up. Nothing here throws, and nothing is kept. A cell that is not
// changed any more can be asked from several threads.
#ifndef SEPTIM_TERRAIN_TERRAIN_H
#define SEPTIM_TERRAIN_TERRAIN_H

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace septim::terrain
{
constexpr float CELL = 4096;           // From the west of a cell to its east, and from its south to its north.
constexpr float SQUARE = 128;          // The same for a square, between four heights.
constexpr std::uint32_t SQUARES = 32;  // In a row of a cell,
constexpr std::uint32_t CORNERS = 33;  // and their corners. The last ones are the first of the next cell.
constexpr std::uint32_t QUARTER = 17;  // Corners in a row of a quarter. Those in the middle belong to two of them.
constexpr float NOTHING_THERE = -2048; // How high the ground is where the files have none.

// ---- How a square is cut ----

// Between four corners the ground is two flat triangles. A square is even when its column and its row, counted from 0
// in the cell, make an even number.
enum class Cuts : std::uint8_t
{
    ByTurns, // Like a chessboard: an even square from the south-west to the north-east, an odd one across that.
    AllSame, // Every square as an even one.
};

// The one place where it is chosen. In the game what one sees and the answers for a point go by turns, and what feet,
// things and arrows meet has all squares the same; so in every other square somebody stands a little over or under what
// he sees. [code], and the last one [measured]
constexpr Cuts IN_THE_PICTURE = Cuts::ByTurns;
constexpr Cuts UNDER_THE_FEET = Cuts::AllSame;
constexpr Cuts FOR_ANSWERS = Cuts::ByTurns;

constexpr bool FromSouthWest(Cuts cuts, std::uint32_t column, std::uint32_t row)
{
    return cuts == Cuts::AllSame || (column + row) % 2 == 0;
}

// Two triangles for each of `side` by `side` squares, from this column and row of the cell on. The numbers are of
// corners in a list of their own, side + 1 in a row, from the south-west on. Seen from above they run against the
// clock.
void Triangles(Cuts cuts, std::uint32_t column, std::uint32_t row, std::uint32_t side,
               std::vector<std::uint32_t>& corners);

// ---- A cell ----

struct Kind
{
    // Two with the same number here look the same, and then their shares count together. The game compares the names of
    // the files, capitals or not.
    std::uint32_t picture = 0;
    std::uint8_t material = 2; // Earth.
    std::uint32_t own = 0;     // For who asks.
};
struct Layer
{
    Kind kind;
    std::vector<float> shares; // QUARTER by QUARTER, from the south-west on. They need not make 1 together.
};
struct Quarter
{
    Kind lowest;
    std::vector<Layer> layers; // The first one lies lowest.
};
struct Cell
{
    std::vector<float> heights;      // CORNERS by CORNERS. Empty: flat, at NOTHING_THERE.
    std::array<Quarter, 4> quarters; // South-west, south-east, north-west, north-east.
    float water = 0;                 // How high it is, when there is any: see WaterOf.
    float deepest = NOTHING_THERE;   // The lowest corner. Prepare fills it in.
};

// Makes a cell ready: what looks the same comes together in the layer that lies lowest, and what looks as the lowest
// kind goes into that. A wrong number of heights or shares, or one that is no number, gives false; then that is as if
// it were not there, and all the rest holds.
bool Prepare(Cell& cell);

// Water is one flat height for a whole cell. There is some only when the lowest corner lies under it.
std::optional<float> WaterOf(const Cell& cell);

// ---- Answers ----

struct Spot
{
    std::int32_t cellX = 0, cellY = 0;
    float x = 0, y = 0; // In the cell, from its south-west corner.
};
// A point on a border belongs to the cell in the east or in the north. Nothing for what is no number, or farther out
// than there can be a cell.
std::optional<Spot> SpotOf(double x, double y);

struct Ground
{
    float height = NOTHING_THERE;
    float slope = 0;                  // In degrees: 0 is level.
    std::array<float, 3> up{0, 0, 1}; // Straight off the ground, of length 1.
    Kind kind;
};
// Of a cell that is prepared. Less than 1 behind a line between two squares the ground of the square before goes on, as
// in the game: that is less than 1 off in ordinary country.
Ground At(const Cell& cell, const Spot& spot, Cuts cuts = FOR_ANSWERS);
// Only the height.
float HeightAt(const Cell& cell, const Spot& spot, Cuts cuts = FOR_ANSWERS);
} // namespace septim::terrain

#endif
