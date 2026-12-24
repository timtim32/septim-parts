// What an effect is, as plain data that the game fills in. All lengths are in the game's units, times in seconds and
// angles in radians; z is up in the space of a node. particles/BEHAVIOUR.md says what each value does.
#ifndef SEPTIM_PARTICLES_DESCRIPTION_H
#define SEPTIM_PARTICLES_DESCRIPTION_H

#include <cstdint>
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

struct Ball
{
    float radius = 0;
};

struct MeshPart
{
    std::vector<Vec3> points;
    std::vector<Vec3> normals;            // One for each point. Without any, the triangles stand for themselves.
    std::vector<std::uint32_t> triangles; // Three points each.
    Place place;                          // In the space of the source.
};

enum class BornOn
{
    Faces,
    MiddleOfFaces,
    Edges,
    MiddleOfEdges,
    Points
};

enum class MeshDirection
{
    Normals,
    ByChance,
    Axis
};

// Every triangle has the same chance, whatever its size. The two angles of the source do not count here.
struct Mesh
{
    std::vector<MeshPart> parts;
    BornOn bornOn = BornOn::Faces;
    MeshDirection direction = MeshDirection::Normals;
    Vec3 axis{1, 0, 0}; // In the space of the source.
};

struct Line
{
    Vec3 from, to;
};

// Anywhere on lines between points, which move with nodes of the model.
struct Lines
{
    std::vector<Line> start; // In the space of the model.
};

using Shape = std::variant<Box, Cylinder, Ball, Mesh, Lines>;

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
    // A limit, whatever is asked for; 0 is none. The present program makes at most 15 in a step. 900 here gives as many
    // as that does at 60 steps a second, at every frame rate.
    float mostASecond = 0;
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
    float grow = 0, shrink = 0;                   // Seconds.
    int growGeneration = 0, shrinkGeneration = 0; // Only particles of that generation; 0 comes from the source.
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
    float turbulence = 0, turbulenceScale = 1;
};

struct Drag
{
    Vec3 axis{0, 0, 1};
    float part = 0;               // Of the speed along the axis, about 30 times a second. From 0 to 1.
    float range = 0, falloff = 0; // Whole within the range, then less and less up to the falloff. May be endless.
};

struct Wind
{
};

enum class PushShape
{
    Point,
    Line,
    Plane
};

enum class PushDecay
{
    None,
    Straight,
    Power
};

struct Push
{
    PushShape shape = PushShape::Point;
    PushDecay decayType = PushDecay::None;
    float decay = 0;    // A distance.
    Vec3 axis{0, 0, 1}; // The line, or what stands on the plane.
};

// One rectangle. Several of them are several rules.
struct Bounce
{
    Vec3 alongWidth{1, 0, 0}, alongHeight{0, 1, 0};
    float width = 0, height = 0; // The whole sides, with the node in the middle.
    float bounce = 1;
    bool ends = false; // The particle ends when it hits.
};

// A particle takes part of the speed of the system that carries it. Its scale counts: at 0.5 it is half as
// much. Those that move with the model get it on top of that.
struct SpeedOfCarrier
{
    float part = 1;
};

// A particle whose life ends leaves others.
struct LeaveOthers
{
    int generations = 0;
    float part = 1; // The chance that a particle does so.
    int least = 1, most = 1;
    float speedChaos = 0;     // Up to this much faster, as a part of the speed.
    float directionChaos = 0; // Up to this much aside, as a part of half a turn.
    float life = 1, lifeVariation = 0;
};

struct Move
{
};

using RuleKind = std::variant<EndOfLife, ColourOverLife, GrowAndShrink, Turn, Pull, Drag, Wind, Push, Bounce,
                              SpeedOfCarrier, LeaveOthers, Move>;

// What the game may change of a rule at any step.
struct RuleNow
{
    bool on = true;
    float strength = 0; // Of a pull, a push or the wind.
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
