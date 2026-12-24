// What a program gives to the shaders in shadows/shaders: the numbers of a draw, the rows of bones, the cut-off of
// holes and the place in the picture. Nothing here talks to a graphics card. A program in C++14 can read this header.
#ifndef SEPTIM_SHADOWS_SHADOWS_H
#define SEPTIM_SHADOWS_SHADOWS_H

#include <cstddef>
#include <cstdint>

namespace septim
{
namespace shadows
{
enum class Shape : std::uint8_t
{
    Solid,    // solid.vert
    Holes,    // holes.vert, holes.frag
    Body,     // body.vert
    BodyHoles // body_holes.vert, holes.frag
};

// ---- Where the shaders look ----

// The locations of what a corner brings along, and how it is stored.
constexpr std::uint32_t PLACE = 0;         // Three floats. All shapes.
constexpr std::uint32_t PICTURE_PLACE = 1; // Two floats. With holes.
constexpr std::uint32_t WEIGHTS = 2;       // Three floats, or bytes of which 255 is 1. Bodies.
constexpr std::uint32_t BONE_NUMBERS = 3;  // Four whole numbers of a byte. Bodies.

// Descriptor sets, each with one thing at binding 0.
constexpr std::uint32_t BONES_SET = 0;   // A storage buffer with the bone rows of the frame. Bodies.
constexpr std::uint32_t PICTURE_SET = 1; // The colour picture with its sampler. With holes.

constexpr std::uint32_t ONLY_THE_SAME = 0; // The number of the constant in holes.frag.

// ---- The numbers of a draw ----

// Push constants, for both halves. One layout serves all shapes, so nothing has to be bound again between them.
struct Numbers
{
    float toScreen[4][4];       // Row by row. For the sun the last row is 0, 0, 0, 1.
    float cutOff;               // From CutOffFor.
    std::uint32_t firstBoneRow; // From BoneRows::Put.
};
static_assert(sizeof(Numbers) == 72, "the shaders count on this");

// How many bytes of Numbers a shape reads. The rest need not be given.
constexpr std::uint32_t BytesOf(Shape shape) { return shape == Shape::Solid ? 64 : shape == Shape::Holes ? 68 : 72; }

// ---- Holes ----

enum class Test : std::uint8_t
{
    Above,
    AtOrAbove,
    Same
};

enum class Kept : std::uint8_t
{
    Nothing,    // Leave the draw out.
    Everything, // Draw it as a solid thing.
    Holes,
    HolesSame // With ONLY_THE_SAME.
};

struct CutOff
{
    Kept kept;
    float number; // For Numbers.
};

// The cut-off as the game gives it, 0 to 255. The number lies a little beside a whole step of alpha, so that a picture
// with exactly that alpha gives the same on every card.
CutOff CutOffFor(Test test, std::uint8_t value) noexcept;

// ---- Bodies ----

constexpr std::uint32_t MOST_BONES = 18; // In one draw.
constexpr std::uint32_t BONE_BYTES = 48; // Three rows of four floats; the fourth holds the move.
constexpr std::uint32_t NONE = 0xFFFFFFFF;

// Puts the bones of the bodies of a frame behind each other in memory of the caller. That may be memory of the card: it
// is written once, in rising order, and never read. For one thread at a time.
class BoneRows
{
public:
    // The memory must begin where the storage buffer is bound.
    BoneRows(void* memory, std::size_t bytes) noexcept;

    // The number for Numbers::firstBoneRow. It is the same for a body in every map, so put its bones only once. NONE,
    // with nothing written, when it does not fit, or without bones or with more than MOST_BONES. Bone numbers in the
    // mesh must be below `bones`: the shader does not look.
    std::uint32_t Put(const float* rows, std::uint32_t bones) noexcept;

    std::size_t BytesUsed() const noexcept { return used; }

private:
    unsigned char* data;
    std::size_t size, used = 0;
};

// ---- The place in the picture ----

// In the order of VkViewport.
struct Viewport
{
    float x, y, width, height, nearest, farthest;
};

// For a map, or a rectangle of a larger picture. The picture lies half a pixel to the right and down, and up is up. Set
// the scissor to the rectangle itself, or the half pixel lands in what lies beside it.
Viewport ViewportFor(std::int32_t x, std::int32_t y, std::uint32_t width, std::uint32_t height) noexcept;
} // namespace shadows
} // namespace septim

#endif
