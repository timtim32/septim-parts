// What a program gives to the shaders in after-effects/shaders, and what moves on from one picture to the next. Nothing
// here talks to a graphics card. A program in C++14 can read this header.
#ifndef SEPTIM_AFTER_EFFECTS_AFTEREFFECTS_H
#define SEPTIM_AFTER_EFFECTS_AFTEREFFECTS_H

#include <cstdint>

namespace septim
{
namespace after_effects
{
// Every step has its pictures in this descriptor set, each with its sampler: smooth, and its edge goes on.
constexpr std::uint32_t PICTURES_SET = 1;
constexpr std::uint32_t PICTURE = 0; // What the step before it made. The other bindings stand with each step below.

// The small picture has this many pixels across and down, whatever the shape of the screen. It may have more; see
// SetGlow.
constexpr std::uint32_t SMALL = 256;
// The average is taken of a picture of this size, that is made of the small one.
constexpr std::uint32_t SMALLEST = 16;

// ---- The push constants of each step, for the pixel half ----

// All of them begin with this. Which place of the picture a pixel is: `begin`, and `pixel` for each pixel from the left
// and from the top.
struct Where
{
    float begin[2] = {0, 0};
    float pixel[2] = {0, 0};

    Where() = default;
    // Of what is drawn in this step, not of the picture that it reads.
    Where(std::uint32_t width, std::uint32_t height) noexcept
        : pixel{1 / static_cast<float>(width), 1 / static_cast<float>(height)}
    {
    }
};
static_assert(sizeof(Where) == 16, "the shaders count on this");
// It is all that night_sight.frag, smaller.frag, older_glow.frag (1: the glow) and local_map.frag (1: the picture for
// the lines, 2: paper) want.

// average.frag. 1: the average that came out last time.
struct AverageNumbers
{
    Where where{1, 1};
    float left = 0;    // AverageLeft, or 0 for the first picture.
    float size = 1;    // The small picture that it reads has so many pixels across and down, in the corner where the
                       // picture that holds them begins. 16 is quick, and far more than that is slow.
    float longest = 1; // The average is held no longer than this, as an arrow. A number of the weather; 0 and less
                       // count as 1.
};
static_assert(sizeof(AverageNumbers) == 28, "the shaders count on this");

// brightness.frag. 1: the average, 2: the glow, with -DGLOW.
struct BrightnessNumbers
{
    Where where;
    float upTo = 1; // Eye::upTo.
};
static_assert(sizeof(BrightnessNumbers) == 20, "the shaders count on this");

// bright_part.frag, and smaller.frag with -DBRIGHT.
struct BrightPartNumbers
{
    Where where;
    float limit = 0, times = 1; // SetBrightPart.
};
static_assert(sizeof(BrightPartNumbers) == 24, "the shaders count on this");

// bright_part.frag with -DOLDER.
struct OlderBrightPartNumbers
{
    Where where;
    float more = 1; // From 1 to 3: see Rise.
};
static_assert(sizeof(OlderBrightPartNumbers) == 20, "the shaders count on this");

// blur.frag, from SetGlow, SetOlderBlur or SetHitBlur. Draw it with Across(), and what comes out once more with Down().
struct Blur
{
    static constexpr std::uint32_t MOST_PAIRS = 12;
    Where where;
    float way[2] = {1, 0};
    float middle = 1; // How much the pixel itself counts.
    std::uint32_t count = 0;
    float pairs[MOST_PAIRS][2] =
        {}; // To both sides: how far, as a share of the picture, and how much each side counts.

    Blur Across() const noexcept { return Along(1, 0); }
    Blur Down() const noexcept { return Along(0, 1); }

private:
    Blur Along(float x, float y) const noexcept
    {
        Blur blur = *this;
        blur.way[0] = x;
        blur.way[1] = y;
        return blur;
    }
};
static_assert(sizeof(Blur) == 128, "the shaders count on this");

// hit.frag. 1: the blurred picture.
struct HitNumbers
{
    Where where;
    float shift[2] = {0, 0}; // SetHit, as the next.
    float blur = 0;
};
static_assert(sizeof(HitNumbers) == 28, "the shaders count on this");

// menu.frag.
struct MenuNumbers
{
    Where where;
    float share = 1; // 0 when the menu starts to open, 1 when it is open.
};
static_assert(sizeof(MenuNumbers) == 20, "the shaders count on this");

// ---- Brightness and the glow of the game ----

// The numbers of the game. Inside is every place of its own behind a door, also one that shows a sky.
struct Eye
{
    float upTo;  // A picture is not made darker up to this sum of its average.
    float left;  // Of the way to a new average this is left after 1/15 second.
    float limit; // Of the glow: what lies above it,
    float times; // times this.
    float reach; // How far one blur goes, in pixels of a small picture of SMALL,
    int rounds;  // and how often it is done.
};
constexpr Eye OUTSIDE = {1.2f, 0.7f, 0.35f, 1.5f, 4, 2};
constexpr Eye INSIDE = {1.0f, 0.5f, 0.225f, 2.25f, 7, 1};

// How much of the old average is left after a picture that took so long. More than 1/15 second counts as that, and less
// than 0 as 0. While a menu stops the time, leave the step out.
float AverageLeft(const Eye& eye, float seconds) noexcept;

// `more` is 1, but for a vampire in the sun: see Rise.
void SetBrightPart(BrightPartNumbers& numbers, const Eye& eye, float more = 1) noexcept;

// The blur of the glow. A small picture of `size` pixels, SMALL to 3 * SMALL, gets a spot of the same width on the
// screen. False, with nothing written, with another size.
bool SetGlow(Blur& blur, const Eye& eye, std::uint32_t size = SMALL) noexcept;

// The number `more` of a glow: up by 1 in a second while a vampire burns in the sun, and back as fast. `most`: 2, and 3
// for the older glow.
float Rise(float more, bool burns, float seconds, float most = 2) noexcept;

// The blur of the older glow, and the one after a hit. In shares of the picture, so for a small picture of any size.
// Together they count less than 1, so the picture gets darker: that must stay so.
void SetOlderBlur(Blur& blur) noexcept;
void SetHitBlur(Blur& blur) noexcept;

// ---- After a hit ----

struct Hit
{
    float shift = 0; // Of the double picture, as a share of the picture.
    float blur = 0;  // Toward the edges.

    // A new hit. The larger shift counts, and the blur of the new one, also when it is less.
    void Take(const Hit& blow) noexcept
    {
        shift = blow.shift > shift ? blow.shift : shift;
        blur = blow.blur;
    }
    // Not while a menu stops the time. When a talk begins, all is gone at once: make a new one.
    void Pass(float seconds) noexcept;
    // Without it leave the step out, with its small picture and its blur.
    bool On() const noexcept { return shift > 0 || blur > 0; }
};
constexpr Hit BY_WEAPON = {0.005f, 1.0f};
constexpr Hit BLOCKED = {0.001f, 0.3f};
constexpr Hit PAIN = {0.0075f, 1.05f}; // That has a blur of its own.
// So many units away. Nothing, which is not to be given to Take, from more than 5000 on.
Hit HitByExplosion(float away) noexcept;

// `turned`: the way of the double picture in degrees, 0 is down and 90 to the right. It goes round once in an hour of
// the game's day.
void SetHit(HitNumbers& numbers, const Hit& hit, float turned) noexcept;
} // namespace after_effects
} // namespace septim

#endif
