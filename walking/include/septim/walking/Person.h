// One person or animal that walks through a world of Jolt bodies. Once a frame it takes what is asked and gives where
// he is.
//
// Lengths are game units, 70 to a metre; speeds are units a second; z is up. `World::unit` turns them into the lengths
// of Jolt.
#ifndef SEPTIM_WALKING_PERSON_H
#define SEPTIM_WALKING_PERSON_H

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/Body/BodyLockInterface.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/Collision/ObjectLayer.h>

namespace septim
{
namespace walking
{
struct Vec
{
    float x = 0, y = 0, z = 0;
};

// What surrounds him. The game says who stops whom with the filters of Jolt: what a filter lets through is not there
// for him, so he must be left out himself. Without a filter everything stops him. Nothing in it is changed.
struct World
{
    const JPH::NarrowPhaseQuery* query = nullptr;
    const JPH::BodyLockInterface* bodies = nullptr;
    const JPH::BroadPhaseLayerFilter* broadPhase = nullptr;
    const JPH::ObjectLayerFilter* layers = nullptr;
    const JPH::BodyFilter* filter = nullptr;
    float unit = 1.0f / 70.0f; // One game unit in Jolt.
};

// His size and his limits. These are a person's; an animal has its own.
struct Shape
{
    float radius = 23.8f;    // From a wall to his middle.
    float height = 135.7f;   // From the ground to what he can just walk under.
    float head = 11.0f;      // Over this height at the top he narrows.
    float step = 28.7f;      // The highest step he goes up without a jump. Planning a way must use the same number.
    float tip = 2.0f;        // His foot is a cone that stands on its tip, this wide,
    float steepness = 1.65f; // and rises this much for each unit further out.
    float slope = 47.5f;     // The steepest ground in degrees that he climbs.
    float sink = 2.8f;       // His place lies this far under the ground he stands on.
};

struct Settings
{
    Shape shape;
    float gravity = 515.0f;
    float hardSpeed = 600.0f;          // Falling faster than this counts for damage.
    float settle = 17.0f;              // Who asks nothing comes to rest at this speed.
    float creep = 8.0f;                // Down ground that is too steep to climb.
    bool jumpsFromSteepGround = false; // Still being measured, so easy to change.
};

struct Ask
{
    Vec speed;
    float jump = 0; // A height, in one frame only.
};

enum class State
{
    Ground = 0,
    JumpBegins = 1, // For one frame.
    Air = 2,
};

struct Outcome
{
    Vec place;
    Vec speed; // What came of the wish.
    State state = State::Ground;
    bool mayJump = false;
    float airTime = 0;            // Since he left the ground.
    float hardTime = 0;           // Only in the frame of a landing: how long he fell faster than the hard speed.
    JPH::BodyID standsOn;         // Invalid in the air.
    JPH::SubShapeID standsOnPart; // For its material.
};

class Person
{
public:
    explicit Person(const Settings& his = Settings());

    // At once and to the unit. He stands or falls from there in the next step.
    void SetDown(const Vec& place);

    // `seconds` is the time of this frame; 0 changes nothing.
    const Outcome& Step(const World& world, const Ask& ask, float seconds);

    const Outcome& Now() const { return outcome; }
    const Settings& Rules() const { return settings; }

private:
    class Move; // One frame of work.

    // What carries him, or did a moment ago.
    struct Support
    {
        JPH::BodyID body;
        JPH::SubShapeID part;
        Vec normal{0, 0, 1};
        bool edge = false;   // He stands on the edge of something, not on its face.
        bool steep = false;  // Too steep to climb.
        bool climbs = false; // Up the edge.
        bool touches = true; // And does not hang a little over it.
    };

    Settings settings;
    Outcome outcome;
    Vec feet;  // On the ground: `place` and `sink` higher.
    Vec speed; // In the air all of it counts, on the ground only z: how fast he sinks after the ground.
    Support support;
    bool onGround = false;
    Vec carriedAt;      // Where his feet last stood on something.
    float steer = 0.1f; // In the air: how slowly his speed follows the wish.
    float airTime = 0, hardTime = 0;

    // The shapes of Jolt, in game units times `builtFor`.
    JPH::RefConst<JPH::Shape> body, foot, disc;
    float builtFor = 0;
};
} // namespace walking
} // namespace septim

#endif
