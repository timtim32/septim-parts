// Reads the four kinds of face files from their bytes. Nothing is kept between two calls and nothing points into the
// bytes afterwards, so any number of threads may read at once, and any number may look at what was read. A program in
// C++14 can read this header.
#ifndef SEPTIM_FACES_FILES_H
#define SEPTIM_FACES_FILES_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace septim
{
namespace faces
{
// ---- Shape (.egm) ----

// Directions in which the points of a head can be pushed: first the even ones, then the uneven ones.
struct ShapeFile
{
    std::uint32_t points = 0;
    std::uint32_t even = 0, uneven = 0;
    std::uint32_t key = 0;
    std::vector<float> scales;       // One for each direction.
    std::vector<std::int16_t> steps; // For each direction, for each point: x, y, z.
};

// ---- Colour (.egt) ----

// The game never asks for more directions than this, so by default no more are kept.
constexpr std::uint32_t COLOUR_DIRECTIONS = 30;

struct ColourFile
{
    std::uint32_t rows = 0, columns = 0;
    std::uint32_t even = 0, uneven = 0; // As in the file, also when fewer are kept.
    std::uint32_t key = 0;
    std::vector<float> scales;        // One for each direction that is kept: the first ones, the even ones in front.
    std::vector<std::int8_t> colours; // For each of those three pictures: red, green, blue. The top row comes first.
};

// ---- Movements (.tri) ----

// Every point goes some way.
struct Difference
{
    std::string name; // As it stands in the file. The game does not look at capitals.
    float scale = 0;
};

// Some points go to a place of their own.
struct Position
{
    std::string name;
    std::uint32_t first = 0; // Its first extra point, counted from the first point of the model.
    std::uint32_t count = 0; // How many points move, and so how many extra points it has.
};

struct MovementFile
{
    std::uint32_t points = 0;  // Of the model. When the model has another number, do not use the file.
    std::vector<float> places; // x, y, z of the points at rest, and behind those of the extra points.
    std::vector<Difference> differences;
    std::vector<std::int16_t> steps; // For each difference, for each point of the model: x, y, z.
    std::vector<Position> positions;
    std::vector<std::uint32_t>
        which; // For each extra point, the point that goes there. It may name one that is not there.
};

// ---- Control (.ctl) ----

struct Sliders
{
    std::uint32_t numbers = 0;      // How long a direction is.
    std::vector<std::string> names; // One for each slider.
    std::vector<float> directions;  // One after another.
};

struct Trait
{
    std::vector<float> direction;
    float base = 0; // The value for a face of nothing but zeros.
};

// Age and man/woman, for the shape or for the colour.
struct Traits
{
    Trait age;    // In years.
    Trait gender; // Around 0. Lower is more like a man.
};

struct ControlFile
{
    std::uint32_t shapeKey = 0, colourKey = 0;
    Sliders shape, colour;           // The even ones.
    std::uint32_t unevenSliders = 0; // How many the uneven shape has.
    Traits shapeTraits, colourTraits;
};

// ---- Reading ----

// Each gives false for a file that cannot be used. Then `error` says why, and `file` is as empty as a new one. A size
// in the file is held against the length of the file before any memory is asked for.
bool Read(const std::uint8_t* bytes, std::size_t size, ShapeFile& file, std::string& error) noexcept;
bool Read(const std::uint8_t* bytes, std::size_t size, ColourFile& file, std::string& error,
          std::uint32_t keep = COLOUR_DIRECTIONS) noexcept;
bool Read(const std::uint8_t* bytes, std::size_t size, MovementFile& file, std::string& error) noexcept;
bool Read(const std::uint8_t* bytes, std::size_t size, ControlFile& file, std::string& error) noexcept;
} // namespace faces
} // namespace septim

#endif
