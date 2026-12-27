// The shadow of a person or animal, thrown by a lamp of his own that stands close to him: who has one, where that lamp
// stands, and what the shaders person.vert, person.frag and veil.frag want to know. See "The shadow of a person" in
// README.md. Nothing here talks to a graphics card. A program in C++14 can read this header.
//
// All places and ways are along the axes of the world, less one origin that the program chooses; the third is up. Take
// the eye as the origin: far from the middle of the world single floats are too coarse.
#ifndef SEPTIM_SHADOWS_PEOPLE_H
#define SEPTIM_SHADOWS_PEOPLE_H

#include "septim/shadows/Shadows.h"

namespace septim
{
namespace shadows
{
// ---- Who has a shadow, and from where ----

struct Person
{
    std::uint64_t id; // The same in every frame, and of nobody else.
    float middle[3];  // Of a box around his body as he stands, sits or lies now, along the axes of the world.
    float half[3];    // Half the sides of that box.
    float round;      // A ball around the middle that holds all that is drawn of him, weapon too. 0: made from the box.
    bool player;      // Goes before all others.
    bool throws;      // False for who is invisible, a ghost, or rides: then what he has fades away.
};

struct PullingLamp
{
    float place[3];
    float reach;
    float colour[3];
};

struct Around
{
    float eye[3];
    float player[3];    // The middle of his body, also when he is not drawn.
    float toSun[3];     // The way toward the sun or the moon; indoors against the way that the light of the room goes.
    float sunColour[3]; // Of that light. Black is fine.
    const PullingLamp* lamps; // Those that may reach somebody. The others do no harm.
    std::size_t lampCount;
};

constexpr std::uint32_t MOST_THROWN = 10; // At a time, as in the menu of the game.
constexpr std::uint32_t MOST_SLOTS = 20;  // With those that are fading away.
constexpr unsigned USUAL_OUTDOORS = 2, USUAL_INDOORS = 4;

// A shadow to draw.
struct Thrown
{
    std::uint64_t id;
    std::uint32_t person; // Which one of the list.
    std::uint32_t slot;   // Below MOST_SLOTS, and his own as long as he has a shadow: for his two pictures.
    float strength;       // The most that he takes from the light. 0: too far away, nothing to draw.
    float lamp[3];
    float toMiddle[3]; // The way from the lamp to the middle of his body, 1 long.
    float away;        // How far that is.
    float reach;       // Of the lamp. Behind that nothing gets darker.
    float round;       // Of the ball around his middle that the outline holds.
};

// Toward which light his lamp stands, 1 long, and how much that light counts, 0.8 to 1.
struct Pull
{
    float way[3];
    float counts;
};
Pull PullOn(const Person& person, const Around& around) noexcept;

// Half the longest side of his box.
float SizeOf(const Person& person) noexcept;

// How much of the shadow is left, by the way from the eye to the lamp: 1 to 0.
float LeftAt(float size, float eyeToLamp) noexcept;

// Remembers who has a shadow. One for each eye that looks at the world. It takes no memory.
class Throwers
{
public:
    // Once for each frame. `most`: 0 to MOST_THROWN; 0 ends all shadows at once. The player goes first, then who is
    // nearest to him. `seconds` went by since the last call: a shadow comes in one second and goes in one. Give 1 for
    // the first frame of a place, and all stand there at once. Who is not in the list any more has no shadow left.
    // Gives how many stand in `to`, first the chosen in their order and then who fades away.
    std::uint32_t Choose(const Person* people, std::size_t count, const Around& around, unsigned most, float seconds,
                         Thrown (&to)[MOST_SLOTS]) noexcept;

private:
    struct Kept
    {
        std::uint64_t id;
        float there; // 0 to 1. Below 0: this slot is free.
        float way[3];
    };
    Kept kept[MOST_SLOTS];
    bool begun = false;
};

// ---- The outline ----

// "To screen" for all that is drawn of him into his picture of the depth, row by row, from the space of `Thrown`. For a
// thing with a space of its own multiply it by where that stands.
void SetOutline(float (&toScreen)[4][4], const Thrown& thrown) noexcept;

// ---- Laying it on the picture ----

// The bindings of set 1 in person.frag. No smoothing, and the edge goes on.
constexpr std::uint32_t WORLD_DEPTH = 0; // Of the finished picture.
constexpr std::uint32_t OUTLINE = 1;     // The depth of his outline.
constexpr std::uint32_t VEILS = 2;       // How much light his see-through things let through; only for Look::veils.

// What the stencil says of a pixel. In these bits only; the rest of the byte is for the program.
constexpr std::uint8_t MARK_BITS = 31;
constexpr std::uint8_t MARK_NONE = 0;   // Leaves, water, far land, and people that do not shade themselves.
constexpr std::uint8_t MARK_THING = 1;  // Things, stone, bark; and grass, when the player wants it.
constexpr std::uint8_t MARK_GROUND = 2; // Gets its share before the fog.
constexpr std::uint8_t MarkOf(const Thrown& thrown) { return static_cast<std::uint8_t>(3 + thrown.slot); }

// Which marks a draw is for. The program sets the stencil test, this tells the shader.
enum class On : std::uint32_t
{
    Things = 0,
    Ground = 1,
    Himself = 2
};

struct Look
{
    std::uint32_t side = 1024; // Of the picture with the outline.
    float softness = 1;        // 0 to 1: the edge is up to 2.4 units wide. 0 takes the least time.
    bool veils = false;
    float lowest = -1e30f; // Nothing below this height gets darker: that of the water, where there is some.
};

// One shadow, as the shaders read it.
struct PersonShadow
{
    float fromScreen[4][4]; // Row by row.
    float toOutline[4][4];
    float lamp[3], fade; // 1 / the square of the reach.
    float strength, soft, room, lowest;
    float side, veils, unused[2];
};
static_assert(sizeof(PersonShadow) == 176, "the shaders count on this");

// `toScreen`: how the finished picture was drawn, row by row, from the space of `Thrown`.
PersonShadow ShadowOf(const Thrown& thrown, const float (&toScreen)[4][4], const Look& look = {}) noexcept;

using common::Light; // For its fog alone.
using common::SetFog;

// Puts shadows and the light behind each other in memory of the caller: see common::Rows.
class PersonRows : public common::Rows
{
public:
    using common::Rows::Put;
    using common::Rows::Rows;
    std::uint32_t Put(const PersonShadow& shadow) noexcept { return PutBytes(&shadow, sizeof(shadow)); }
};

// Push constants of person.vert and person.frag, for both halves.
struct PersonNumbers
{
    std::uint32_t shadow; // The row of the PersonShadow.
    std::uint32_t light;  // The row of the common::Light with the fog. NONE without fog.
    On on;
};
static_assert(sizeof(PersonNumbers) == 12, "the shaders count on this");

// The part of the picture that he can darken, for the scissor. Empty when he is out of sight.
struct Part
{
    std::int32_t x, y;
    std::uint32_t width, height;
};
Part PartOf(const Thrown& thrown, const float (&toScreen)[4][4], const Viewport& viewport) noexcept;
} // namespace shadows
} // namespace septim

#endif
