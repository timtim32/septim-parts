// What a program gives to the shaders in water/shaders, that make the waves and the rings of water anew for each
// picture. Nothing here talks to a graphics card. A program in C++14 can read this header.
#ifndef SEPTIM_WATER_WATER_H
#define SEPTIM_WATER_WATER_H

#include <cstddef>
#include <cstdint>

namespace septim
{
namespace water
{
// Descriptor sets: the rows of the frame, and the pictures that a pass reads.
constexpr std::uint32_t ROWS_SET = 0, PICTURES_SET = 1;

// Game units that a picture of waves or rain is wide, whatever its number of dots: three fit one piece of land.
constexpr float WAVES_SIZE = 4096.0f / 3.0f;

// ---- Waves ----

struct Wind
{
    float speed = 5;       // 0 is no waves.
    float direction = 100; // Where the waves run to, in degrees from +y over +x.
    float height = 0.15f;
};

constexpr std::uint32_t MOST_WAVES = 32; // So many lengths of a wave at most go in a picture.
constexpr std::uint32_t ACROSS_HEIGHT = 2 * MOST_WAVES + 1;
constexpr std::uint32_t WAVE_ROWS = ACROSS_HEIGHT * (MOST_WAVES + 1); // Rows of four floats.
// Of the fixed sets of chance numbers this one looks right in every wind of the game, for long waves and short ones.
constexpr std::uint32_t CHANCE = 3729;

// How strong each wave is, for waves_across.frag. Only once for each other wind; the same one gives the same rows.
void WaveRows(const Wind& wind, float (*rows)[4], std::uint32_t chance = CHANCE);

// Where the waves are in their time, 0 to 1. After nine hours at pace 0.7 they begin again, and nobody sees it.
class WaveTime
{
public:
    void Go(double seconds, float pace);
    float Now() const { return static_cast<float>(now); }

private:
    double now = 0;
};

// Push constants of waves_across.frag. It draws into a picture of `dots` x ACROSS_HEIGHT with two floats per dot.
struct Across
{
    std::uint32_t firstRow;
    std::uint32_t dots; // Of the picture of waves, in each direction: 128, or 256.
    float now;          // Of WaveTime.
};

// Push constants of waves.frag, which makes the picture of waves from that.
struct Waves
{
    std::uint32_t dots;
};

// ---- Rings ----

constexpr std::uint32_t RINGS_DOTS = 256;                        // Of a sheet of heights, in each direction.
constexpr float WADING_SIZE = 1024.0f;                           // Game units that the sheet of who wades is wide.
constexpr float RAIN_STEPS = 40.0f, WADING_STEPS = 30.0f;        // In a second.
constexpr std::uint32_t MOST_STEPS = 8, MOST_DROPS_IN_STEP = 32; // For one picture, and for one step.

struct RingKind
{
    float pull = 0.1f, speedToHeight = 0.6f, left = 0.985f;
    float show = 2;     // How strong they show.
    float drop = 0.01f; // A drop of rain, from its middle to its sides, as a share of half the sheet.
};

// How many steps are due. They go by time, not by pictures.
class StepTime
{
public:
    explicit StepTime(float stepsInSecond) : each(stepsInSecond) {}
    std::uint32_t Go(double seconds); // At most MOST_STEPS: what is more is forgotten.

private:
    double each, due = 0;
};

// Something that presses on the sheet: a row for rings_step.frag, in dots. A drop begins and ends at the same place.
// The strip of who wades has straight ends; without any length it is round.
struct Press
{
    float from[2], to[2];
};

// The drops of rain for one step.
class Rain
{
public:
    explicit Rain(std::uint64_t chance = 1) : state(chance) {}
    std::uint32_t Step(float dropsInSecond, Press (&drops)[MOST_DROPS_IN_STEP]);

private:
    std::uint64_t state;
    double due = 0;
};
// Drops in a second on the whole sheet, and less in the same share while rain comes up or goes. The rain that was
// recorded in the game looks like RECORDED_RAIN: everyone who stood in the water there added drops.
constexpr float FULL_RAIN = 266, THUNDER_RAIN = 224, RECORDED_RAIN = 1200;

constexpr float WADING_LINE = 1.9f; // Dots to each side of the way of who wades, for every kind of water.
// Dots that the strip goes at least, across or down, whichever is more. A shorter one can lie between the dots and
// press nothing; a longer one makes the rings of somebody slow too strong.
constexpr float SHORTEST_LINE = 0.5f;

// Push constants of rings_step.frag. It reads one sheet and draws the next: height and speed, two floats per dot.
struct Step
{
    float pull, speedToHeight, left;
    float size;     // In dots, from the middle of a drop or a line to its side.
    float moved[2]; // Of who wades, in dots and parts of them. 0 for rain, and when nobody went on.
    float height;   // What a drop or a line makes of the height. The speed there becomes 0.
    std::uint32_t firstRow, presses;
};
Step RainStep(const RingKind& kind, std::uint32_t firstRow, std::uint32_t drops);
Step WadingStep(const RingKind& kind, std::uint32_t firstRow, std::uint32_t lines); // `moved` is up to you.

// Somebody who wades. They are always exactly in the middle of their sheet. It goes along by parts of a dot, and that
// makes the older rings a little softer at each step.
class Wader
{
public:
    // Before a step, with where they are now. True when they went on: then `line` is what they press in this step, over
    // the last half of the way. `stepsLeft`: how many steps this picture still has, this one too; each takes its part
    // of the way. With 1 the step takes all of it, and those after it are given no line and no `moved`. Somebody new,
    // or far away at once, begins with an empty sheet: `moved` is then larger than the sheet.
    bool Go(double x, double y, Press& line, float (&moved)[2], std::uint32_t stepsLeft = 1);
    double Middle(int axis) const { return middle[axis]; } // Of the sheet, in the world.

private:
    double middle[2] = {};
    bool known = false;
};

// Push constants of rings.frag, which makes the picture that leans from a sheet: rain over the picture of waves, or,
// compiled with -DWADING, the rings of who wades alone.
struct Rings
{
    float show;
    float share; // Of the rings: 0 is waves only, 1 in full rain. Not read for who wades.
};

static_assert(offsetof(Step, moved) == 16 && offsetof(Step, height) == 24, "the shader counts on this");
static_assert(sizeof(Across) == 12 && sizeof(Waves) == 4 && sizeof(Step) == 36 && sizeof(Rings) == 8,
              "the shaders count on this");
} // namespace water
} // namespace septim

#endif
