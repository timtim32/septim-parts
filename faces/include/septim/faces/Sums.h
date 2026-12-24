// What is worked out with the face files and the numbers of a person. Nothing here asks for memory, keeps anything
// between two calls or changes what was read. A program in C++14 can read this header.
#ifndef SEPTIM_FACES_SUMS_H
#define SEPTIM_FACES_SUMS_H

#include "septim/faces/Files.h"

namespace septim
{
namespace faces
{
// Some of the numbers of a person: the even shape, the uneven shape or the colour.
struct Row
{
    const float* numbers = nullptr;
    std::size_t count = 0;
};

// ---- Shape and colour ----

// Moves `count` points, x, y and z one after another, to a person's shape. False, and nothing moved, when the person
// has fewer numbers than the file has directions, or the file has fewer points. Without a file nothing has to move, and
// that is true. The extra points of a movement file go behind those of the model.
bool MoveToShape(const ShapeFile* file, Row even, Row uneven, float* points, std::size_t count) noexcept;

// Makes the picture that colours a head: red, green, blue and 127, the top row first. `most` is how many directions
// join in, 0 for COLOUR_DIRECTIONS. False, and nothing written, when there is no file or it has no even directions or
// no places, when the person has fewer numbers than the file has directions, when the file has uneven ones, when more
// directions are asked for than were kept, or when `room` is less than rows x columns x 4 bytes.
bool MakeColours(const ColourFile* file, Row colour, std::uint32_t most, std::uint8_t* rgba, std::size_t room) noexcept;

// ---- Movements, every frame ----

// Nothing moves unless `strength` is above 0 and not above 1. `count` is how many points there are; a movement number
// that the file does not have moves nothing.
void AddDifference(const MovementFile& file, std::size_t difference, float strength, float* points,
                   std::size_t count) noexcept;

// `rest` has the points of the model and the extra points, file.places.size() numbers, with the person's shape and
// before any movement of this frame. Nothing moves when `restCount`, in points, is less than that.
void AddPosition(const MovementFile& file, std::size_t position, float strength, const float* rest,
                 std::size_t restCount, float* points, std::size_t count) noexcept;

// ---- Sliders ----

// 0 for a slider that is not there, or when the person has too few numbers. Setting it then changes nothing.
float ValueOf(const Sliders& sliders, std::size_t slider, Row person) noexcept;
void SetSlider(const Sliders& sliders, std::size_t slider, float wanted, float* person, std::size_t count) noexcept;

// ---- Age and man/woman ----

constexpr float YOUNGEST = 15, OLDEST = 65;
constexpr float MOST_MAN = -4, MOST_WOMAN = 4;

// The base alone when the person has too few numbers.
float ValueOf(const Trait& trait, Row person) noexcept;

// Both together, as their directions overlap, and each held to its limits. To change only one, give the other its
// present value. Nothing changes when the two directions are the same, or when a number is not a number.
void SetTraits(const Traits& traits, float age, float gender, float* person, std::size_t count) noexcept;

// ---- A chance face ----

struct Chance
{
    std::uint32_t (*next)(void* source) = nullptr; // 32 bits of chance at every call.
    void* source = nullptr;
};

// Every number + a number from the normal distribution x strength x 1.5. The game's strength is 0.5.
void AddChance(Chance chance, float strength, float* person, std::size_t count) noexcept;
} // namespace faces
} // namespace septim

#endif
