#include "septim/walking/Person.h"

#include "Queries.h"

#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/TaperedCylinderShape.h>

#include <algorithm>

namespace septim
{
namespace walking
{
namespace
{
constexpr float LONGEST_STEP = 1.0f / 60; // Longer frames are done in pieces, so that they give the same.
constexpr float GAP = 0.15f;              // Kept free from walls, so that the next move does not begin inside one.
constexpr float DISC = 0.5f;              // Half the height of the disc that looks for something to stand on.
constexpr float CARRIED = 3.1f;           // Who sinks is still on the ground when it is this near.
constexpr float WIDER = 2.0f;             // What carries him may lie this far outside him.
constexpr float STEEPEST = 0.2588f; // The cosine of 75 degrees: from there on it is a wall, and he falls along it.
constexpr float EDGE = 0.767f;      // What is left of his speed on an edge,
constexpr float CLIMB = 0.66f;      // while he climbs one,
constexpr float STEEP = 0.8f;       // and down a slope that is too steep to climb.
constexpr float STEER_JUMP = 0.1f;  // Seconds in the air until a third of the difference to the wish is left,
constexpr float OVER = 8.6f;        // Over a slope he still counts as on it up to this height,
constexpr float ALONG = 15.5f;      // and this much times its steepness.
constexpr float STEER_FALL = 0.8f;  // and for who walked over an edge.
constexpr float CORNER = 1.5f;      // How far beside his middle a corner may end that he still goes round.
constexpr float ASIDE = 1.5f;       // How far at once something beside him pushes who sinks.
constexpr float JUMP = 0.965f;      // How much of the height asked he rises.

float CosineOf(float degrees) { return std::cos(degrees * 3.14159265f / 180); }
} // namespace

class Person::Move
{
public:
    Move(Person& p, const World& w) : person(p), query(w), rules(p.settings), shape(p.settings.shape)
    {
        walkable = CosineOf(shape.slope);
        if (p.builtFor == w.unit)
            return;
        const float u = w.unit;
        // From a step over his feet to his shoulders he is a cylinder, and above them he narrows.
        const float shoulders = shape.height - shape.head, trunk = (shoulders - shape.step) / 2;
        const float middle = (shape.height + shape.step) / 2;
        JPH::StaticCompoundShapeSettings whole;
        whole.AddShape(JPH::Vec3(0, (shape.step + trunk - middle) * u, 0), JPH::Quat::sIdentity(),
                       new JPH::CylinderShape(trunk * u, shape.radius * u, 0));
        JPH::TaperedCylinderShapeSettings head(shape.head / 2 * u, shape.tip * u, shape.radius * u, 0);
        whole.AddShape(JPH::Vec3(0, (shoulders + shape.head / 2 - middle) * u, 0), JPH::Quat::sIdentity(),
                       head.Create().Get());
        p.body = whole.Create().Get();
        p.disc = new JPH::CylinderShape(DISC * u, (shape.radius + WIDER) * u, 0);
        JPH::TaperedCylinderShapeSettings cone(shape.step / 2 * u, FootRadius(shape.step) * u, shape.tip * u, 0);
        p.foot = cone.Create().Get();

        p.builtFor = u;
    }

    // After the frame in which the jump begins: that one is still on the ground.
    void Jump(const Ask& ask)
    {
        person.speed = {ask.speed.x, ask.speed.y, std::sqrt(2 * rules.gravity * ask.jump * JUMP)};
        Leave();
        person.steer = STEER_JUMP;
    }

    void Ground(const Ask& ask, float t)
    {
        Vec way = Flat(ask.speed);
        const bool asked = Length(way) > 0.01f;
        const Support under = person.support;
        // Along the ground, not over it, so on a slope there is less left. Up a slope it is a little less again.
        const Vec uphill = Flat(under.normal) * -1;
        way = way * LeftOf(way);
        const float steep = Length(uphill);
        float up = 0;
        bool clings = false; // To ground that is too steep: he creeps down, and does not fall.
        if (!under.edge && steep > 0.01f)
        {
            up = Dot(way, uphill) / steep;
            if (up > 0)
                way = way - uphill * (up / steep * (under.steep ? 1 : 0.09f * steep * steep));
            if (under.steep && under.touches && up > -0.1f * Length(way) - 0.01f)
            {
                clings = true;
                if (up <= 0.01f)
                    way = way - uphill * (rules.creep * under.normal.z / steep);
            }
        }

        const Vec before = person.feet;
        Slide(way * t);
        Vec wall;
        Hit ground = FindGround(before.z, wall);
        for (int i = 0; i < 2 && Length(wall) > 0; ++i)
        {
            // Higher ground that is too steep: a wall to him.
            person.feet = before;
            const float into = Dot(way, wall);
            way = into < 0 && i == 0 ? way - wall * into : Vec();
            Slide(way * t);
            ground = FindGround(before.z, wall);
        }
        if (Length(wall) > 0)
        {
            person.feet = before;
            ground = {};
        }

        const float height = ground.found ? HeightOf(ground) : 0;
        float sink = person.speed.z;
        if (clings)
            sink = up > 0.01f ? 0 : -rules.creep * steep;
        else if (asked)
            sink -= rules.gravity * t;
        else
            sink = -rules.settle;
        const float fallen = before.z + sink * t;
        if (ground.found && height >= fallen)
        {
            // Carried. On the way down along a slope he keeps the speed of it, so that he does not leave it.
            if (height > person.feet.z && !Lift(height - person.feet.z))
            {
                person.feet = before;
                person.speed.z = 0;
                return;
            }
            person.feet.z = height;
            Stand(ground);
            person.support.touches = true;
            person.support.climbs = person.support.edge && height > before.z + 0.01f;
            const Vec& n = person.support.normal;
            const Vec gone = person.feet - before;
            person.speed.z = person.support.edge ? 0 : std::min(0.0f, -(n.x * gone.x + n.y * gone.y) / (n.z * t));
            return;
        }
        if (!Sink(fallen))
        {
            person.speed.z = 0; // He hangs between two things that let him no lower.
            return;
        }
        person.speed.z = sink;
        const bool touches = pushed || (under.touches && clings);
        Hold(ground);
        if (!person.onGround)
        {
            // This piece is the first of the fall.
            person.feet = before;
            person.airTime = t;
            Air(ask, t);
            return;
        }
        person.support.touches = touches;
    }

    void Air(const Ask& ask, float t)
    {
        Vec& v = person.speed;
        const float slow = person.steer, left = std::exp(-t / slow);
        const Vec wish = Flat(ask.speed);
        // The way under a speed that goes evenly towards what is asked, and under gravity.
        const Vec way{wish.x * t + (v.x - wish.x) * slow * (1 - left), wish.y * t + (v.y - wish.y) * slow * (1 - left),
                      0};
        v.x = wish.x + (v.x - wish.x) * left;
        v.y = wish.y + (v.y - wish.y) * left;
        const float rise = v.z * t - rules.gravity * t * t / 2;
        CountHardFall(t);
        v.z -= rules.gravity * t;

        const Vec before = person.feet;
        const Vec moved = Slide(way);
        // What a wall took is gone.
        if (Length(moved) < Length(way) * 0.999f)
        {
            v.x = moved.x / t;
            v.y = moved.y / t;
        }
        if (rise > 0 && !Lift(rise))
            v.z = 0;
        else if (rise > 0)
            person.feet.z += rise;

        Vec wall;
        const float lowest = rise > 0 ? person.feet.z : person.feet.z + rise;
        Hit ground = FindGround(lowest, wall, person.feet.z - lowest);
        if (Length(wall) > 0)
        {
            // The foot of a cliff in his way: straight up or down instead.
            person.feet.x = before.x;
            person.feet.y = before.y;
            v.x = v.y = 0;
            ground = FindGround(lowest, wall, person.feet.z - lowest);
            // Falling he lands on it, however steep; rising he goes on.
            if (Length(wall) > 0 && (rise > 0 || ground.normal.z < STEEPEST))
                ground = {};
        }
        if (ground.found && HeightOf(ground) >= lowest)
        {
            const float up = HeightOf(ground) - person.feet.z;
            if (up <= 0 || Lift(up))
            {
                person.feet.z += up;
                Stand(ground);
                Land();
                return;
            }
        }
        if (rise > 0)
            return;
        if (!Sink(lowest))
        {
            person.support = {};
            person.support.edge = true;
            Land();
        }
        else if (pushed)
        {
            // His side came against something: a wall lets him fall on, a steep slope carries him.
            const Hit hit = Around();
            if (!hit.found)
                return;
            person.support = {hit.body, hit.id, hit.normal, false, hit.normal.z < walkable};
            Land();
        }
    }

    // Out of what stands in him, such as a door that came against him.
    void Free()
    {
        Vec out;
        if (query.PushOut(*person.body, BodyAt(person.feet), 2 * shape.radius, out))
            person.feet = person.feet + out;
    }

private:
    float FootRadius(float height) const { return shape.tip + height / shape.steepness; }
    Vec BodyAt(const Vec& his) const { return {his.x, his.y, his.z + (shape.height + shape.step) / 2}; }

    // The cone of his foot goes down from a step above his feet, where his body has shown that there is room.
    float HeightOf(const Hit& ground) const { return person.feet.z + shape.step - ground.part * reach; }

    // Moves him sideways, along walls and round their corners. Gives how far he came.
    Vec Slide(const Vec& way)
    {
        const Vec gone = SlideAlong(way);
        const float length = Length(way);
        if (length < 1e-3f || Dot(gone, way) > 0.02f * length * length)
            return gone;
        // Something stands straight before him. When it ends right at his middle, he goes round it.
        const Vec ahead = way * (1 / length), aside{-ahead.y, ahead.x, 0};
        const Hit hit = query.Cast(*person.body, BodyAt(person.feet), ahead * (4 * GAP));
        if (!hit.found)
            return gone;
        const Vec from{person.feet.x, person.feet.y, hit.point.z};
        const Vec look = ahead * (shape.radius + 4);
        const bool left = query.Ray(from + aside * CORNER, look).found;
        const bool right = query.Ray(from - aside * CORNER, look).found;
        if (left == right)
            return gone;
        return gone + SlideAlong(aside * (left ? -0.35f * length : 0.35f * length));
    }

    Vec SlideAlong(Vec way)
    {
        const Vec from = person.feet, wish = way;
        Vec walls[4];
        int count = 0;
        while (count < 4)
        {
            const float length = Length(way);
            if (length < 1e-4f)
                break;
            const Hit hit = query.Cast(*person.body, BodyAt(person.feet), way * ((length + GAP) / length));
            if (!hit.found)
            {
                person.feet = person.feet + way;
                break;
            }
            Vec wall = Flat(hit.normal);
            const float flat = Length(wall);
            if (flat < 0.05f)
                wall = way * (-1 / length); // Something that hangs down to just in his way.
            else
                wall = wall * (1 / flat);
            // As far as leaves the gap free, measured straight from the wall.
            const float against = std::max(0.05f, -Dot(way, wall) / length);
            const float go = std::max(0.0f, std::min(length, hit.part * (length + GAP) - GAP / against));
            person.feet = person.feet + way * (go / length);
            way = way * ((length - go) / length);
            walls[count++] = wall;
            for (int i = 0; i < count; ++i)
            {
                const float into = Dot(way, walls[i]);
                if (into >= 0)
                    continue;
                way = way - walls[i] * into;
                for (int j = 0; j < count; ++j)
                    if (j != i && Dot(way, walls[j]) < -1e-4f)
                        way = {}; // A corner.
            }
            if (Dot(way, wish) <= 0)
                break;
        }
        return person.feet - from;
    }

    bool Lift(float up) const { return !query.Cast(*person.body, BodyAt(person.feet), {0, 0, up}).found; }

    // Down to `z`, past what is too far out to stand on. False when he does not fit there; then he stays.
    bool Sink(float z)
    {
        Vec to = person.feet, out;
        to.z = z;
        if (!query.PushOut(*person.body, BodyAt(to), shape.radius, out))
            return false;
        const float aside = Length(out);
        pushed = aside > 0.001f;
        // Far aside he goes in a few pieces, and sinks after that.
        if (aside > ASIDE)
            SlideAlong(out * (ASIDE / aside));
        else
            person.feet = to + out;
        return true;
    }

    // The ground that his foot meets between a step over his feet and `below` under them. `wall` is set when that is
    // higher than `from` and too steep to climb: the direction in which it stops him.
    Hit FindGround(float from, Vec& wall, float below = 0)
    {
        wall = {};
        reach = shape.step + below + 40;
        const Vec top{person.feet.x, person.feet.y, person.feet.z + shape.step * 1.5f};
        Hit hit = query.Cast(*person.foot, top, {0, 0, -reach});
        if (!hit.found)
            return hit;
        TakeSurface(hit);
        if (steepHit && HeightOf(hit) > from + 0.05f)
        {
            wall = Flat(hit.normal);
            if (Length(wall) < 0.01f)
                wall = Flat(person.feet - hit.point);
            wall = Length(wall) > 0.001f ? wall * (1 / Length(wall)) : Vec{0, 0, 1};
        }
        return hit;
    }

    // Whether he can climb what his foot meets. The edge of a stair is steep to the cone, but behind it lies a flat
    // top.
    void TakeSurface(Hit& hit)
    {
        steepHit = edgeHit = false;
        if (hit.normal.z >= walkable)
            return;
        Vec out = Flat(hit.point - person.feet);
        const float length = Length(out);
        out = length > 0.01f ? out * (1 / length) : Flat(hit.normal) * -1;
        const Hit behind = query.Ray(hit.point + out * 1.0f + Vec{0, 0, 2}, {0, 0, -4});
        edgeHit = behind.found && behind.normal.z >= walkable;
        steepHit = !edgeHit;
    }

    void Stand(const Hit& ground)
    {
        person.support = {ground.body, ground.id, ground.normal, edgeHit, steepHit};
        person.onGround = true;
        person.carriedAt = person.feet;
        if (steepHit && ground.normal.z < STEEPEST)
            Leave();
    }

    // What lies near his feet on any side that can carry him.
    Hit Around() const
    {
        const float top = person.feet.z + shape.step + CARRIED;
        const float way = shape.step + 2 * CARRIED;
        return query.CastDown(*person.disc, {person.feet.x, person.feet.y, top + DISC}, way, STEEPEST);
    }

    // Nothing touches his foot, but he counts as on the ground as long as something carries his edge.
    void Hold(const Hit& below)
    {
        // The further who walks sank beside an edge, the further out it still holds him, down to a step and a little.
        const Vec gone = person.feet - person.carriedAt;
        const bool holds = Length(wanted) > 0.01f || (below.found && HeightOf(below) > person.feet.z - shape.step);
        const bool beside =
            holds && -gone.z < shape.step + 1.5f * CARRIED && Length(Flat(gone)) < 0.6f * shape.radius - gone.z * 0.5f;
        const Hit hit = Around();
        if (!hit.found && !beside)
        {
            Fall();
            return;
        }
        if (!hit.found)
        {
            person.support.edge = true;
            return;
        }
        // On the way down along a slope it is the slope that holds him, and otherwise the edge of something higher.
        const bool face = below.found && !edgeHit && Dot(below.normal, hit.point - below.point) < 1.5f;
        if (face && -gone.z > 0)
        {
            const Vec& n = below.normal;
            const Vec d = person.feet - below.point;
            const float over = d.z + (n.x * d.x + n.y * d.y) / n.z;
            if (over > OVER + ALONG * Length(Flat(n)) / n.z)
            {
                Fall();
                return;
            }
        }
        person.support = {hit.body, hit.id, hit.normal, !face, hit.normal.z < walkable};
    }

    // What the ground leaves of his speed.
    float LeftOf(const Vec& way) const
    {
        const Support& s = person.support;
        if (s.edge)
            return s.climbs ? CLIMB : EDGE;
        return s.steep && Dot(way, s.normal) > 0.5f * Length(way) * Length(Flat(s.normal)) ? STEEP : s.normal.z;
    }

    // He falls from here, and begins anew.
    void Fall()
    {
        const float left = LeftOf(wanted);
        person.speed = {wanted.x * left, wanted.y * left, 0};
        Leave();
        person.steer = STEER_FALL;
    }

    void Leave()
    {
        person.onGround = false;
        person.airTime = 0;
        person.hardTime = 0;
        person.support = {};
    }

    void Land()
    {
        person.onGround = true;
        person.speed.z = std::min(0.0f, person.speed.z);
        landed = true;
    }

    void CountHardFall(float t)
    {
        // From the moment within this piece at which he falls fast enough.
        const float over = -person.speed.z + rules.gravity * t - rules.hardSpeed;
        if (over > 0)
            person.hardTime += std::min(t, over / rules.gravity);
    }

    Person& person;
    const Queries query;
    const Settings& rules;
    const Shape& shape;
    float walkable = 0;
    float reach = 0;
    bool pushed = false; // Something steep moved him aside while he sank.
    bool edgeHit = false, steepHit = false;

public:
    Vec wanted;
    bool landed = false;
};

Person::Person(const Settings& his) : settings(his) {}

void Person::SetDown(const Vec& place)
{
    feet = {place.x, place.y, place.z + settings.shape.sink};
    carriedAt = feet;
    speed = {};
    support = {};
    onGround = true;
    airTime = hardTime = 0;
    outcome = {};
    outcome.place = place;
}

const Outcome& Person::Step(const World& world, const Ask& ask, float seconds)
{
    if (!(seconds > 0))
        return outcome;
    const Vec before = feet;
    Move move(*this, world);
    move.wanted = Flat(ask.speed);
    move.Free();

    const bool jumps = ask.jump > 0 && onGround && (!support.steep || settings.jumpsFromSteepGround);

    outcome.hardTime = 0;
    const int pieces = std::max(1, static_cast<int>(std::ceil(seconds / LONGEST_STEP - 0.01f)));
    const float t = seconds / static_cast<float>(pieces);
    for (int i = 0; i < pieces; ++i)
    {
        if (onGround)
            move.Ground(ask, t);
        else
        {
            airTime += t;
            move.Air(ask, t);
        }
        if (move.landed)
        {
            outcome.hardTime += hardTime;
            hardTime = 0;
            move.landed = false;
        }
    }

    if (jumps)
        move.Jump(ask);

    outcome.place = {feet.x, feet.y, feet.z - settings.shape.sink};
    outcome.speed = (feet - before) * (1 / seconds);
    outcome.state = jumps ? State::JumpBegins : onGround ? State::Ground : State::Air;
    outcome.mayJump = onGround && (!support.steep || settings.jumpsFromSteepGround);
    outcome.airTime = onGround ? 0 : airTime;
    outcome.standsOn = onGround ? support.body : JPH::BodyID();
    outcome.standsOnPart = support.part;
    return outcome;
}
} // namespace walking
} // namespace septim
