// One draw is one complete order. This checks it, numbers equal settings, and says what a graphics card must be told
// anew. Nothing here talks to a card.
#ifndef SEPTIM_DRAWS_DRAWS_H
#define SEPTIM_DRAWS_DRAWS_H

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace septim::draws
{
constexpr std::uint32_t NONE = 0xFFFFFFFF;
constexpr std::uint32_t PLACES = 16; // Where a shader looks for pictures.

// The value of this pixel against the one it is held to: Below holds when that of the pixel is smaller.
enum class Compare : std::uint8_t
{
    Never,
    Below,
    Same,
    BelowOrSame,
    Above,
    Other,
    AboveOrSame,
    Always
};

// "New" is the colour that the shader gives, "there" the one already in the picture.
enum class Factor : std::uint8_t
{
    Zero,
    One,
    New,
    OneMinusNew,
    NewAlpha,
    OneMinusNewAlpha,
    There,
    OneMinusThere,
    ThereAlpha,
    OneMinusThereAlpha
};

enum class Join : std::uint8_t
{
    Add,
    NewMinusThere,
    ThereMinusNew,
    Smallest,
    Largest
};

struct Mix
{
    Factor forNew = Factor::One, forThere = Factor::Zero;
    Join join = Join::Add;
};

// Of a triangle. In front its corners run against the clock on the screen, also in a strip.
enum class Sides : std::uint8_t
{
    Front,
    Back,
    Both
};

enum Channels : std::uint8_t
{
    RED = 1,
    GREEN = 2,
    BLUE = 4,
    ALPHA = 8,
    COLOUR = 7,
    ALL = 15
};

// What to do with the number in the stencil.
enum class Mark : std::uint8_t
{
    Keep,
    Zero,
    Set,
    OneMore, // Up to 255.
    OneLess, // Down to 0.
    Turn,    // All bits.
    OneMoreRound,
    OneLessRound
};

struct Stencil
{
    bool on = false;
    Compare compare = Compare::Always; // The number below, held to what is there.
    std::uint8_t number = 0, reads = 255, writes = 255;
    Mark fails = Mark::Keep, passes = Mark::Keep;
    Mark behind = Mark::Keep; // The stencil test holds and that of depth does not.
};

// As it comes: a plain solid thing.
struct Settings
{
    bool mixes = false;
    Mix colour, alpha;
    bool testsDepth = true;
    Compare depth = Compare::BelowOrSame;
    bool writesDepth = true; // Never without the test.
    // For what is drawn on top of itself. Below 0 is nearer. Without the test they do not count.
    float movesDepth = 0;   // As a part of the whole range from 0 to 1,
    float movesBySlope = 0; // and so many times what the depth of the triangle changes over a pixel.
    Sides drawn = Sides::Front;
    bool mirrored = false; // The object is: its front and back have changed places.
    bool cutsOut = false;
    Compare alphaStays = Compare::Above; // Against the cut-off.
    std::uint8_t channels = ALL;
    Stencil stencil;
    bool cutByPlane = false;
};

enum class Reach : std::uint8_t
{
    Repeat,
    Edge
};

enum class Filter : std::uint8_t
{
    Off, // Only between sizes: the largest is read.
    Nearest,
    Linear
};

// How a picture is read.
struct Reading
{
    Reach across = Reach::Repeat, down = Reach::Repeat, deep = Reach::Repeat;
    Filter larger = Filter::Linear, smaller = Filter::Linear, between = Filter::Linear;
    float shift = 0; // Below 0 to larger sizes.
};

struct Picture
{
    std::uint8_t place = 0;
    std::uint32_t picture = NONE;
    std::uint32_t sizes = NONE; // How many it has. With one it is read without smaller sizes.
    Reading reading;
};

struct Rectangle
{
    std::uint32_t left = 0, top = 0, wide = 0, high = 0; // In pixels.
};

struct Mesh
{
    std::uint32_t mesh = NONE;
    bool strip = false;
    std::uint32_t corners = 0, first = 0;
    std::int32_t base = 0; // Added to every corner's number.
};

// Everything a draw needs. The numbers of shaders, pictures and meshes are the caller's.
struct Order
{
    std::uint32_t vertexShader = NONE, pixelShader = NONE;
    std::uint16_t reads = 0; // A bit for each place that the shaders read.
    Settings settings;
    std::uint32_t cutOff = 0; // 0 to 255: alpha is held to this / 255.
    const Picture* pictures = nullptr;
    std::uint32_t pictureCount = 0; // Pictures at places that the shaders do not read do not count.
    Mesh mesh;
    bool cuts = false;
    Rectangle cut; // Inside the whole picture, not the window.
    std::uint32_t counter = NONE; // Where to count the pixels that pass the depth test.
};

// What a pass leaves of what was in a picture. `Free`: every pixel is drawn, so the card need not keep it.
enum class Before : std::uint8_t
{
    Keep,
    Clear,
    Free
};

// Draws into the same picture, depth picture and window.
struct Pass
{
    std::uint32_t picture = NONE, depthPicture = NONE;
    Rectangle window; // Clearing touches only this.
    Before colour = Before::Keep, depth = Before::Keep, stencil = Before::Keep;
    float clearColour[4] = {0, 0, 0, 0};
    float clearDepth = 1;
    std::uint8_t clearStencil = 0;
};

// The window as the card wants it: half a pixel to the right and down.
struct View
{
    float left, top, wide, high;
};
View ViewOf(const Rectangle& window) noexcept;

enum Part : std::uint8_t
{
    SHADERS = 1,
    SETTINGS = 2,
    CUT_OFF = 4,
    MESH = 8,
    CUT = 16
};

struct Told
{
    std::uint32_t settings = NONE;  // The number of its settings.
    std::uint8_t anew = 0;          // Parts that the card does not have yet.
    std::uint16_t newPictures = 0;  // The places where it does not have the picture or the way of reading yet.
    std::uint32_t pictures[PLACES]; // Only for places that are read.
    std::uint32_t readings[PLACES]; // The numbers of the ways of reading; also only for those.
};

// The draws in the order in which they come, and all different settings so far. The numbers count from 0 and stay. For
// one thread at a time.
class Draws
{
public:
    // The same picture, depth picture and window as before, and nothing cleared: then the pass just goes on, and this
    // gives false.
    bool Begin(const Pass& pass) noexcept;

    // False with a message for an order that cannot be right, and without one when there is no memory. Then it counts
    // as never given.
    bool Add(const Order& order, Told& told, std::string& error) noexcept;

    // The card has forgotten everything, as at the start of a pass.
    void Forget() noexcept { card = Card(); }

    // All different ones. What does not count in them has its first value: the factors without mixing, for instance.
    const std::vector<Settings>& AllSettings() const noexcept { return settings; }
    const std::vector<Reading>& AllReadings() const noexcept { return readings; }

private:
    struct Key
    {
        std::uint64_t a = 0, b = 0, c = 0;
        bool operator==(const Key& other) const { return a == other.a && b == other.b && c == other.c; }
    };
    struct Mixed
    {
        std::size_t operator()(const Key& key) const noexcept;
    };
    using Numbers = std::unordered_map<Key, std::uint32_t, Mixed>;

    std::uint32_t NumberOf(const Settings& plain, const Key& key);
    std::uint32_t NumberOf(const Reading& plain, const Key& key, std::uint32_t place);

    std::vector<Settings> settings;
    std::vector<Reading> readings;
    Numbers settingNumbers, readingNumbers;

    // The last ones that were asked for: mostly it is the same again.
    struct Last
    {
        Key key;
        std::uint32_t number = NONE;
    };
    Last lastSettings, lastReadings[PLACES];

    // What the card has now, in this pass. `parts` says which of the rest counts.
    struct Card
    {
        std::uint8_t parts = 0;
        std::uint32_t vertexShader = NONE, pixelShader = NONE, settings = NONE, cutOff = 0, mesh = NONE;
        bool cuts = false;
        Rectangle cut;
        std::uint16_t places = 0; // Of these the two below count.
        std::uint32_t pictures[PLACES] = {}, readings[PLACES] = {};
    };
    Card card;
    Pass pass;
    bool begun = false;
};
} // namespace septim::draws

#endif
