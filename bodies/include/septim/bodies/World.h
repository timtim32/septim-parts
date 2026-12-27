// The world of loose things. The game puts bodies in it, asks for steps of a 60th of a second, and reads where they
// are.
//
// Lengths are game units, 70 to a metre; speeds are units a second, spins radians a second; z is up. Weights have the
// unit of the files: only how they compare matters.
//
// One thread changes a world or lets it step. Between steps any number of threads may read.
#ifndef SEPTIM_BODIES_WORLD_H
#define SEPTIM_BODIES_WORLD_H

#include "septim/bodies/Joint.h"
#include "septim/bodies/Shape.h"

namespace JPH
{
class Body;
class BodyID;
class JobSystem;
class PhysicsSystem;
class SubShapeID;
} // namespace JPH

namespace septim
{
namespace bodies
{
constexpr float STEP = 1.0f / 60.0f; // Seconds. There is no other step.

// A body as the game knows it.
struct Named
{
    BodyId body;
    std::uint64_t user = 0;  // Body::user
    std::uint32_t layer = 0; // and Body::layer.
};

// The game says which bodies may meet: by their layers, because they are neighbouring limbs, or for any other reason.
class Meetings
{
public:
    virtual ~Meetings() = default;
    // Asked in each step for all that come near each other, from the threads that do the step, so it must be quick and
    // change nothing. Another answer than before counts from the next step on.
    virtual bool MayMeet(const Named& one, const Named& other) const = 0;
};

struct Settings
{
    float unit = 1.0f / 70.0f; // One game unit in metres.
    Vec gravity{0, 0, -515};

    // Room that is taken at once. When the last two are too small a step says so: then things fell through others.
    std::uint32_t mostBodies = 32768;
    std::uint32_t mostPairs = 32768;   // Bodies that are near each other while one of them moves.
    std::uint32_t mostTouches = 16384; // Bodies that touch.

    const Meetings* meetings = nullptr; // Without it everything meets. It must live as long as the world.
};

enum class Motion
{
    Still,  // Never moves.
    Driven, // Goes where the game says, and nothing stops it: what follows an animation, and persons.
    Loose,  // Falls and rolls. Only what has a weight can.
};

// How soon a body that lies still falls asleep: when it stayed within this way for this long.
struct Rest
{
    float seconds = 1.0f;
    float way = 1.0f;
};

struct Body
{
    Shape shape;
    Place place; // Of the body as its model has it, not of its middle.
    Vec speed;   // Of its middle.
    Vec spin;
    bool awake = false; // What was just loaded sleeps, even when it hangs in the air.

    Motion motion = Motion::Loose; // Without a weight that means still.
    bool zone = false;             // Stops nothing and only watches who is in it, awake or asleep.
    std::uint32_t layer = 0;       // For Meetings.

    // 0 never moves by itself. Everything from here to `rest` is only for what has a weight.
    float weight = 0;
    // As the files have them: where its middle is, and how hard it is to turn about that, in weight times square game
    // units, row after row. Without a sensible inertia both come from the shape.
    Vec middle;
    float inertia[9] = {};
    float damping = 0.1f;      // The share of its speed that it loses in a second
    float spinDamping = 0.05f; // and of its spin.
    float topSpeed = 70000;
    float topSpin = 31.4f; // As the files have it. Three times this is really the top, as today.
    Rest rest;

    float friction = 0.3f;
    float bounce = 0.3f;
    std::uint32_t rounds = 0; // How often the solver goes round for it: 4 for the dead. 0 leaves it to this part.

    std::uint64_t user = 0; // For the game.
};

struct State
{
    BodyId body;
    std::uint64_t user = 0;
    Place place;
    Vec speed;
    Vec spin;
    bool awake = false;
};

// Two bodies that begin or end to touch, or to be in a zone. As long as they stay together, lying, sliding or rolling,
// or lose each other for less than two steps, nothing more is told.
struct Touch
{
    bool begins = true; // An end has nothing but its two sides, and those may be gone.

    struct Side
    {
        Named who;
        std::uint32_t part = 0; // Which piece of its shape,
        std::uint32_t material = 0;
        Vec speed; // and how fast it goes at that point.
    };
    Side one, other;
    bool zone = false; // One of the two is a zone.
    Vec point;
    Vec away;        // From the other to the one, straight off the surface. Of length 1.
    float speed = 0; // Towards each other. Just before they met; 0 or a little when one rolls onto the next.
};

// Pulls a point of a body to a place in the world, softly. The numbers are for each unit of its weight, so that light
// and heavy things hang the same; who wants the heavy ones to be harder to lift gives less `most`.
struct Grip
{
    Vec point;             // In the body.
    float stiffness = 735; // Speed gained in a second for each unit away. At 735 a thing hangs 0.7 under the place.
    float braking = 40;    // Speed lost in a second for each unit a second.
    float most = 9000; // It never pulls harder than this: speed gained in a second. With `loses` it gives 450 at most.
    float loses = 0.25f; // The share of its speed that a held thing loses in a step. It turns freely.

    // Telekinesis: softer, for what is far away. In the same turn a thing trails three times as far behind, it
    // hangs 1.4 under the place, and goes up to about 1,000. To throw it: LetGo, then SetSpeed. To drop it: the same
    // with speed 0.
    // The game holds a thing at its middle: held anywhere else it swings.
    static Grip Far()
    {
        Grip grip;
        grip.stiffness = 363;
        grip.braking = 22;
        grip.most = 18000;
        return grip;
    }
};

// What a body moves in, instead of air: water.
struct Medium
{
    float gravity = 1; // The share of its weight that is left. Below 0 it goes up.
    float brakeUp = 0; // The share of its speed that it loses in a second, up and down,
    float brakeSideways = 0;
    float brakeSpin = 0;
    Vec beside; // It is carried this far from its middle, in the body, so that it turns until that is over its middle.
};

// What a ray or a moving shape hits first.
struct Found
{
    explicit operator bool() const { return static_cast<bool>(who.body); }

    Named who;
    std::uint32_t part = 0;
    std::uint32_t material = 0;
    bool zone = false;
    Vec point;
    Vec away;        // Straight off the surface, towards where it came from. Of length 1.
    float share = 1; // Of the way that was free.
};

// What a search in World::Physics() came upon.
struct Met
{
    explicit operator bool() const { return static_cast<bool>(who.body); }

    Named who;
    bool zone = false; // Then nothing is stopped by it.
    std::uint32_t part = 0;
    std::uint32_t material = 0;
};

// Leaves bodies out of a search.
class Choice
{
public:
    virtual ~Choice() = default;
    virtual bool Sees(const Named& body) const = 0;
    // Asked of zones instead. Without a choice none is found.
    virtual bool SeesZone(const Named&) const { return false; }
};

// Whether the things that lie on a body notice that it goes. No is for a piece of the world that is let go as a whole.
enum class Others
{
    Wake,
    Sleep,
};

class World
{
public:
    struct Inside; // What it is made of, for this part itself.

    explicit World(const Settings& its = Settings());
    ~World();
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // An invalid one when something in it is not a number or does not go together, and `wrong` says what.
    BodyId Add(const Body& body, std::string* wrong = nullptr);
    void Remove(BodyId body, Others others = Others::Wake);

    // Out of the world: it touches nothing, stays where it is and can be put back. False when it was so already.
    bool TakeOut(BodyId body, Others others = Others::Wake);
    bool PutBack(BodyId body);

    // One step of a 60th of a second. With `workers` it is spread over the threads of the caller when enough is awake
    // to be worth it, so they may always be given. The outcome is the same. False when there was too little room: see
    // Settings.
    bool Step(JPH::JobSystem* workers = nullptr);

    // What moved, woke or fell asleep in the last step.
    const std::vector<State>& Moved() const { return moved; }

    // What began and ended to touch in it: first by the numbers of the bodies, so always in the same order.
    const std::vector<Touch>& Touches() const { return touches; }

    bool Has(BodyId body) const;
    // Of a body that is not there, a state without a body.
    State Read(BodyId body) const;
    // For the picture: where it was a part of the way from the step before (0) to the last one (1).
    Place Between(BodyId body, float share) const;

    // These say no, and change nothing, when the body is not there or something is not a number.

    // There at once, also for a ray before the next step. It goes on sleeping or keeps its speed, and is not seen on
    // the way. For people and animals, whom the walking part moves between steps. What is driven and is there already
    // may fall asleep, and wakes nobody.
    bool Put(BodyId body, const Place& place, Others others = Others::Wake);
    // As `Read` or `Moved` told it, from a save: its place, and its speed and spin when it was awake. Asleep it stays
    // exactly there. It wakes nobody. Give all bodies of a thing before the next step.
    bool Load(const State& state);

    // The whole world as bytes: all that a step, `Put`, `SetSpeed`, `Drive`, `Hold`, `Enter` and their like change.
    // Given back, it goes on as if nobody had saved, to the last bit, in the same build of a program. Between steps.
    void Save(std::vector<std::uint8_t>& bytes) const;
    // Into a world with the same bodies and joints, made in the same order, so that they have the same numbers; then
    // it does not matter whether it is the same world. What a body is does not come from the bytes: its shape, size,
    // weight, motion, what it sticks in, whether it was taken out. All that must be as it was, and so must be what
    // Meetings says. When something is not, or the bytes are damaged, cut off or of another version, `wrong` says what
    // and nothing changes. For a world that is no longer the same there is `Load`, which is nearly exact.
    bool Restore(const std::uint8_t* bytes, std::size_t size, std::string* wrong = nullptr);
    bool SetSpeed(BodyId body, const Vec& speed, const Vec& spin); // Wakes it, unless both are 0.
    bool Wake(BodyId body);
    bool Sleep(BodyId body);
    bool SetWeight(BodyId body, float weight); // Only of what has one, and never 0. It turns as much harder.
    bool SetTopSpeed(BodyId body, float speed, float spin);
    // Its middle elsewhere, in the body as its model has it: a thing that hangs, with an arrow in it. Only of what has
    // a weight; that stays, and so does how hard it turns about its middle.
    bool SetMiddle(BodyId body, const Vec& middle);
    Vec Middle(BodyId body) const; // To put it back later.

    bool SetSize(BodyId body, float size); // Times what its shape was made as. Its weight stays.
    // Another shape for the same body, at the same place and size: somebody who sits down. Only of what has no weight.
    bool SetShape(BodyId body, const Shape& shape);

    // Still, or let go: with the speed that it had when it was driven. To loose only what has a weight, and no mesh.
    // The parts of a trap are let go one after the other between two steps, and then fall together.
    bool SetMotion(BodyId body, Motion motion);
    // Only of what is driven: be there after the next step, at the speed that takes. Without it, it stands.
    bool Drive(BodyId body, const Place& place);

    // An arrow: from now on it goes along with the body that it hit, as the two stand now. After each step, and when
    // the other is put elsewhere, it is in its place at once. It wakes nobody. It does not push what it sticks in, nor
    // what hangs together with that by joints: the other limbs. Only of what is driven, and not in what sticks in
    // something itself. `Put` gives it another place in the same body.
    bool Stick(BodyId body, BodyId in);
    // It stands still where it is. So it does when the other is removed. `SetMotion` ends it too, and what is let go
    // has the speed that the other had there.
    bool Unstick(BodyId body);

    // These wake it, and are only for what is loose.

    // A blow: so much weight times speed, at a point in the world. It turns when that is beside its middle.
    bool Push(BodyId body, const Vec& push, const Vec& point);
    bool AddSpeed(BodyId body, const Vec& speed, const Vec& spin = Vec()); // Whatever it weighs.
    // Wind: weight times speed in a second, on its middle, for the next step only.
    bool Blow(BodyId body, const Vec& force);
    // As long as it is held it stays awake. A second hold takes the place of the first.
    bool Hold(BodyId body, const Grip& grip, const Vec& to);
    bool MoveHold(BodyId body, const Vec& to);
    bool LetGo(BodyId body); // It keeps its speed.
    // As long as it is in it, it stays awake.
    bool Enter(BodyId body, const Medium& medium);
    bool Leave(BodyId body);

    // Between bodies as they stand now: what is out of its place or over its limits is pulled there. It wakes nobody.
    // When one of the two is removed the joint goes too.
    JointId AddJoint(const Joint& joint, std::string* wrong = nullptr);
    bool RemoveJoint(JointId joint); // Wakes both.
    // Stiff as the two stand now, and free again: somebody who is paralysed.
    bool Lock(JointId joint, bool locked);

    // What is hit first on the way, sleeping or not. Not during a step; from any thread.

    // It meets triangles from their front only, and no solid piece that it begins in.
    Found Ray(const Vec& from, const Vec& to, const Choice* choice = nullptr) const;
    // What it touches at its start stops it only when it goes further in, not when it leaves or slides along.
    Found Sweep(const Shape& shape, const Place& from, const Vec& to, const Choice* choice = nullptr) const;
    // The same against one body only: where an arrow goes into what it hit.
    Found RayOn(BodyId body, const Vec& from, const Vec& to) const;
    // The nearest place on anything that is not further than `reach` from the point: the limb that is closest to an
    // arrow. `share` is how far that is, as a part of the reach; 0 when the point is inside it.
    Found Nearest(const Vec& point, float reach, const Choice* choice = nullptr) const;
    // Everything on the way, from near to far: each piece of each body once, where it is met first.
    void RayThrough(const Vec& from, const Vec& to, std::vector<Found>& all, const Choice* choice = nullptr) const;
    void SweepThrough(const Shape& shape, const Place& from, const Vec& to, std::vector<Found>& all,
                      const Choice* choice = nullptr) const;

    // For what else works on the same world, such as the walking part. Its user data and listeners belong to this part,
    // and so do the places of the bodies made here: who moves them there is not seen by zones.
    JPH::PhysicsSystem& Physics();
    const JPH::PhysicsSystem& Physics() const;
    // Who that is, for who searches there himself. Quick, takes no lock and only reads, so it may be asked from inside
    // a search, on any thread; not during a step. Of a body of another part, nobody. The second one knows the piece
    // too.
    Met WhoIs(const JPH::BodyID& body) const;
    Met WhoIs(const JPH::Body& body, const JPH::SubShapeID& piece) const;
    // The front of a triangle that such a search came upon, as `Piece::fronts` says it, in the world as the body stands
    // now, of length 1. Each triangle is there twice, and both say the same. It is 0 for a triangle with a front of 0,
    // in a mesh that was given none, for a solid piece, and for a body of another part. As quick and as free as WhoIs.
    Vec FrontOf(const JPH::Body& body, const JPH::SubShapeID& piece) const;

private:
    bool Fill(const std::uint8_t* bytes, std::size_t size);

    std::unique_ptr<Inside> inside;
    std::vector<State> moved;
    std::vector<Touch> touches;
};
} // namespace bodies
} // namespace septim

#endif
