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
#include <Jolt/Physics/Collision/Shape/SubShapeID.h>

#include <cstdint>
#include <string>
#include <vector>

namespace septim
{
namespace walking
{
struct Vec
{
    float x = 0, y = 0, z = 0;
};

// What another person or an animal is to him.
enum class Meets
{
    Thing,    // Nobody: a wall, a floor, a door.
    Stands,   // Stops him, and gives no way: an animal, or somebody who may never be pushed.
    GivesWay, // He pushes that one ahead or aside.
};

class Others
{
public:
    virtual ~Others() = default;
    virtual Meets
    What(const JPH::BodyID& body) const = 0; // From several threads, when the game walks people in several.
};

// Which way the front of a triangle looks. Without it the order of its corners says that. In a world in which each
// triangle is there twice, once for each side, the two contradict each other, and then nothing has an inside.
class Fronts
{
public:
    virtual ~Fronts() = default;
    // In the world, and only roughly: it chooses one of the two sides. So for the ground it may just be up. It is 0
    // when it is not known, or when both sides are a front. Called with the body locked, from several threads like
    // `What`.
    virtual Vec FrontOf(const JPH::Body& body, const JPH::SubShapeID& triangle) const = 0;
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
    const Others* others = nullptr; // Without it everything is a thing. Nobody can stand on somebody else.
    const Fronts* fronts = nullptr; // What is a front and what a back, for who is set down inside or behind something.
    float unit = 1.0f / 70.0f;      // One game unit in Jolt.
};

// His size and his limits. These are a person's; walking/README.md has those of the animals that were measured.
struct Shape
{
    // An animal, from what the game says of it: half its breadth, and its length when it goes on four legs. For who
    // goes upright the length is 0. How high a step it takes the game does not say: that is the person's, unless it was
    // measured.
    static Shape Of(float halfBreadth, float length = 0);

    float radius = 23.8f;    // From a wall to his middle.
    float ahead = 0;         // A long animal reaches from such a round this far before it to one as far behind it,
    float feet = 0;          // and stands on two feet, this far before and behind it.
    float height = 135.7f;   // From the ground to what he can just walk under.
    float head = 11.0f;      // Over this height at the top he narrows.
    float step = 28.7f;      // The highest step he goes up without a jump. Planning a way must use the same number.
    float tip = 2.0f;        // His foot is a cone that stands on its tip, this wide,
    float steepness = 1.65f; // and rises this much for each unit further out.
    float slope = 47.5f;     // The steepest ground in degrees that he climbs.
    float sink = 2.8f;       // His place lies this far under the ground he stands on,
    float swims = 97.0f;     // and this far higher while he swims. His shape stays where it was.
};

struct Settings
{
    Shape shape;

    float settle = 17.0f; // Who asks nothing comes to rest at this speed.
    float creep = 8.0f;   // Down ground that is too steep to climb.
    bool leans = false;   // An animal on four legs lies along the ground.
};

struct Ask
{
    Vec speed;            // Wanted. In water z counts too.
    float jump = 0;       // A height, in one frame only. In water only near the surface.
    float heading = 0;    // In radians, clockwise from y. Only for what is long or leans.
    Vec push;             // What others push him with: the sum of their `Outcome::push`.
    Vec knock;            // A blow or a blast: a speed that dies away
    float knockTime = 0;  // in so many seconds. While one works another does nothing.
    bool swims = false;   // The game decides it,
    bool onWater = false; // and whether he has water walking: then he never swims. Without water there it says no.
    float surface = 0;    // How high the water is, as long as one of the two holds, and until he has sunk after it.
    float gravity = 515;
    float hardSpeed = 600; // Falling faster than this counts for damage.
    // He lies, and his place goes after his body that rolls: `speed` is what brings it there within this frame. In the
    // air it holds at once too. He may ask any speed, and still goes only where he could have walked.
    bool afterBody = false;
};

enum class State
{
    Ground = 0,
    JumpBegins = 1, // For one frame.
    Air = 2,
    Water = 5,
};

struct Outcome
{
    Vec place;
    Vec speed;         // What came of the wish.
    float heading = 0; // As asked, but what is long turns only as far as there is room.
    State state = State::Ground;
    bool swims = false; // Then his place lies `Shape::swims` higher over his feet. In water he may also walk on it.
    bool mayJump = false;
    float airTime = 0;            // Since he left the ground.
    float hardTime = 0;           // Only in the frame of a landing: how long he fell faster than the hard speed.
    JPH::BodyID standsOn;         // Invalid in the air.
    JPH::SubShapeID standsOnPart; // For its material.
    JPH::BodyID pushes;           // Somebody who gives way, or invalid,
    Vec push;                     // and what to hand to that one's next step.
    float lean = 0;               // In radians: the ground under it rises ahead.
    bool goesBack = false;        // Out of a crevice, through what holds him.
};

class Person
{
public:
    explicit Person(const Settings& his = Settings());

    // At once and to the unit. He stands or falls from there in the next step. When he is inside something there, that
    // step puts him beside it or on it, as near as there is room; so what surrounds him must be in the world by then.
    // Where room is hard to find he stands still for some steps first, and does nothing that is asked.
    // For who swims there it is the place of a swimmer. With a speed he is in the air, such as in a game that was saved
    // while he fell.
    void SetDown(const Vec& place, bool swims = false, float heading = 0, const Vec& speed = Vec());

    // `seconds` is the time of this frame; 0 changes nothing.
    const Outcome& Step(const World& world, const Ask& ask, float seconds);

    const Outcome& Now() const { return outcome; }
    const Settings& Rules() const { return settings; }

    // All that he is, as bytes. Given back to somebody of the same shape and rules he goes on as if nobody had saved,
    // to the last bit, in the same build of a program and in a world that is as it was; what he stands on is known by
    // the number of its body. Refused, with nothing changed, when the bytes are damaged, cut off, of another version or
    // of somebody else. For any other world there is `SetDown`.
    void Save(std::vector<std::uint8_t>& bytes) const;
    bool Restore(const std::uint8_t* bytes, std::size_t size, std::string* wrong = nullptr);

    // Between two steps. Is there room for him at that place, on his feet? Where he is now it says whether he is inside
    // something. Others in the way count, or only things.
    bool HasRoom(const World& world, const Vec& place, float heading = 0, bool others = true);
    // The place where he would stand, at most so far under this one. False when there is no ground.
    bool FindPlace(const World& world, const Vec& from, float deepest, Vec& place, float heading = 0);

    // For the body with which others meet him: upright, its middle `height / 2` above his feet. In lengths of Jolt.
    static JPH::RefConst<JPH::Shape> BodyForOthers(float radius, float height, float unit = 1.0f / 70.0f);
    // The same as long as he is himself, for a heading of 0: the game turns it along with him.
    static JPH::RefConst<JPH::Shape> BodyForOthers(const Shape& shape, float height, float unit = 1.0f / 70.0f);

private:
    class Move;  // One frame of work.
    struct Kept; // See Saving.cpp.
    const Outcome& StandsStill();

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
        Vec slips{};         // Which way he slides off the sharp edge of something steep, or nothing.
    };

    // A part of a line on which his middle would be in the open, and how far along it he looks next.
    struct Line
    {
        Vec way;
        float from = 0, to = 0, next = 0;
    };

    // The nearest place where he is let out of something. Looking for it may take more than one step.
    struct WayOut
    {
        bool looks = false, wasSetDown = false;
        int round = 0;                        // Of three, each with lines and wishes of its own.
        std::vector<Line> second, last, left; // The lines of later rounds, and what is left of them in this one.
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
    bool inWater = false;  // He swims,
    bool afloat = false;   // or the water carries his feet, or he sinks after that.
    bool stairs = false;   // A step further up holds him by his body, higher than his foot does:
    Vec stair, stairAhead; // a point of its edge, and which way it goes up.
    Vec stood;             // Where he last could walk on, on ground that is not steep.
    Vec wentOn[2];         // Two more such places. From the second he went on for at least his radius, to the first.
    float held = 0;        // Seconds that he stands and wants to go, but does not move,
    bool returns = false;  // and so now he goes back there.
    float toGo = 0;        // So near he should be by the next step,
    bool forces = false;   // and because he was not, he goes through whatever is in the way.
    bool isNew = false;    // Just set down: nobody has looked yet whether there is room.
    float inside = 0;      // Seconds that he is in something and cannot get out sideways.
    WayOut wayOut;
    bool leaps = false;                    // Out of the water: until he falls it does not take him back.
    bool wedged = false;                   // On steep ground, but something else holds him there.
    bool carried = false;                  // What he stands on takes him along,
    JPH::Vec3 onBody = JPH::Vec3::sZero(); // and this is where he stands on it, seen from that.
    Vec knock;
    float knockTime = 0, knockLeft = 0;
    float blocked = 0;    // Seconds that somebody who gives way has held him up.
    bool through = false; // So now he goes through that one.
    // Off somebody who stands. Until he is beside that one, only things stop him.
    struct SlidingOff
    {
        bool now = false;
        Vec way, from;      // That way, or where he wants when it is nothing, from there
        float far = 0;      // so far,
        bool whole = false; // and no less, because he began in a gap that he fits in.
        float time = 0;     // For so many seconds,
        float looked = 0;   // and then he last looked for a way.
    };
    SlidingOff slide;
    Vec stays;          // He did not come away from there
    float staysFor = 0; // for so many seconds, though he wants to go.
    float heading = 0;
    // What is long draws itself in to get round a bend, and stretches again where there is room.
    float reaches = 0;    // So long it is now, as `Shape::ahead`.
    float cannotTurn = 0; // Seconds that it has no room to turn as asked,
    Vec waitsAt;          // and that it does not come away from there,
    float waits = 0;      // though it wants to go.
    float drawn = 0;      // For so many seconds it does not stretch.
    bool drawsIn = false; // There is a way on for who does.

    // The shapes of Jolt, in game units times `builtFor`. `oneRound` is a round of him alone.
    JPH::RefConst<JPH::Shape> body, foot, disc, oneRound;
    float builtFor = 0;
};
} // namespace walking
} // namespace septim

#endif
