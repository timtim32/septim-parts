// What an effect is, as plain data that the game fills in. All lengths are in the game's units, times in seconds and
// angles in radians; z is up in the space of a node. particles/BEHAVIOUR.md says what each value does.
#ifndef SEPTIM_PARTICLES_DESCRIPTION_H
#define SEPTIM_PARTICLES_DESCRIPTION_H

#include <string>
#include <variant>
#include <vector>

namespace septim::particles
{
struct Vec3
{
    float x = 0, y = 0, z = 0;
};

struct Colour
{
    float r = 1, g = 1, b = 1, a = 1; // `a` is the strength.
};

// Where a node is. A point p of the node lies at `at + scale * (turned * p)`.
struct Place
{
    double at[3] = {0, 0, 0};
    float turned[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1}; // Row by row, without any scale in it.
    float scale = 1;
};

struct Box
{
    float x = 0, y = 0, z = 0; // The whole sides. All 0 is a point.
};

struct Cylinder
{
    float radius = 0, height = 0;
};

using Shape = std::variant<Box, Cylinder>;

// The numbers a particle starts with. The game may change them at any step.
struct SourceNumbers
{
    float speed = 0, speedVariation = 0;
    float angleFromUp = 0, angleFromUpVariation = 0;
    float angleAround = 0, angleAroundVariation = 0;
    float size = 1, sizeVariation = 0; // Half the side of the picture.
    float life = 1, lifeVariation = 0;
};

struct Source
{
    Shape shape;
    SourceNumbers numbers;
    Colour colour;
    Place place; // In the space of the model.
};

struct TimedValue
{
    double moment = 0;
    float value = 0;
};

// When particles are born.
struct Births
{
    std::vector<TimedValue> aSecond;     // Straight lines between the moments. One entry is a fixed number.
    std::vector<TimedValue> birthSwitch; // On from any value but 0, until the next moment. Empty is always on.
    double begin = 0, end = 1;           // One round.
    bool once = false;                   // One round only; otherwise round after round.
};

// The rules, each with its own numbers.

struct EndOfLife
{
};

struct ColourMoment
{
    float moment = 0; // The part of the life that has passed, 0 to 1.
    Colour colour;
};

struct ColourOverLife
{
    std::vector<ColourMoment> moments;
};

struct GrowAndShrink
{
    float grow = 0, shrink = 0; // Seconds.
};

struct Turn
{
    float speed = 0, speedVariation = 0;
    float angle = 0, angleVariation = 0;
    bool eitherWay = false; // Half of the particles turn back.
};

struct Pull
{
    Vec3 axis{0, 0, 1};
    float decay = 0;
    bool towardNode = false; // Otherwise along the axis.
};

struct Move
{
};

using RuleKind = std::variant<EndOfLife, ColourOverLife, GrowAndShrink, Turn, Pull, Move>;

// What the game may change of a rule at any step.
struct RuleNow
{
    bool on = true;
    float strength = 0; // Of a pull.
    Place place;        // Of the rule's node, in the space of the model.
};

struct Rule
{
    RuleKind kind;
    RuleNow start;
};

struct SystemDescription
{
    std::string name;
    int room = 0;             // How many particles fit.
    bool staysInWorld = true; // A particle stays where it is when the model moves; otherwise it moves along.
    Place place;              // In the space of the model.
    Source source;
    Births births;
    std::vector<Rule> rules; // Moving comes last, after all that changes the speed.
};

struct Description
{
    std::vector<SystemDescription> systems;
};
} // namespace septim::particles

#endif
