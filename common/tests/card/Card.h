// Draws with any shaders on a graphics card, without a window, for tests and tools. It knows nothing of what it draws.
#ifndef SEPTIM_CARD_H
#define SEPTIM_CARD_H

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace card
{
enum class Kind
{
    Bytes,  // Red, green, blue, alpha, one byte each.
    Floats, // The same as floats. Read without smoothing, unless `smooth` says so.
    Dxt1,
    Dxt3,
    Dxt5
};

struct Picture
{
    Kind kind = Kind::Bytes;
    std::uint32_t width = 0, height = 0, levels = 1;
    std::vector<std::uint8_t> bytes; // All levels behind each other.
    float onEdge = 1;                // Samples for a surface seen on edge.
    bool smooth = false;
    bool repeats = true; // In both directions. Otherwise its edge goes on.
    bool cube = false;   // Six times the same, for the sides of a cube.
};

// Four numbers each.
constexpr std::uint32_t WHOLE_BYTES = 0; // Whole numbers of a byte.
constexpr std::uint32_t SIGNED_16 = 5;   // -1 to 1 in 16 bits.
constexpr std::uint32_t PARTS_16 = 6;    // 0 to 1 in 16 bits.
constexpr std::uint32_t SIGNED_8 = 7;    // -1 to 1 in a byte.

struct Value
{
    std::uint32_t location, floats, offset; // How many floats, or one of these:
};

struct Mesh
{
    std::vector<std::uint8_t> rows;
    std::uint32_t rowBytes = 0;
    std::vector<Value> values;
    std::vector<std::uint16_t> triangles;
    bool strip = false;
    std::uint32_t Rows() const { return static_cast<std::uint32_t>(rows.size() / rowBytes); }
};

// How a draw is laid over what is there.
enum class Laid
{
    Covers,
    Adds,
    Mixes,       // By its alpha.
    AddsByAlpha, // Its colour times its alpha.
    Brightest,   // The brighter of the two, for each colour.
    Darkens      // What is there times (its colour, and 1 less its alpha).
};

struct Draw
{
    std::string vertex, pixel;  // Names of compiled shaders. Without a pixel half only the depth counts.
    std::uint32_t constant = 0; // For constant 0 of the pixel half, when it has one.
    const Mesh* mesh = nullptr;
    const Mesh* copies = nullptr;      // Draws the mesh once for each row of this one, that has no triangles.
    std::vector<std::uint8_t> numbers; // Push constants, at most 128 bytes.
    std::vector<float> rows;           // The storage buffer of set 0.
    const std::vector<float>* sharedRows = nullptr; // Instead of `rows`: one buffer for all draws that name the same.
    std::vector<const Picture*> pictures;           // The bindings of set 1; null where nothing is.
    bool oneSampler = false; // Binding 0 of set 1 is a sampler, that of the first picture, and the pictures have none
                             // of their own. They begin at binding 1.
    Laid laid = Laid::Covers;
    bool backs = true; // Triangles whose corners run with the clock are drawn too.
    bool writesDepth = true;
    bool points = false; // Each corner as one pixel, instead of triangles. For a "seen_" vertex half.
};

struct Rectangle
{
    std::int32_t x = 0, y = 0;
    std::uint32_t width = 0, height = 0;
};

// Nanoseconds.
struct Spent
{
    double card = 0;
    double processor = 0; // To write the commands down and hand them over.
};

class Card
{
public:
    // Nothing, with a reason, when there is no card. The folder holds the compiled shaders.
    static std::unique_ptr<Card> Find(const std::string& folder, std::string& error);
    virtual ~Card() = default;
    virtual std::string Name() const = 0;

    // Draws into a rectangle of an empty picture of width x height, half a pixel to the right and down, and gives that
    // whole picture back, from the top. Depth: 1 is empty. Colour: red, green, blue as floats, -1 where nothing was
    // drawn; without `colour` there is no colour picture at all. Draws that add or mix start from black. `alpha`: what
    // the pixel half gave for it. `ground`: the picture begins with this in red, green and blue instead, and comes back
    // as it is: for what is drawn at the far end, where the depth does not tell what was drawn.
    virtual bool Render(std::uint32_t width, std::uint32_t height, const Rectangle& to, const std::vector<Draw>& draws,
                        std::vector<float>* colour, std::vector<float>& depth, std::string& error,
                        std::vector<float>* alpha = nullptr, const float* ground = nullptr) = 0;

    // What a "seen_" vertex half wrote down: `floats` numbers for each row of the mesh, and all that for each copy.
    virtual bool Corners(const Draw& draw, std::uint32_t floats, std::vector<float>& seen, std::string& error) = 0;

    // The time on the card for one draw, in nanoseconds: many of it in one pass, less an empty pass. With colour each
    // one is added to what is there, so that the card cannot leave out what lies behind.
    virtual bool Time(std::uint32_t width, std::uint32_t height, const Draw& draw, bool colour, double& nanoseconds,
                      std::string& error) = 0;

    // The time for all these draws together in one pass, with colour, less an empty pass. They are laid as they say,
    // and a pipeline is only set when it is another one than that of the draw before.
    virtual bool TimeAll(std::uint32_t width, std::uint32_t height, const std::vector<Draw>& draws, Spent& spent,
                         std::string& error) = 0;
};
} // namespace card

#endif
