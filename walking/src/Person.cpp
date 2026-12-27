#include "septim/walking/Person.h"

#include "Queries.h"

#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/Shape/TaperedCylinderShape.h>

#include <algorithm>
#include <vector>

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
constexpr float SLIPS_OUT = 7.3f;   // Off the edge of something steep he slides so fast aside,
constexpr float SLIPS_DOWN = 13.0f; // and down at most: his foot stays on it, and that makes it 12.
constexpr float SHARP = 3.0f;       // So far beside it the ground lies this much lower than along a slope.
constexpr float STEEP = 0.8f;       // and down a slope that is too steep to climb.
constexpr float STEER_JUMP = 0.1f;  // Seconds in the air until a third of the difference to the wish is left,
constexpr float OVER = 8.6f;        // Over a slope he still counts as on it up to this height,
constexpr float ALONG = 15.5f;      // and this much times its steepness.
constexpr float STEER_FALL = 0.8f;  // and for who walked over an edge.
constexpr float CORNER = 1.5f;      // How far beside his middle a corner may end that he still goes round.
constexpr float ASIDE = 1.5f;       // How far at once something beside him pushes who sinks.
constexpr float JUMP = 0.965f;      // How much of the height asked he rises.
constexpr float DROP = 26.0f;       // Who fell from an edge gets up another that is at most this much higher.
constexpr float PUSHES = 0.25f;     // What is left of his speed when he pushes somebody, and how fast he goes aside.
constexpr float PATIENCE = 1.0f;    // Seconds that somebody who gives way can hold him up. Then he goes through.
constexpr float WITHIN = 4.0f;      // Who is this deep in somebody already goes through at once.
constexpr float SLIDES = 200.0f;    // How fast he slides off somebody who stands, and climbs over him at most
constexpr float OVER_HIM = 100.0f;  // on the way.
constexpr float LIES = 0.3f;        // So many seconds he is held up by the back of that one,
constexpr float LETS_GO = 0.8f;     // and after so many he goes where he wants, through everybody.
constexpr float LOOKS = 0.1f;       // He looks for another way after this long at least.
constexpr int QUESTIONS = 60;       // So many places he looks at then.
constexpr float BESIDE = 160.0f;    // As far away as he looks for a place beside somebody,
constexpr float UNDER_HIM = 250.0f; // and as far down.
constexpr float PEN = 60.0f;        // Who can go no further than this on any side is shut in.
constexpr float FASTEST = 400.0f;   // With what he runs himself, he gets out of somebody at most this fast:
constexpr float GETS_OUT = 240.0f;  // by itself no faster than this,
constexpr float LEAST = 75.0f;      // and never slower than this.
constexpr float FAR = 200.0f;       // What carries him takes him along unless it goes this far at once.
constexpr float UNDER = 5.0f;       // Who begins to swim has his place this far under the surface,
constexpr float COMES_UP = 17.0f;   // Who walks on water comes up so fast from under it, and sinks so when that ends.
constexpr float RAISED = 35.0f;     // when that is not further than this. From there he can jump out, too.
constexpr float CLEAR = 8.0f;       // A broad belly stays this far over a slope, so that a quick step does not hit it.
constexpr float TURNS = 0.2f;       // A long animal turns in pieces of this many radians.
constexpr float WAITS = 0.25f;      // So many seconds something holds it before it draws itself in, and before it
constexpr float DRAWS = 360.0f;     // stretches again. It does both this fast,
constexpr float PIECE = 8.0f;       // in pieces of about this.
constexpr float AWAY = 5.0f;        // Who does not come this far away is held.
constexpr float HELD = 0.5f;        // Seconds in a crevice after which he may go back.
constexpr float JUMPS_BACK = 69.0f; // The lowest jump of a person.
constexpr float FAR_BACK = 300.0f;  // From how far he still goes back out of a crevice, and how fast at least.
constexpr float SLOW = 100.0f;
constexpr float PLAY = 2.0f;    // Who can slide down no further than this is wedged in.
constexpr float STAIRS = 2.1f;  // How steep stairs may be: he runs up 24 high and 12 deep.
constexpr float INSIDE = 2.0f;  // Who is less deep in something has room there: the next step pushes him out.
constexpr float SEES = 2000.0f; // Who is in a rock sees it from behind on every side, when it is not bigger than this.
constexpr float OUT = 400.0f;   // As far as he is let out of something at most,
constexpr float AGAIN = 5.0f;   // and this many seconds later once more, when there was no room.
// What looking at a place costs, and how much of that fits in one step. Measured: 15 to 27 microseconds inside
// something, up to 360 in the midst of many triangles; less than one where he has room but no ground; 15 to 30 for all
// questions.
constexpr int FULL = 10, EMPTY = 1, ALL = 10, IN_A_STEP = 240;
constexpr float DEEPEST = 2000.0f; // There must be ground under that place, at most so far.
constexpr float LEAN = 0.1f;       // Seconds until a third of a new lean is left.
constexpr float AT_ONCE = 12.0f;   // Who goes after his body looks for ground after so much of his way at most,
constexpr float MOST_PARTS = 64;   // but no more often than this in a piece of a step.
constexpr float STOPPED = 0.05f;   // Something stops him when he comes no further than this part of what he asks.

const float NOT_LONG = 0;

float CosineOf(float degrees) { return std::cos(degrees * 3.14159265f / 180); }
} // namespace

class Person::Move
{
public:
    Move(Person& p, const World& w)
        : person(p), query(w, p.heading, p.settings.shape.radius + 1, p.reaches),
          alone(w, p.heading, p.settings.shape.radius + 1, NOT_LONG), rules(p.settings), shape(p.settings.shape),
          unit(w.unit)
    {
        walkable = CosineOf(shape.slope);
        if (p.builtFor != w.unit)
            Build();
    }

    // The shapes of him, as long as he is now.
    void Build()
    {
        const float apart = std::min(shape.feet, person.reaches);
        person.body = Body(person.reaches, apart);
        person.oneRound = person.reaches > 0 ? Body(0, 0) : person.body;
        JPH::StaticCompoundShapeSettings discs, cones;
        const float u = unit;
        for (const float at : {apart, -apart})
        {
            discs.AddShape(JPH::Vec3(0, 0, at * u), JPH::Quat::sIdentity(),
                           new JPH::CylinderShape(DISC * u, (shape.radius + WIDER) * u, 0));
            cones.AddShape(JPH::Vec3(0, 0, at * u), JPH::Quat::sIdentity(),
                           Cone(shape.step, FootRadius(shape.step), shape.tip));
            if (apart <= 0)
                break;
        }
        person.disc = discs.Create().Get();
        person.foot = cones.Create().Get();
        person.builtFor = u;
    }

    JPH::RefConst<JPH::Shape> Cone(float height, float top, float bottom) const
    {
        return JPH::TaperedCylinderShapeSettings(height / 2 * unit, top * unit, bottom * unit, 0).Create().Get();
    }

    // What walls meet.
    JPH::RefConst<JPH::Shape> Body(float far, float stands) const
    {
        // From the shoulders up he narrows. What is broad for its feet narrows below too, so that it stands on a slope.
        const float shoulders = shape.height - shape.head, middle = (shape.height + shape.step) / 2;
        const float rise = 1 / std::tan((90 - shape.slope - 1) * 3.14159265f / 180);
        const float below = stands + shape.tip - far;
        const float belly = std::min(shoulders - 1, (shape.radius - below) * rise + CLEAR);
        const float low = std::max(shape.step, belly);
        // A nose far before the feet begins so high that it stays over a slope too.
        constexpr float THIN = 1;
        const float begins = std::clamp((THIN - below) * rise + CLEAR, shape.step, low);
        JPH::StaticCompoundShapeSettings whole;
        // One layer of him: a round, or two with flat sides between them. The -z of a shape is ahead.
        const auto add = [&](float from, float to, float top, float bottom, float apart)
        {
            const float up = ((from + to) / 2 - middle) * unit, half = (to - from) / 2 * unit, z = apart * unit;
            const JPH::RefConst<JPH::Shape> round =
                top == bottom ? new JPH::CylinderShape(half, top * unit, 0) : Cone(to - from, top, bottom);
            whole.AddShape(JPH::Vec3(0, up, -z), JPH::Quat::sIdentity(), round);
            if (apart <= 0)
                return;
            whole.AddShape(JPH::Vec3(0, up, z), JPH::Quat::sIdentity(), round);
            JPH::Array<JPH::Vec3> corners;
            for (const float x : {-1.0f, 1.0f})
                for (const float along : {-z, z})
                {
                    corners.push_back(JPH::Vec3(x * top * unit, half, along));
                    corners.push_back(JPH::Vec3(x * bottom * unit, -half, along));
                }
            const auto between = JPH::ConvexHullShapeSettings(corners, 0).Create();
            if (between.IsValid())
                whole.AddShape(JPH::Vec3(0, up, 0), JPH::Quat::sIdentity(), between.Get());
        };
        add(low, shoulders, shape.radius, shape.radius, far);
        add(shoulders, shape.height, shape.tip, shape.radius, far);
        if (low > begins + 0.1f)
            add(begins, low, shape.radius, std::max(THIN, below + (begins - CLEAR) / rise), far);
        // Under it a shorter belly: that meets a step that is too high.
        const float most = far + below + (shape.step - CLEAR) / rise, broad = std::min(shape.radius, most);
        if (begins > shape.step + 0.1f)
            add(shape.step, begins, broad, broad, most - broad);
        return whole.Create().Get();
    }

    // After the frame in which the jump begins: that one is still on the ground, or in the water.
    void Jump(const Ask& ask, float height)
    {
        person.leaps = person.inWater;
        person.inWater = person.afloat = false;
        person.speed = {ask.speed.x, ask.speed.y, std::sqrt(2 * gravity * height * JUMP)};
        Leave();
        person.steer = STEER_JUMP;
    }

    void Ground(const Ask& ask, float t)
    {
        mayPush += LEAST * t;
        Vec way = Flat(ask.speed);
        const Vec others = Pushed(ask, t);
        const bool asked = Length(way) + Length(others) > 0.01f;
        const Support under = person.support;
        // Along the ground, not over it, so on a slope there is less left. Up a slope it is a little less again.
        const Vec uphill = Flat(under.normal) * -1;
        way = way * LeftOf(way) + others;
        const float steep = Length(uphill);
        float up = 0;
        bool clings = false; // To ground that is too steep: he creeps down, and does not fall.
        bool sharp = false;  // To the edge of that: he slides off.
        if (!under.edge && steep > 0.01f)
        {
            up = Dot(way, uphill) / steep;
            if (up > 0)
                way = way - uphill * (up / steep * (under.steep ? 1 : 0.09f * steep * steep));
            if (under.steep && under.touches && up <= 0.01f && Length(under.slips) > 0)
            {
                // Off a sharp edge he slides faster. Not who pushes on towards it: he would come back onto it, again
                // and again.
                clings = sharp = true;
                way = way + under.slips * std::max(0.0f, SLIPS_OUT - Dot(way, under.slips));
            }
            else if (under.steep && under.touches && up > -0.1f * Length(way) - 0.01f)
            {
                clings = true;
                if (up <= 0.01f)
                    way = way - uphill * (rules.creep * under.normal.z / steep);
            }
        }

        const Vec before = person.feet;
        Hit ground = Along(way, t);

        const float height = ground.found ? HeightOf(ground) : 0;
        float sink = person.speed.z;
        if (sharp)
            sink = -SLIPS_DOWN;
        else if (clings)
            sink = up > 0.01f ? 0 : -rules.creep * steep;
        else if (asked)
            sink -= gravity * t;
        else
            sink = -rules.settle;
        const float fallen = before.z + sink * t;
        if (person.stairs && HeldByStairs(std::max(fallen, ground.found ? height : fallen)))
            return;
        if (ground.found && height >= fallen)
        {
            // Carried. On the way down along a slope he keeps the speed of it, so that he does not leave it.
            if (height > person.feet.z + 0.01f && !Lift(height - person.feet.z))
            {
                // Who is lower than the ground already, as when he turned or drew himself in under a ceiling, may go
                // to where it is no higher.
                const Vec there = person.feet;
                person.feet = before;
                person.speed.z = 0;
                Vec wall;
                const Hit here = FindGround(before.z, wall);
                if (here.found && HeightOf(here) > std::max(before.z, height - 0.02f) + 0.01f)
                    person.feet = there;
                return;
            }
            if (height > person.feet.z - 0.5f)
                person.feet.z = height;
            else if (!Sink(height, true) || person.feet.z > height)
            {
                person.speed.z = 0; // First aside, for something that is in his way there.
                return;
            }
            Stand(ground);
            person.support.touches = true;
            person.support.climbs = person.support.edge && height > before.z + 0.01f;
            const Vec& n = person.support.normal;
            const Vec gone = person.feet - before;
            // Only as far as he really went down: at the top of a slope he may touch it before he goes along it.
            const float along = std::max(-(n.x * gone.x + n.y * gone.y) / n.z, gone.z);
            person.speed.z = person.support.edge ? 0 : std::min(0.0f, along / t);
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

    // He hangs in the water and goes wherever he wants. Nothing is a wall to him because it is steep: what he meets
    // turns his way along its face, up and down too. So he comes over a rock. But that never takes him out of the
    // water; only a bottom that he can walk on does.
    void Swim(const Ask& ask, float t)
    {
        const Vec before = person.feet, way = Flat(ask.speed) + Pushed(ask, t);
        const float up = ask.speed.z * t, rises = std::max(0.0f, up);
        const float highest = std::max(ask.surface - UNDER + shape.sink - shape.swims, before.z + rises);
        const Vec wish = way * t + Vec{0, 0, rises};
        Glide(wish, highest);
        Vec wall;
        const Hit under = FindGround(person.feet.z, wall);
        const float flat = Length(Flat(wish)), into = -Dot(Flat(wish), under.normal);
        if (under.found && steepHit && HeightOf(under) > person.feet.z && into > 0)
        {
            // Steep ground lifts him too, and he keeps his line. But up along it he goes no faster than on his way.
            person.feet = before;
            Glide(wish * (1 / std::hypot(1.0f, into / (flat * std::max(under.normal.z, 0.1f)))), highest);
        }
        if (!OverTheBottom(highest))
        {
            // Something over him leaves no room, or it is steep and the water ends: here it is a wall after all.
            person.feet = before;
            const Hit ground = Along(way, t);
            const float bottom = ground.found ? HeightOf(ground) - person.feet.z : 0;
            if (bottom > 0 && Lift(bottom))
                person.feet.z += bottom;
        }
        if (up < 0)
            Dive(up);
    }

    // His feet do not go into the bottom: it lifts him, or it pushes him aside where it is steep and the water ends.
    // False when neither can be.
    bool OverTheBottom(float highest)
    {
        Vec wall;
        for (int tries = 0; tries < 4; ++tries)
        {
            const Hit ground = FindGround(person.feet.z, wall);
            const float bottom = ground.found ? HeightOf(ground) - person.feet.z : 0;
            if (bottom <= 0)
                return true;
            if (bottom > shape.step + 1)
                return false;
            const float room = highest - person.feet.z;
            if (!steepHit || bottom <= room)
            {
                if (!Lift(bottom))
                    return false;
                person.feet.z += bottom;
                return true;
            }
            const Vec aside = Flat(ground.normal);
            const float flat = Length(aside), far = (bottom - room) * ground.normal.z / std::max(flat, 0.01f) + GAP;
            if (flat < 0.01f || far > shape.radius)
                return false;
            SlideAlong(aside * (far / flat));
        }
        return false;
    }

    // Down, as far as the bottom, and along it where it is steep.
    void Dive(float down)
    {
        Vec wall;
        const Hit ground = FindGround(person.feet.z, wall);
        const float bottom = ground.found ? HeightOf(ground) - person.feet.z : -reach;
        if (bottom < down)
        {
            Sink(person.feet.z + down);
            return;
        }
        const Vec before = person.feet;
        if (bottom < 0)
            person.feet.z += bottom;
        if (!ground.found || !steepHit)
            return;
        const Vec left{0, 0, down - std::min(bottom, 0.0f)};
        Glide(left - ground.normal * Dot(left, ground.normal), before.z);
        if (!OverTheBottom(before.z))
            person.feet = before;
    }

    // Moves who swims, along everything that he meets, in all three directions. Not higher than `highest`.
    void Glide(const Vec& wish, float highest)
    {
        const Vec from = person.feet;
        const float whole = Length(wish);
        Vec walls[6], way = wish;
        float left = 1; // Of the wish.
        int count = 0;
        for (int tries = 0; tries < 12; ++tries)
        {
            const float length = Length(way);
            if (length < 1e-4f)
                break;
            // Where the water ends he goes on under its surface.
            const float room = std::max(0.0f, highest - person.feet.z);
            const float part = way.z > room ? room / way.z : 1, far = length * part;
            Hit hit;
            if (far > 1e-4f)
                hit = query.Cast(*person.body, BodyAt(person.feet), way * ((far + GAP) / length),
                                 person.slide.now ? Who::Nobody : Who::Everybody);
            if (person.through || !hit.within.IsInvalid() || (hit.found && query.What(hit.body) != Meets::Thing))
            {
                // Nobody climbs over somebody, but he may swim up beside him.
                Slide(Flat(way));
                const float up = std::min(std::min(way.z, wish.z * left), highest - person.feet.z);
                if (up <= 0)
                    return;
                hit = query.Cast(*person.body, BodyAt(person.feet), {0, 0, up + GAP});
                person.feet.z += hit.found ? std::max(0.0f, hit.part * (up + GAP) - GAP) : up;
                return;
            }
            Vec wall{0, 0, -1};
            float go = far;
            if (hit.found)
            {
                const Vec there = person.feet + way * ((far + GAP) / length * hit.part);
                wall = Straight(hit, there);
                if (Dot(wall, BodyAt(there) - hit.point) < 0)
                {
                    // A face always looks to his middle. This is one that he is leaving, and he grazes its edge.
                    KeepOff(wall * -1);
                    continue;
                }
                const float against = std::max(0.05f, -Dot(way, wall) / length);
                go = std::max(0.0f, std::min(far, hit.part * (far + GAP) - GAP / against));
            }
            person.feet = person.feet + way * (go / length);
            if (!hit.found && part >= 1)
                break;
            left *= 1 - go / length;
            const auto same = std::find_if(walls, walls + count, [&](const Vec& w) { return Dot(w, wall) > 0.98f; });
            if (same == walls + count)
            {
                if (count == 6)
                    break;
                ++count;
            }
            else if (hit.found)
                KeepOff(wall);
            *same = wall;
            way = Past(wish * left, walls, count);
        }
        // Nothing turns him, but he may still come round it.
        if (whole > 1e-3f && Length(person.feet - from) < 0.02f * whole)
            Slide(Flat(wish));
    }

    // A little further away from a wall, so that he comes by along its corners.
    void KeepOff(const Vec& wall)
    {
        if (!query.Cast(*person.body, BodyAt(person.feet), wall * (2 * GAP), Who::Everybody).found)
            person.feet = person.feet + wall * GAP;
    }

    // The way nearest to a wish that goes into none of the walls: free, along one of them, or along the edge between
    // two.
    static Vec Past(const Vec& wish, const Vec* walls, int count)
    {
        Vec best;
        float longest = 0;
        const auto look = [&](const Vec& way)
        {
            const float length = Length(way);
            if (length > longest &&
                std::none_of(walls, walls + count, [&](const Vec& w) { return Dot(way, w) < -1e-3f * length; }))
            {
                best = way;
                longest = length;
            }
        };
        look(wish);
        for (int i = 0; i < count; ++i)
            look(wish - walls[i] * Dot(wish, walls[i]));
        for (int i = 0; i < count; ++i)
            for (int j = 0; j < i; ++j)
            {
                const Vec &a = walls[i], &b = walls[j];
                const Vec edge{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
                look(edge * (Dot(wish, edge) / Dot(edge, edge)));
            }
        return best;
    }

    // Where the water carries his feet.
    float Level(const Ask& ask) const { return ask.surface - UNDER + shape.sink; }

    void OntoWater()
    {
        Leave();
        person.speed = {};
        person.inWater = false;
        person.afloat = true;
    }

    // The water carries him, or lets him sink when he can no longer walk on it. Where he looks does not count.
    void Float(const Ask& ask, float t)
    {
        const Vec before = person.feet, way = Flat(ask.speed) + Pushed(ask, t);
        const auto to = [&]
        {
            const float most = COMES_UP * t;
            return person.feet.z + (ask.onWater ? std::clamp(Level(ask) - person.feet.z, -most, most) : -most);
        };
        Hit ground = Along(way, t);
        if (ground.found && steepHit && HeightOf(ground) > to())
        {
            // A steep shore is a wall to him.
            const Vec away = Flat(ground.normal);
            const float steep = Length(away), into = steep > 0 ? Dot(way, away) / steep : 0;
            person.feet = before;
            ground = Along(into < 0 ? way - away * (into / steep) : way, t);
            if (ground.found && steepHit && HeightOf(ground) > to())
            {
                person.feet = before;
                ground = {};
            }
        }
        const float z = to(), up = z - person.feet.z;
        if (ground.found && HeightOf(ground) >= z)
        {
            const float height = HeightOf(ground);
            if (height > person.feet.z && !Lift(height - person.feet.z))
            {
                person.feet = before;
                return;
            }
            person.feet.z = height;
            if (ask.onWater && height < Level(ask))
                return; // A bottom that comes up under him, still in the water.
            person.afloat = false;
            Stand(ground);
        }
        else if (up > 0)
        {
            const Hit hit = query.Cast(*person.body, BodyAt(person.feet), {0, 0, up + GAP});
            person.feet.z += hit.found ? std::max(0.0f, hit.part * (up + GAP) - GAP) : up;
        }
        else if (up < 0)
            Sink(z);
    }

    // On the way over the ground into the water it carries him from its level on.
    void WalksIn(const Ask& ask, float before)
    {
        const float up = Level(ask) - person.feet.z;
        if (!ask.onWater || !person.onGround || up <= 0.01f)
            return;
        if (before >= Level(ask) - 0.01f && Lift(up))
            person.feet.z += up;
        OntoWater();
    }

    // Into the water, or out of it.
    void Water(const Ask& ask)
    {
        person.leaps = person.leaps && !person.onGround && person.speed.z > 0;
        if (ask.onWater && person.inWater)
            OntoWater();
        // The water is gone, or far under him: he falls.
        if (person.afloat && person.feet.z > (ask.onWater ? Level(ask) + UNDER : ask.surface + shape.sink))
        {
            person.afloat = false;
            person.speed = Flat(ask.speed);
            person.steer = STEER_JUMP;
        }
        const bool swims = ask.swims && !ask.onWater && !person.leaps;
        if (swims == person.inWater)
            return;
        const bool wasIn = person.afloat;
        person.inWater = swims;
        person.afloat = false;
        if (swims)
        {
            Leave();
            person.speed = {};
            const float up = ask.surface - UNDER - (person.feet.z - shape.sink + shape.swims);
            // Who was in the water already swims on from where he is.
            if (up > 0 && up < RAISED && !wasIn && Lift(up))
                person.feet.z += up;
            else if (up < 0 && up > -RAISED)
            {
                Ask down;
                down.speed.z = up;
                down.surface = ask.surface;
                Swim(down, 1);
            }
            return;
        }
        Vec wall;
        const Hit ground = FindGround(person.feet.z, wall);
        person.speed = ask.speed;
        person.steer = STEER_JUMP;
        if (ground.found && std::fabs(HeightOf(ground) - person.feet.z) < CARRIED)
            Stand(ground);
    }

    // What is long turns only as far as there is room, and aside for a wall, but not with a leap: then the rest of the
    // turn comes in the next steps. False when it can turn no further.
    bool Turn(float to)
    {
        if (person.reaches <= 0)
        {
            person.heading = to;
            return true;
        }
        float left = std::remainder(to - person.heading, 6.2831853f);
        while (std::fabs(left) > 1e-4f)
        {
            const float was = person.heading, part = std::clamp(left, -TURNS, TURNS);
            const Vec before = person.feet;
            Vec out;
            person.heading = was + part;
            bool room = query.PushOut(*person.body, BodyAt(before), shape.radius, out);
            const float aside = Length(out);
            if (room && aside > mayShift)
            {
                person.heading = was;
                const bool goes = Length(SlideAlong(out * (mayShift / aside))) > mayShift / 2;
                mayShift = 0;
                return goes;
            }
            if (room && aside > 0.01f)
            {
                mayShift -= aside;
                person.heading = was;
                SlideAlong(out);
                person.heading = was + part;
                room = query.Depth(*person.body, BodyAt(person.feet), Who::Standing) < 0.1f;
            }
            if (!room)
            {
                person.heading = was;
                person.feet = before;
                return false;
            }
            left -= part;
        }
        person.heading = to;
        return true;
    }

    // An animal that is longer than a way is wide comes round no bend in it when it is stiff. So when something holds
    // it, and a round of its breadth has a way on, it draws itself in as far as it must. Then it stretches again.
    void TurnAndBend(float to, float seconds)
    {
        mayShift = GETS_OUT * seconds;
        const bool turned = Turn(to);
        if (shape.ahead <= 0)
            return;
        person.cannotTurn = turned ? 0 : person.cannotTurn + seconds;
        // It may tremble there, so what counts is whether it comes away from a place.
        if (Length(Flat(person.feet - person.waitsAt)) > AWAY)
        {
            person.waitsAt = person.feet;
            person.waits = 0;
        }
        else if (Length(wanted) > 0)
            person.waits += seconds;
        // Once it draws itself in it does not wait for each piece.
        const bool stopped = person.drawsIn ? person.waits > WAITS / 5
                                            : person.waits > WAITS && Length(wanted) * person.waits > 3 * AWAY;
        if (turned && !stopped)
        {
            person.drawn = std::max(0.0f, person.drawn - seconds);
            if (person.drawn <= 0)
                Stretches(seconds);
            return;
        }
        // Where it has room when it stands as asked, only the way to turn is too narrow. Then it turns at once.
        const bool finishes = !turned && Finishes(to);
        person.drawsIn = person.drawsIn || finishes || (stopped && Again(person.waits, seconds) && BendsAhead());
        if (!person.drawsIn)
            return;
        person.drawn = WAITS;
        for (bool goesOn = true; goesOn && person.reaches > 0;)
        {
            person.reaches = std::max(0.0f, person.reaches - Pieces(seconds));
            Build();
            goesOn = !Turn(to) && finishes;
        }
    }

    // It was set down where it has no room, but would have when it draws itself in.
    void DrawsInAtOnce()
    {
        if (person.reaches <= 0 || Fits(person.feet, Who::Nobody) || !RoundFits() || FitsAlong(person.heading))
            return;
        while (person.reaches > 0 && !Fits(person.feet, Who::Nobody))
        {
            person.reaches = std::max(0.0f, person.reaches - PIECE);
            Build();
        }
        person.drawsIn = true;
    }

    // What he stands on takes him along.
    void Carry()
    {
        Vec now;
        if (!person.onGround || !person.carried || !query.FromBody(person.support.body, person.onBody, now))
            return;
        const Vec way = now - person.feet;
        const float length = Length(way);
        if (length < 1e-3f || length > FAR)
            return;
        // Mostly there is room at once: what stands on a lift with him went along.
        if (length < shape.radius && query.Depth(*person.body, BodyAt(now), Who::Everybody) < 0.5f)
            person.feet = now;
        else
        {
            if (Length(Flat(way)) > 1e-3f)
                SlideAlong(Flat(way));
            if (way.z < 0 || Lift(way.z))
                person.feet.z += way.z;
        }
        person.carriedAt = person.carriedAt + way;
    }

    void Remember()
    {
        person.carried = person.onGround && query.OnBody(person.support.body, person.feet, person.onBody);
    }

    // Who gives way does not hold him up for good.
    void Wait(float seconds)
    {
        float& time = person.blocked;
        if (person.through)
        {
            // At least a moment, because he begins just beside the other.
            time += seconds;
            person.through = time < 0 || query.Touches(*person.body, BodyAt(person.feet), Who::GivesWay);
            if (!person.through)
                time = 0;
            return;
        }
        time = met.IsInvalid() ? std::max(0.0f, time - seconds / 4) : time + seconds;
        person.through = time > PATIENCE;
        if (person.through)
            time = -PATIENCE / 2;
    }

    float Lean(float before, float seconds) const
    {
        const float apart = std::max({shape.feet, shape.radius / 2, shape.ahead / 2}), most = shape.step + apart * 1.2f;
        const Vec ahead{std::sin(person.heading) * apart, std::cos(person.heading) * apart, 0};
        const auto height = [&](const Vec& at)
        {
            const Hit hit = query.Ray(at + Vec{0, 0, most}, {0, 0, -2 * most});
            return hit.found ? hit.point.z : person.feet.z;
        };
        const float now =
            person.onGround ? std::atan2(height(person.feet + ahead) - height(person.feet - ahead), 2 * apart) : before;
        return now + (before - now) * std::exp(-seconds / LEAN);
    }

    bool Fits(const Vec& at, Who who) const { return query.Depth(*person.body, BodyAt(at), who) < INSIDE; }

    // On ground that is too steep he slides away, unless something holds him there, at his body or under his foot.
    // From there he may jump, so that nobody stays in a pocket for good.
    bool Wedged()
    {
        const Vec down = Flat(person.support.normal);
        const float length = Length(down);
        if (!person.onGround || !person.support.steep || length < 0.01f)
            return false;
        const Vec way = down * (PLAY / length);
        if (query.Cast(*person.body, BodyAt(person.feet), way, Who::Nobody).found)
            return true;
        const Vec before = person.feet;
        person.feet = before + way;
        Vec wall;
        const Hit ground = FindGround(before.z, wall);
        const bool holds = ground.found && HeightOf(ground) > before.z - PLAY / 4;
        person.feet = before;
        return holds;
    }

    // His body can go nowhere.
    bool Enclosed() const
    {
        for (const float x : {-1.0f, 0.0f, 1.0f})
            for (const float y : {-1.0f, 0.0f, 1.0f})
                if ((x != 0 || y != 0) &&
                    !query.Cast(*person.body, BodyAt(person.feet), Vec{x, y, 0} * PLAY, Who::Nobody).found)
                    return false;
        return true;
    }

    // Who lies in a crevice that he cannot leave goes back to where he last stood well, through what holds him,
    // when he wants to go in that direction. Not further up than a jump from good ground brings anybody, so that
    // it opens no way.
    bool Returns(float seconds)
    {
        const bool begins = !person.returns;
        // He may have stood well in the crevice itself, for as long as it took him to slide into it.
        Vec to = person.stood;
        for (int i = 0; begins && i < 2 && Length(to - person.feet) < shape.radius; ++i)
            to = person.wentOn[i];
        const Vec way = to - person.feet;
        const float length = Length(way);
        if (begins)
            person.returns = person.onGround && person.held > HELD && length < FAR_BACK && way.z < JUMPS_BACK &&
                             Dot(way, wanted) > 0 && Fits(to, Who::Nobody) &&
                             (person.support.steep || Enclosed());
        if (!person.returns)
            return false;
        person.stood = to;
        const float go = std::max(Length(wanted), SLOW) * seconds;
        // What he meets pushes him aside, and so he often comes round it. Where he comes hardly nearer that way, it
        // stops.
        person.forces = !begins && (person.forces || length > person.toGo);
        person.toGo = length - go / 10;
        person.returns = go < length;
        person.feet = person.returns ? person.feet + way * (go / length) : person.stood;
        person.speed = {};
        person.support = {};
        person.carriedAt = person.feet;
        person.held = 0;
        return true;
    }

    // But no higher than he could jump from the ground on which he last stood well. Otherwise he would climb a cliff
    // from notch to notch.
    float JumpFrom(float asked) const
    {
        return person.support.steep ? std::min(asked, person.stood.z + asked - person.feet.z) : asked;
    }

    bool Below(float deepest, float& z)
    {
        Vec wall;
        const Hit hit = FindGround(person.feet.z, wall, deepest);
        z = hit.found ? HeightOf(hit) : 0;
        return hit.found && Length(wall) == 0 && z >= person.feet.z - deepest;
    }

    void Air(const Ask& ask, float t)
    {
        mayPush += LEAST * t;
        Vec& v = person.speed;
        const float slow = person.steer, left = std::exp(-t / slow);
        const Vec wish = Flat(ask.speed);
        if (ask.afterBody)
        {
            v.x = wish.x;
            v.y = wish.y;
        }
        // The way under a speed that goes evenly towards what is asked, and under gravity.
        const Vec way{wish.x * t + (v.x - wish.x) * slow * (1 - left), wish.y * t + (v.y - wish.y) * slow * (1 - left),
                      0};
        v.x = wish.x + (v.x - wish.x) * left;
        v.y = wish.y + (v.y - wish.y) * left;
        float rise = v.z * t - gravity * t * t / 2;
        // Water that carries him ends a fall, and that never hurts.
        meetsWater = ask.onWater && rise <= 0 && person.feet.z + rise <= Level(ask);
        if (meetsWater)
            rise = std::min(0.0f, Level(ask) - person.feet.z);
        else
            CountHardFall(t);
        v.z -= gravity * t;

        const Vec before = person.feet;
        const Vec moved = Slide(way);
        const Vec others = Pushed(ask, t);
        if (Length(others) > 0)
            Slide(others * t);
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
        // Who wants nowhere, or only just began to fall, still finds the edge that he hangs over.
        const bool fell = slow == STEER_FALL && Length(wish) > 0.01f && person.carriedAt.z - person.feet.z > DROP / 2;
        const float most = fell ? DROP : 1e9f;
        mostUp = most;
        const float lowest = rise > 0 ? person.feet.z : person.slide.now ? Over(rise, t) : person.feet.z + rise;
        Hit ground = FindGround(lowest, wall, person.feet.z - lowest);
        if (Length(wall) > 0)
        {
            // The foot of a cliff in his way: straight up or down instead.
            person.feet.x = before.x;
            person.feet.y = before.y;
            v.x = v.y = 0;
            ground = FindGround(lowest, wall, person.feet.z - lowest);
            // Falling he lands on it, however steep, but not on an edge that he fell too far under. Rising he goes on.
            if (Length(wall) > 0 && (rise > 0 || ground.normal.z < STEEPEST || ground.point.z > person.feet.z + mostUp))
                ground = {};
        }
        mostUp = 1e9f;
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
            // Between that and what is over him there is no room for him. He does not get in there, unless he was as
            // deep in it already.
            const Vec there = person.feet;
            const Vec had = v;
            person.feet = before;
            v = {0, 0, std::min(v.z, 0.0f)};
            const float least = before.z + std::min(rise, 0.0f);
            const Hit old = FindGround(least, wall, before.z - least);
            const bool stands = old.found && Length(wall) == 0 && HeightOf(old) >= least;
            if (stands && HeightOf(old) - before.z >= up)
            {
                person.feet = there;
                v = had;
            }
            else if (stands && rise <= 0)
            {
                person.feet.z = std::min(before.z, HeightOf(old));
                Stand(old);
                Land();
                return;
            }
        }
        if (rise > 0)
            return;
        if (!Sink(lowest))
        {
            if (person.slide.now)
            {
                v = {};
                return;
            }
            person.support = {};
            person.support.edge = true;
            Land();
        }
        else if (pushed)
        {
            // His side came against something: a wall lets him fall on, a steep slope carries him.
            const Hit hit = Around();
            if (hit.found && hit.point.z > person.feet.z + most)
                v.x = v.y = 0; // Too far under it: he falls on, before it.
            if (!hit.found || hit.point.z > person.feet.z + most)
                return;
            person.support = {hit.body, hit.id, hit.normal, false, hit.normal.z < walkable};
            Land();
        }
    }

    // Out of what stands in him, such as a door that came against him. False when he is still in it. Out of somebody
    // he goes no faster than looks well, unless nobody saw him come there.
    bool Free(float seconds, bool atOnce)
    {
        Vec out;
        const bool room = query.PushOut(*person.body, BodyAt(person.feet), 2 * shape.radius, out, GAP, Standing());
        const bool others = query.HasOthers() && !person.slide.now;
        if (room && (!others || atOnce || Length(out) <= LEAST * seconds || !InSomebody(person.feet)))
        {
            person.feet = person.feet + out;
            mayPush = others ? -Length(out) : 0;
            return true;
        }
        if (!others || !InSomebody(person.feet))
            return Fits(person.feet, Who::Nobody);
        // Out of things at once all the same.
        Vec first;
        if (query.PushOut(*person.body, BodyAt(person.feet), 2 * shape.radius, first, GAP, Who::Nobody))
            person.feet = person.feet + first;
        if (room)
        {
            const Vec way = out - first;
            const float length = Length(way);
            if (length > 1e-3f)
            {
                const float now = std::min(length, OutOf(way * (1 / length)) * seconds);
                GoesOut(way * (now / length));
                mayPush = -now;
            }
        }
        else if (query.Depth(*person.body, BodyAt(person.feet), Who::Firm) > INSIDE)
            SlidesOff();
        return Fits(person.feet, Who::Nobody);
    }

    // Goes on sliding off somebody, until he is beside that one.
    void SlidesOn(float seconds)
    {
        SlidingOff& his = person.slide;
        if (!his.now)
            return;
        his.time += seconds;
        const float gone = Length(Flat(person.feet - his.from));
        if (IsBeside() && (!his.whole || gone >= his.far))
            his = {};
        else if (his.time > LETS_GO && Length(wanted) > 0)
        {
            his.way = {};
            his.whole = false;
        }
        else if (his.time - his.looked > LOOKS && (gone >= his.far || gone < (his.time - his.looked) * SLIDES / 2))
            SlidesOff();
    }

    // Who stands between things and somebody who gives no way, and can walk out on no side, is not held there either.
    void LooksShutIn(float seconds)
    {
        if (!query.HasOthers() || person.slide.now || !person.onGround || Length(wanted) <= 0 ||
            Length(person.feet - person.stays) > PEN / 2)
        {
            person.stays = person.feet;
            person.staysFor = 0;
            return;
        }
        person.staysFor += seconds;
        if (person.staysFor < PATIENCE)
            return;
        person.staysFor = PATIENCE - LOOKS;
        bool somebody = false;
        for (int i = 0; i < 16; ++i)
        {
            const float turn = static_cast<float>(i) * 6.2831853f / 16;
            const Hit hit = query.Cast(*person.body, BodyAt(person.feet), Vec{std::sin(turn), std::cos(turn), 0} * PEN,
                                       Who::Standing);
            if (!hit.found)
                return;
            somebody = somebody || query.What(hit.body) == Meets::Stands;
        }
        if (somebody)
            SlidesOff(true);
    }

    // What he does while he slides is not what is asked.
    Ask Asked(const Ask& ask)
    {
        if (!person.slide.now || Length(person.slide.way) <= 0)
            return ask;
        Ask his = ask;
        const Vec way = person.slide.way * std::clamp(Dot(wanted, person.slide.way), SLIDES, FASTEST);
        his.speed = {way.x, way.y, ask.speed.z};
        if (!person.onGround)
        {
            person.speed.x = way.x;
            person.speed.y = way.y;
        }
        return his;
    }

    bool InTheWater() const { return person.inWater || person.afloat; }

    bool NearSurface(const Ask& ask) const
    {
        if (person.afloat)
            return ask.onWater && person.feet.z > Level(ask) - RAISED;
        return person.inWater && person.feet.z - shape.sink + shape.swims > ask.surface - RAISED;
    }

    // Who is inside something goes to the nearest place where there is room. Not to the other side of anything else:
    // from his middle the way there goes only through what his middle is in, and out of that once. So it opens no way
    // through a wall or a floor. Only who was just set down, and has no such place, may have been behind a wall or
    // under the ground: he comes back through that from behind.
    // This finds the lines on which he may look, and LooksOn goes along them.
    void LetOut(bool wasSetDown)
    {
        const Vec middle = BodyAt(person.feet);
        std::vector<Crossing> crossings;
        const std::vector<Holder> holders = HoldersOf(middle, crossings);
        const float deep = query.Depth(*person.body, middle, Who::Nobody);
        if (holders.empty() && deep < INSIDE)
            return;

        std::vector<Line> straight, back;
        const auto look = [&](const Vec& way)
        {
            query.Through(middle, way * OUT, crossings);
            std::vector<Holder> in = holders;
            const auto isOut = [&in]
            { return std::all_of(in.begin(), in.end(), [](const Holder& h) { return h.times == 0; }); };
            Line line{way, isOut() ? 0 : OUT, OUT, 0};
            for (const Crossing& c : crossings)
            {
                const auto holder =
                    std::find_if(in.begin(), in.end(), [&c](const Holder& h) { return h.body == c.body; });
                if (holder == in.end() || holder->times == 0)
                {
                    line.to = c.part * OUT;
                    break;
                }
                holder->times += c.leaves ? -1 : 1;
                if (isOut())
                    line.from = c.part * OUT;
            }
            Add(straight, line, deep);
            for (std::size_t i = 0; wasSetDown && i < crossings.size(); ++i)
                if (crossings[i].leaves)
                    Add(back,
                        {way, crossings[i].part * OUT, i + 1 < crossings.size() ? crossings[i + 1].part * OUT : OUT, 0},
                        deep);
        };
        for (const float up : {0.0f, 0.5f, 0.87f, -0.7f})
        {
            const int count = up == 0 || up == 0.5f ? 16 : 8;
            for (int i = 0; i < count; ++i)
            {
                const float turn = static_cast<float>(i) * 6.2831853f / static_cast<float>(count);
                const float flat = std::sqrt(1 - up * up);
                look({flat * std::sin(turn), flat * std::cos(turn), up});
            }
        }
        look({0, 0, 1});
        look({0, 0, -1});

        const bool behind = holders.empty() && !IsOpen(middle);
        WayOut& out = person.wayOut;
        out.looks = true;
        out.wasSetDown = wasSetDown;
        out.round = 0;
        out.left = behind ? back : straight;
        out.second = behind ? straight : back;
        out.last = straight;
    }

    // Goes on along these lines, for as long as one step may take. Then he is out, or there is no place, unless he
    // still looks.
    bool LooksOn()
    {
        WayOut& out = person.wayOut;
        const Vec before = person.feet;
        for (int left = IN_A_STEP; out.looks;)
        {
            if (Search(before, out.left, out.round < 2, left))
            {
                out.looks = false;
                Settle();
                return true;
            }
            person.feet = before;
            if (!out.left.empty())
                return false;
            ++out.round;
            out.left = out.round == 1 ? out.second : out.last;
            out.looks = out.round < 3;
        }
        return false;
    }

private:
    // A thing that a point is in, and how many times: a thing can have parts that lie in each other.
    struct Holder
    {
        JPH::BodyID body;
        int times = 0;
    };

    // A surface of triangles does not say what is inside. But from within a rock, every line to the side and up comes
    // out of it once more than it goes in. Below it may be open, because it lies on the ground.
    std::vector<Holder> HoldersOf(const Vec& point, std::vector<Crossing>& crossings) const
    {
        std::vector<Holder> holders;
        for (int i = 0; i < 13; ++i)
        {
            const float turn = static_cast<float>(i) * 0.7853982f + (i < 8 ? 0.1f : 0.5f);
            const float up = i < 8 ? 0.05f : i < 12 ? 0.7f : 1.0f, flat = std::sqrt(1 - up * up);
            query.Through(point, Vec{flat * std::sin(turn), flat * std::cos(turn), up} * SEES, crossings);
            std::vector<Holder> here;
            for (const Crossing& c : crossings)
            {
                auto holder =
                    std::find_if(here.begin(), here.end(), [&c](const Holder& h) { return h.body == c.body; });
                if (holder == here.end())
                    holder = here.insert(here.end(), Holder{c.body, 0});
                holder->times += c.leaves ? 1 : -1;
            }
            if (i == 0)
                holders = here;
            for (Holder& h : holders)
            {
                const auto same =
                    std::find_if(here.begin(), here.end(), [&h](const Holder& o) { return o.body == h.body; });
                h.times = std::min(h.times, same == here.end() ? 0 : same->times);
            }
            holders.erase(std::remove_if(holders.begin(), holders.end(), [](const Holder& h) { return h.times <= 0; }),
                          holders.end());
            if (holders.empty())
                break;
        }
        return holders;
    }

    // Before he is out of what he is in as deep as that, there is no room. Nor when a surface is nearer to his middle
    // than his side.
    void Add(std::vector<Line>& lines, Line line, float deep) const
    {
        const float side = 0.95f * shape.radius;
        line.next = std::max(std::max(1.0f, 0.9f * deep), line.from > 0 ? line.from + side : 0);
        line.to = line.to < OUT ? line.to - side : OUT;
        if (line.next < line.to)
            lines.push_back(line);
    }

    // The nearest place on any of them. Then his feet are there. `left` is how much that may still cost.
    bool Search(const Vec& from, std::vector<Line>& lines, bool mustBeOpen, int& left)
    {
        while (!lines.empty() && left > 0)
        {
            const auto line = std::min_element(lines.begin(), lines.end(),
                                               [](const Line& a, const Line& b) { return a.next < b.next; });
            const float more = Lacks(from + line->way * line->next, mustBeOpen, left);
            if (more <= 0)
                return true;
            line->next += std::max(more, 0.03f * line->next);
            if (line->next >= line->to)
                lines.erase(line);
        }
        return false;
    }

    // Can he be there, and go on from there? Then it is 0 and his feet are there, on the ground when that is a little
    // higher. Otherwise how much further he has to look at least.
    float Lacks(const Vec& at, bool mustBeOpen, int& left)
    {
        constexpr float TOUCHES = 0.05f, ELSEWHERE = 8;
        const float deep = query.Depth(*person.body, BodyAt(at), Who::Standing);
        left -= deep > TOUCHES ? FULL : EMPTY;
        if (deep > TOUCHES)
            return std::max(1.0f, 0.9f * deep);
        person.feet = at;
        if (!InTheWater() && !query.Ray(BodyAt(at), {0, 0, -DEEPEST}).found)
            return ELSEWHERE;
        left -= ALL;
        Vec wall;
        const Hit ground = FindGround(at.z, wall);
        if (Length(wall) > 0)
            return ELSEWHERE;
        if (ground.found && HeightOf(ground) > at.z)
        {
            person.feet.z = HeightOf(ground);
            if (query.Depth(*person.body, BodyAt(person.feet), Who::Standing) > TOUCHES)
                return ELSEWHERE;
        }
        return Enclosed() || (mustBeOpen && !IsOpen(BodyAt(person.feet))) ? ELSEWHERE : 0;
    }

    // Behind the walls of a room, or on top of its ceiling, most surfaces are seen from behind.
    bool IsOpen(const Vec& point) const
    {
        int front = 0, behind = 0;
        for (int i = 0; i < 14; ++i)
        {
            const float turn = static_cast<float>(i) * 0.7853982f + 0.2f;
            const float up = i < 8 ? -0.12f : i < 12 ? 0.6f : i == 12 ? 1.0f : -1.0f, flat = std::sqrt(1 - up * up);
            const Hit hit = query.Ray(point, Vec{flat * std::sin(turn), flat * std::cos(turn), up} * SEES);
            front += hit.found && !hit.behind;
            behind += hit.found && hit.behind;
        }
        return front >= behind;
    }

    // He is where his feet are now, and begins anew.
    void Settle()
    {
        person.carriedAt = person.stood = person.wentOn[0] = person.wentOn[1] = person.feet;
        person.speed = {};
        person.support = {};
        person.held = 0;
        person.carried = person.wedged = person.stairs = false;
        float ground = 0;
        if (!InTheWater() && (!Below(CARRIED, ground) || ground < person.feet.z - CARRIED))
            Leave();
    }

    // The speed that others and a knock give him now.
    Vec Pushed(const Ask& ask, float t)
    {
        Vec all = Flat(ask.push);
        if (person.knockLeft > 0)
        {
            // It dies away evenly: the middle of this piece, as far as it lasts.
            const float lasts = std::min(t, person.knockLeft);
            all = all + person.knock * ((person.knockLeft - lasts / 2) / person.knockTime * lasts / t);
            person.knockLeft -= t;
        }
        return all;
    }

    // Sideways over the ground, and what his foot meets there. Nothing when he can go nowhere.
    Hit Along(Vec way, float t)
    {
        const Vec before = person.feet;
        Slide(way * t);
        Vec wall;
        Hit ground = FindGround(before.z, wall);
        for (int i = 0; i < 2 && Length(wall) > 0; ++i)
        {
            // Higher ground that is too steep: a wall to him. But he may go away from it, and along it.
            const float into = Dot(way, wall);
            if (into > -0.01f * Length(way) && Length(way) > 0)
                return {};
            person.feet = before;
            way = i == 0 ? way - wall * into : Vec();
            Slide(way * t);
            ground = FindGround(before.z, wall);
        }
        if (Length(wall) == 0)
            return ground;
        if (Length(way) > 0 && Dot(way, wall) > -0.01f * Length(way))
            return {};
        person.feet = before;
        return {};
    }

    // Who counts for him where he cannot go through somebody. Who slides off somebody goes through.
    Who Standing() const { return person.slide.now ? Who::Nobody : Who::Standing; }
    bool InSomebody(const Vec& at) const { return query.Depth(*person.body, BodyAt(at), Who::Firm) > 0.05f; }

    // How fast he may get out of somebody that way. What he runs or flies himself counts too.
    float OutOf(const Vec& way) const
    {
        const Vec his = person.onGround ? wanted : Flat(person.speed);
        const float along = Dot(his, way), beside = Length(his - way * along);
        const float most = std::sqrt(std::max(0.0f, FASTEST * FASTEST - beside * beside)) - std::max(0.0f, along);
        return std::clamp(most, LEAST, GETS_OUT);
    }

    // As far as things let him.
    void GoesOut(const Vec& way)
    {
        const Hit hit = query.Cast(*person.body, BodyAt(person.feet), way);
        person.feet = person.feet + way * (hit.found ? hit.part * 0.9f : 1);
    }

    // Nor over somebody.
    bool IsBeside()
    {
        float low = 0;
        if (InSomebody(person.feet))
            return false;
        if (person.onGround || InTheWater() || !Below(UNDER_HIM, low) || low > person.feet.z - 1)
            return true;
        return !query.Cast(*person.body, BodyAt(person.feet), {0, 0, low - person.feet.z}, Who::Firm).found;
    }

    // He is on somebody or in somebody, and there is no room beside that one just there. Then he goes to the nearest
    // place with room, and rather where he wants to go. Without any he goes where he wants, through everybody. Who is
    // `shutIn` has room, and looks for a place behind somebody.
    void SlidesOff(bool shutIn = false)
    {
        struct Way
        {
            Vec way;
            float next, dear;
            bool met;
        };
        constexpr int WAYS = 12;
        float low = 0;
        if (person.onGround || InTheWater() || !Below(UNDER_HIM, low))
            low = person.feet.z;
        low = std::min(low, person.feet.z);
        const float wish = Length(wanted);
        std::vector<Way> ways;
        ways.reserve(WAYS + 1);
        const auto add = [&](const Vec& way)
        { ways.push_back({way, 8, wish > 0 ? 1.4f - 0.4f * Dot(way, wanted) / wish : 1, !shutIn}); };
        if (wish > 0)
            add(wanted * (1 / wish));
        for (int i = 0; i < WAYS; ++i)
        {
            const float turn = static_cast<float>(i) * 6.2831853f / WAYS;
            add({std::sin(turn), std::cos(turn), 0});
        }
        SlidingOff& his = person.slide;
        his = {true, {}, person.feet, 0, shutIn, his.time, his.time};
        person.steer = STEER_JUMP;
        for (int left = shutIn ? 2 * QUESTIONS : QUESTIONS; left > 0 && !ways.empty(); --left)
        {
            const auto way = std::min_element(ways.begin(), ways.end(), [](const Way& a, const Way& b)
                                              { return a.next * a.dear < b.next * b.dear; });
            const Vec at = person.feet + way->way * way->next;
            const float deep = query.Depth(*person.body, BodyAt({at.x, at.y, low}), Who::Firm);
            if (deep > 0.05f || !way->met)
            {
                way->met = way->met || deep > 0.05f;
                way->next += std::max(8.0f, 0.9f * deep);
                if (way->next < BESIDE)
                    continue;
            }
            else if (!query.Cast(*person.body, BodyAt(person.feet), way->way * way->next).found)
            {
                his.way = way->way;
                his.far = way->next;
                return;
            }
            ways.erase(way);
        }
    }

    // How deep who slides off somebody falls in this piece: not into that one, but over his back.
    float Over(float rise, float t)
    {
        if (person.slide.time > LIES)
            return person.feet.z + rise;
        const float up = shape.step, all = up - rise;
        const Hit hit = query.Cast(*person.body, BodyAt(person.feet + Vec{0, 0, up}), {0, 0, -all}, Who::Firm);
        if (!hit.found || hit.part <= 0)
            return person.feet.z + rise;
        const float higher = up - hit.part * all;
        const float climbs = std::min(higher, OVER_HIM * t);
        if (climbs > 0 && Lift(climbs))
            person.feet.z += climbs;
        person.speed.z = std::max(person.speed.z, std::min(0.0f, higher / t));
        return person.feet.z + std::min(0.0f, higher);
    }

    // No wider than he is himself, or it would stand on the walls of a narrow way.
    float FootRadius(float height) const
    {
        return shape.tip + std::min(height / shape.steepness, std::max(1.0f, shape.radius - shape.tip - 1));
    }
    Vec BodyAt(const Vec& his) const { return {his.x, his.y, his.z + (shape.height + shape.step) / 2}; }

    // The cone of his foot goes down from a step above his feet, where his body has shown that there is room.
    float HeightOf(const Hit& ground) const { return person.feet.z + shape.step - ground.part * reach; }

    // Moves him sideways, along walls and round their corners. Gives how far he came.
    Vec Slide(const Vec& way)
    {
        const Vec gone = SlideAlong(way);
        const float length = Length(way);
        if (length < 1e-3f || Dot(gone, way) > 0.02f * length * length || Length(gone) > 0.05f * length)
            return gone;
        // Something stands straight before him. When it ends right at his middle, he goes round it.
        const Vec ahead = way * (1 / length), aside{-ahead.y, ahead.x, 0};
        const Hit hit = query.Cast(*person.body, BodyAt(person.feet), ahead * (4 * GAP));
        if (!hit.found)
            return gone;
        const Vec from{person.feet.x, person.feet.y, hit.point.z};
        const Vec look = ahead * (person.reaches + shape.radius + 4);
        const bool left = query.Ray(from + aside * CORNER, look).found;
        const bool right = query.Ray(from - aside * CORNER, look).found;
        if (left == right)
            return gone;
        return gone + SlideAlong(aside * (left ? -0.35f * length : 0.35f * length));
    }

    // At the edge of a wall the normal of a cast can be far off, and then one edge looks like two walls. His sides are
    // round, so it goes from the point to his middle.
    Vec Straight(const Hit& hit, const Vec& at) const
    {
        const Vec axis = Towards(person.heading), from = Flat(at - hit.point);
        const Vec out = from - axis * std::clamp(Dot(from, axis), -person.reaches, person.reaches);
        const float length = Length(out);
        if (std::fabs(hit.normal.z) > 0.01f || std::fabs(length - shape.radius) > 0.02f * shape.radius)
            return hit.normal;
        const Vec normal = out * (1 / length);
        return Dot(normal, hit.normal) < 0.995f ? normal : hit.normal;
    }

    Vec SlideAlong(Vec way)
    {
        const Vec from = person.feet, wish = way;
        if (person.through)
            way = way * PUSHES;
        Vec walls[4];
        int count = 0, ducked = 0, stepped = 0;
        for (int tries = 0; count < 4 && tries < 12; ++tries)
        {
            const float length = Length(way);
            if (length < 1e-4f)
                break;
            const Hit hit = query.Cast(*person.body, BodyAt(person.feet), way * ((length + GAP) / length),
                                       person.slide.now ? Who::Nobody
                                       : person.through ? Who::Standing
                                                        : Who::Everybody);
            const JPH::BodyID in = hit.within.IsInvalid() && hit.found && hit.deep > WITHIN ? hit.body : hit.within;
            if (!person.through && !in.IsInvalid() && query.What(in) == Meets::GivesWay)
            {
                met = in;
                person.through = true;
                person.blocked = -PATIENCE / 2;
                way = way * PUSHES;
                continue;
            }
            if (!hit.found)
            {
                person.feet = person.feet + way;
                break;
            }
            Vec wall = Flat(Straight(hit, person.feet + way * ((length + GAP) / length * hit.part)));
            const float flat = Length(wall);
            const bool above = hit.point.z > BodyAt(person.feet).z; // Not an edge that his underside just passes.
            if (!person.onGround && !InTheWater() && hit.normal.z < -0.2f && above && hit.part > 0 && ducked < 2)
            {
                // In the air a ceiling that comes lower takes him down with it, and hardly any speed.
                const float go = std::max(0.0f, hit.part * (length + GAP) - GAP);
                person.feet = person.feet + way * (go / length);
                way = way * ((length - go) / length);
                const float down = Dot(way, hit.normal) / hit.normal.z;
                ++ducked;
                if (down > 0 && !query.Cast(*person.body, BodyAt(person.feet), {0, 0, -down - GAP}).found)
                {
                    person.feet.z -= down + GAP;
                    person.speed.z = std::min(person.speed.z, 0.0f);
                    continue;
                }
            }
            if (flat < 0.05f)
                wall = way * (-1 / length); // Something that hangs down to just in his way.
            else
                wall = wall * (1 / flat);
            float up = 0;
            if (person.onGround && flat > 0.5f && stepped < 2 && ClimbsStairs(hit.point, wall * -1, up) &&
                RoomAbove(up))
            {
                ++stepped;
                person.stairs = true;
                person.feet.z += up;
                continue;
            }
            // As far as leaves the gap free, measured straight from the wall.
            const float against = std::max(0.05f, -Dot(way, wall) / length);
            const float go = std::max(0.0f, std::min(length, hit.part * (length + GAP) - GAP / against));
            person.feet = person.feet + way * (go / length);
            way = way * ((length - go) / length);
            const float straight = Dot(way, wall);
            const bool soft = straight < 0 && query.What(hit.body) == Meets::GivesWay;
            if (soft)
            {
                met = hit.body;
                push = push + wall * straight; // Still a way: Step makes a speed of it.
                // Aside, to where he goes already and otherwise to the right.
                const Vec aside{-wall.y, wall.x, 0};
                const float sideways = Dot(way, aside), least = -PUSHES * straight;
                if (std::fabs(sideways) < least)
                    way = way + aside * ((sideways < -0.01f * least ? -least : least) - sideways);
            }
            // Two that look almost the same way are one, met twice: they make no corner.
            const auto same = std::find_if(walls, walls + count, [&](const Vec& w) { return Dot(w, wall) > 0.98f; });
            if (same == walls + count)
                ++count;
            else
                way = way + wall * GAP; // Along a corner of it he comes by when he keeps a little further away.
            *same = wall;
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
            if (!soft && Dot(way, wish) <= 0)
                break;
        }
        return person.feet - from;
    }

    // Where treads are less deep than he is wide, his body meets a step that is still one or two further on. That does
    // not stop him, as long as each step of the stairs is one that he can climb. `up` is how much higher he has to be.
    bool ClimbsStairs(const Vec& point, const Vec& ahead, float& up)
    {
        const float low = person.feet.z, step = shape.step;
        const Vec at{point.x, point.y, low + 2 * step + 1};
        const Hit top = query.Ray(at + ahead, {0, 0, -step - 1.5f});
        if (!top.found || top.part <= 0 || top.normal.z < walkable)
            return false;
        // The tread before it, and that it is deep enough.
        const Vec edge{point.x, point.y, top.point.z + 1};
        const Hit tread = query.Ray(edge - ahead, {0, 0, -step - 1});
        if (!tread.found || tread.normal.z < walkable || tread.point.z < low + 1)
            return false;
        const float rise = top.point.z - tread.point.z;
        const Hit front = query.Ray(edge - ahead * (rise / STAIRS), {0, 0, -step - 4});
        if (!front.found || std::fabs(front.point.z - tread.point.z) > 3)
            return false;
        up = std::max(0.0f, top.point.z - low - step) + GAP;
        person.stair = {point.x, point.y, top.point.z};
        person.stairAhead = ahead;
        return true;
    }

    // On the way down to `z` such a step still holds him, as long as his body reaches over it.
    bool HeldByStairs(float z)
    {
        const float hold = person.stair.z - shape.step + GAP;
        const float away = Dot(Flat(person.stair - person.feet), person.stairAhead);
        const Vec over = person.feet + person.stairAhead * (away + 1);
        person.stairs = z < hold && away > 0 && away < person.reaches + shape.radius + 2;
        if (!person.stairs)
            return false;
        const Hit edge = query.Ray({over.x, over.y, person.stair.z + 1}, {0, 0, -2});
        person.stairs = edge.found && (hold <= person.feet.z || RoomAbove(hold - person.feet.z));
        if (!person.stairs)
            return false;
        person.feet.z = hold;
        person.speed.z = 0;
        edgeHit = true;
        steepHit = false;
        Stand(edge);
        person.support.touches = person.support.climbs = true;
        return true;
    }

    bool RoomAbove(float up) const { return !query.Cast(*person.body, BodyAt(person.feet), {0, 0, up}).found; }

    // Is there room for him so much higher? Under a ceiling that slants he moves aside for it.
    bool Lift(float up)
    {
        const Hit hit = query.Cast(*person.body, BodyAt(person.feet), {0, 0, up});
        if (!hit.found)
            return true;
        const Vec aside = Flat(hit.normal);
        const float flat = Length(aside);
        if (up > shape.step || flat < 0.1f || hit.normal.z > 0)
            return false;
        const Vec before = person.feet;
        SlideAlong(aside * ((up * -hit.normal.z / flat + GAP) / flat));
        if (RoomAbove(up))
            return true;
        person.feet = before;
        return false;
    }

    // Down to `z`, past what is too far out to stand on. False when he does not fit there; then he stays.
    bool Sink(float z, bool groundIsNear = false)
    {
        Vec to = person.feet, out;
        to.z = z;
        bool room = query.PushOut(*person.body, BodyAt(to), shape.radius, out, 0, Standing());
        const float far = Length(out), slow = std::max(0.0f, mayPush);
        if ((!room || far > slow) && query.HasOthers() && !person.slide.now && InSomebody(to))
        {
            // Somebody does not hold him up, and pushes him aside slowly.
            if (room && far <= ASIDE)
            {
                out = out * (slow / far);
                mayPush -= slow;
            }
            else
            {
                room = query.PushOut(*person.body, BodyAt(to), shape.radius, out, 0, Who::Nobody);
                if (room && !groundIsNear)
                {
                    SlidesOff();
                    return false;
                }
            }
        }
        if (!room)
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
        if (!hit.found || HeightOf(hit) < person.feet.z - 0.1f)
            UnderTheTips(hit);
        if (!hit.found)
            return hit;
        TakeSurface(hit);
        if ((steepHit && !person.wedged && HeightOf(hit) > from + 0.05f) || HeightOf(hit) > from + shape.step + 1 ||
            hit.point.z > from + mostUp)
        {
            wall = Flat(hit.normal);
            if (Length(wall) < 0.01f)
                wall = Flat(person.feet - hit.point);
            wall = Length(wall) > 0.001f ? wall * (1 / Length(wall)) : Vec{0, 0, 1};
        }
        return hit;
    }

    // On the line across a big face from corner to corner, a cast sometimes misses it. A ray does not, and what lies
    // under the tip of a foot has stopped that foot.
    void UnderTheTips(Hit& hit) const
    {
        const float apart = std::min(shape.feet, person.reaches);
        for (const float at : {apart, -apart})
        {
            const Hit under =
                query.Ray(person.feet + Towards(person.heading) * at + Vec{0, 0, shape.step}, {0, 0, -reach});
            if (under.found && under.part > 0 && (!hit.found || under.part < hit.part))
                hit = under;
            if (apart <= 0)
                break;
        }
    }

    // Whether he can climb what his foot meets. The edge of a stair is steep to the cone, but behind it lies a flat
    // top.
    void TakeSurface(Hit& hit)
    {
        steepHit = edgeHit = false;
        slips = {};
        if (hit.normal.z >= walkable)
            return;
        Vec out = Flat(hit.normal) * -1;
        const float length = Length(out);
        out = length > 0.01f ? out * (1 / length) : Vec();
        const Hit behind = query.Ray(hit.point + out * 1.0f + Vec{0, 0, 2}, {0, 0, -4});
        edgeHit = behind.found && behind.normal.z >= walkable;
        steepHit = !edgeHit;
        if (steepHit)
            slips = OffTheEdge(hit);
    }

    // Which way he slides off steep ground that ends before his middle, or right beside what his foot meets. Nothing
    // when it goes on there, as on a mountain.
    Vec OffTheEdge(const Hit& hit) const
    {
        Vec out = Flat(person.feet - hit.point);
        if (Length(out) < shape.tip)
            out = Flat(hit.normal);
        const float length = Length(out), far = std::max(SHARP, length);
        if (length < 0.01f || hit.normal.z < STEEPEST)
            return {};
        out = out * (1 / length);
        const float slope = std::max(0.0f, Dot(out, hit.normal)) / hit.normal.z;
        const Vec beside = hit.point + out * far + Vec{0, 0, 2};
        return query.Ray(beside, {0, 0, -2 - far * slope - SHARP}).found ? Vec() : out;
    }

    void Stand(const Hit& ground)
    {
        person.support = {ground.body, ground.id, ground.normal, edgeHit, steepHit};
        person.support.slips = slips;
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
        const Vec off = below.found ? slips : person.support.slips;
        person.support = {hit.body, hit.id, hit.normal, !face, hit.normal.z < walkable};
        person.support.slips = off;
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
        const float over = -person.speed.z + gravity * t - hardSpeed;
        if (over > 0)
            person.hardTime += std::min(t, over / gravity);
    }

    // It does not look in every step.
    static bool Again(float time, float seconds)
    {
        return static_cast<int>(time / LOOKS) != static_cast<int>((time - seconds) / LOOKS);
    }

    // How much it draws in or stretches in one step.
    static float Pieces(float seconds) { return std::max(PIECE, DRAWS * seconds); }

    Vec Towards(float to) const { return {std::sin(to), std::cos(to), 0}; }

    // How far one round of him could go from there, along the ground that he stands on.
    float Reach(const Vec& from, Vec way, float far) const
    {
        const Vec& n = person.support.normal;
        if (person.onGround && !person.support.edge && !person.support.steep)
            way.z = -(n.x * way.x + n.y * way.y) / n.z;
        const Hit hit = alone.Cast(*person.oneRound, BodyAt(from), way * far, Who::Everybody);
        return hit.found ? hit.part * far : far;
    }

    // Is there a place for all its length with that heading, if it goes a little ahead or back?
    bool FitsAlong(float to) const
    {
        const float all = 2 * shape.ahead;
        const float ahead = Reach(person.feet, Towards(to), all);
        return ahead + Reach(person.feet, Towards(to) * -1, all) > all - 0.5f;
    }

    // Is the turn one that it can finish? The game may ask for all of it at once, or for a little more each frame. Then
    // that is not known, but who turns on the spot goes on. An animal that only looks at a wall turns no further.
    bool Finishes(float to) const
    {
        constexpr float LITTLE = 0.3f;
        const bool onTheSpot = person.cannotTurn > WAITS && (Length(wanted) <= 0 || person.waits > WAITS);
        return (onTheSpot && std::fabs(std::remainder(to - person.heading, 6.2831853f)) < LITTLE) || FitsAlong(to);
    }

    // It is held ahead, and beside a wall. Does the way bend there? Then it leads further in some direction than to a
    // wall straight across it, or further from as far as it could go than from here. In the open it only stands before
    // something, and a closed end leads nowhere.
    bool BendsAhead() const
    {
        constexpr float QUARTER = 1.5707963f, FURTHER = 6;
        const float far = shape.ahead, along = Dot(wanted, Towards(person.heading));
        if (Length(wanted) <= 0)
            return false;
        const float to = along >= 0 ? person.heading : person.heading + 2 * QUARTER; // The end of it that goes first.
        const auto from = [&](const Vec& at, float turn) { return Reach(at, Towards(to + turn), 2 * far); };
        if (from(person.feet, QUARTER) >= far && from(person.feet, -QUARTER) >= far)
            return false;
        const float ahead = from(person.feet, 0);
        const Vec there = person.feet + Towards(to) * std::max(0.0f, ahead - GAP);
        for (int i = 14; i > 0; --i) // A way may lead back sharply.
            for (const float turn : {QUARTER / 8 * static_cast<float>(i), -QUARTER / 8 * static_cast<float>(i)})
            {
                const float here = from(person.feet, turn);
                if ((i < 8 && here > ahead / std::cos(turn) + FURTHER) || from(there, turn) > here + FURTHER)
                    return true;
            }
        return false;
    }

    bool RoundFits() const { return alone.Depth(*person.oneRound, BodyAt(person.feet), Who::Nobody) < INSIDE; }

    void Stretches(float seconds)
    {
        const float more = std::min(shape.ahead - person.reaches, Pieces(seconds));
        if (more <= 0)
        {
            person.drawsIn = false;
            return;
        }
        const Vec way = Towards(person.heading) * more;
        for (const Vec& to : {way, way * -1})
            if (query.Cast(*person.body, BodyAt(person.feet), to, Who::Standing).found)
                return;
        person.reaches += more;
        Build();
    }

    Person& person;
    const Queries query, alone; // `alone` is for one round of him.
    const Settings& rules;
    const Shape& shape;
    const float unit;
    float walkable = 0;
    float reach = 0;
    float mayPush = 0;   // How far somebody may still push him aside in this step,
    float mayShift = 0;  // and a wall, when he turns.
    float mostUp = 1e9f; // From which height on even an edge is a wall.
    bool pushed = false; // Something steep moved him aside while he sank.
    bool edgeHit = false, steepHit = false;
    Vec slips; // The way off a sharp edge that his foot meets.

public:
    Vec wanted;
    bool landed = false;
    bool meetsWater = false; // In this piece he fell onto water that carries him.
    float gravity = 515, hardSpeed = 600;
    JPH::BodyID met; // Somebody who gives way,
    Vec push;        // and how far he pushed into that one.
};

Shape Shape::Of(float halfBreadth, float length)
{
    Shape his;
    const float half = length / 2;
    his.radius = halfBreadth;
    if (length <= 0)
    {
        // Measured at an ogre, 52 to each side: on a slope it stands 12 further from its middle than a person.
        his.tip = std::max(his.tip, (halfBreadth - 30) * 0.55f);
        return his;
    }
    // From a wall ahead it stays half its length away and 2 more.
    his.ahead = std::max(0.0f, half + 2 - GAP - halfBreadth);
    // Measured on slopes: a rat stands 18 before its middle, a wolf 20 and a horse 64.
    his.feet = std::min(his.ahead, std::max(0.0f, half * half / 190 - his.tip));
    return his;
}

Person::Person(const Settings& his) : settings(his), reaches(his.shape.ahead) {}

void Person::SetDown(const Vec& place, bool swims, float to, const Vec& his)
{
    heading = to;
    feet = {place.x, place.y, place.z + settings.shape.sink - (swims ? settings.shape.swims : 0)};
    carriedAt = feet;
    stood = wentOn[0] = wentOn[1] = feet;
    held = 0;
    returns = false;
    const bool falls = !swims && Length(his) > 0;
    speed = falls ? his : Vec();
    steer = STEER_JUMP;
    support = {};
    onGround = !swims && !falls;
    isNew = true;
    if (reaches != settings.shape.ahead)
        builtFor = 0;
    reaches = settings.shape.ahead;
    waitsAt = feet;
    cannotTurn = waits = drawn = 0;
    drawsIn = false;
    inside = 0;
    wayOut = {};
    leaps = afloat = false;
    inWater = swims;
    through = carried = wedged = stairs = false;
    slide = {};
    stays = feet;
    staysFor = 0;
    airTime = hardTime = blocked = knockLeft = 0;
    outcome = {};
    outcome.place = place;
    outcome.heading = to;
    outcome.state = swims ? State::Water : falls ? State::Air : State::Ground;
    outcome.swims = swims;
}

const Outcome& Person::Step(const World& world, const Ask& ask, float seconds)
{
    if (!(seconds > 0))
        return outcome;
    Move move(*this, world);
    // Who swims goes out of a thing by himself, as long as nothing else holds him.
    if (isNew && !inWater)
    {
        move.DrawsInAtOnce();
        move.LetOut(true);
    }
    const bool wasSetDown = isNew;
    isNew = false;
    if (wayOut.looks)
    {
        inside = move.LooksOn() || wayOut.wasSetDown ? 0 : -AGAIN;
        if (wayOut.looks)
            return StandsStill();
    }
    if (ask.afterBody)
        returns = forces = false;
    const Vec before = feet;
    move.wanted = Flat(ask.speed);
    move.gravity = ask.gravity;
    move.hardSpeed = ask.hardSpeed;
    if (ask.knockTime > 0 && knockLeft <= 0)
    {
        knock = Flat(ask.knock);
        knockTime = knockLeft = ask.knockTime;
    }
    move.Carry();
    move.TurnAndBend(ask.heading, seconds);
    inside = (returns && forces) || move.Free(seconds, wasSetDown) || returns || through ? 0 : inside + seconds;
    if (inside > HELD && (!inWater || held > HELD))
    {
        move.LetOut(false);
        inside = move.LooksOn() ? 0 : -AGAIN;
        if (wayOut.looks)
            return StandsStill();
    }
    move.Water(ask);
    move.SlidesOn(seconds);
    move.LooksShutIn(seconds);

    const bool stands = onGround && !returns && (!support.steep || wedged);
    const float jump = stands ? move.JumpFrom(ask.jump) : move.NearSurface(ask) ? ask.jump : 0;
    const bool jumps = jump > (support.steep ? 1.0f : 0.0f);
    outcome.hardTime = 0;
    const int pieces = std::max(1, static_cast<int>(std::ceil(seconds / LONGEST_STEP - 0.01f)));
    const float t = seconds / static_cast<float>(pieces);
    const bool goesBack = !slide.now && !ask.afterBody && move.Returns(seconds);
    outcome.goesBack = goesBack;
    const auto goes = [&](const Ask& all, float lasts)
    {
        const Ask his = move.Asked(all);
        const float height = feet.z;
        move.meetsWater = false;
        if (ask.onWater && onGround && height < move.Level(ask) - 0.01f)
            move.OntoWater(); // It begins while he stands on the bottom.
        if (inWater)
            move.Swim(his, lasts);
        else if (afloat)
            move.Float(his, lasts);
        else if (onGround)
        {
            move.Ground(his, lasts);
            move.WalksIn(his, height);
        }
        else
        {
            airTime += lasts;
            move.Air(his, lasts);
        }
        if (move.meetsWater && !onGround)
            move.OntoWater();
        if (move.landed)
        {
            outcome.hardTime += hardTime;
            hardTime = 0;
            move.landed = false;
        }
    };
    bool stopped = false, toAndFro = false;
    for (int i = 0; i < pieces && !goesBack; ++i)
    {
        const float far = ask.afterBody ? Length(move.wanted) * t : 0;
        const int parts = far > AT_ONCE ? static_cast<int>(std::ceil(std::min(far / AT_ONCE, MOST_PARTS))) : 1;
        const float each = t / static_cast<float>(parts);
        int left = parts;
        Vec last = feet, first = feet; // Before the last part, and before the one before that.
        for (; left > 0 && !stopped; --left)
        {
            first = last;
            last = feet;
            goes(ask, each);
            const float least = STOPPED * far / static_cast<float>(parts);
            toAndFro = left < parts && Length(Flat(feet - first)) < least;
            stopped = parts > 1 && (toAndFro || Length(Flat(feet - last)) < least);
        }
        if (left <= 0)
            continue;
        // Something is in his way. For the rest of the frame he goes on trying, but at a speed that needs no parts. In
        // a corner where he goes to and fro he stands still.
        Ask slower = ask;
        slower.speed = move.wanted * (toAndFro ? 0 : AT_ONCE / far);
        goes(slower, each * static_cast<float>(left));
    }

    if (jumps && !goesBack)
        move.Jump(ask, jump);
    move.Remember();
    move.Wait(seconds);

    outcome.place = {feet.x, feet.y, feet.z - settings.shape.sink + (inWater ? settings.shape.swims : 0)};
    outcome.heading = heading;
    outcome.speed = (feet - before) * (1 / seconds);
    const bool wet = inWater || afloat;
    outcome.swims = inWater;
    outcome.state = wet ? State::Water : jumps ? State::JumpBegins : onGround ? State::Ground : State::Air;
    wedged = Length(feet - before) < settings.creep / 2 * seconds && move.Wedged();
    if (!goesBack)
    {
        const float asked = Length(move.wanted) * seconds, came = Length(feet - before);
        // He stood well where he could go on.
        if (wet || (onGround && !support.steep && support.touches && asked > 0 && came > asked / 2))
        {
            stood = feet;
            if (Length(feet - wentOn[0]) > settings.shape.radius)
            {
                wentOn[1] = wentOn[0];
                wentOn[0] = feet;
            }
        }
        held = !slide.now && !ask.afterBody && (onGround || wet) && asked > 0 && came < asked / 10 ? held + seconds : 0;
    }
    outcome.mayJump = (onGround && (!support.steep || wedged)) || move.NearSurface(ask);
    outcome.pushes = move.met;
    outcome.push = move.push * (PUSHES / seconds);
    if (ask.afterBody && Length(outcome.push) > FASTEST)
        outcome.push = outcome.push * (FASTEST / Length(outcome.push));
    if (settings.leans)
        outcome.lean = move.Lean(outcome.lean, seconds);
    outcome.airTime = onGround || wet ? 0 : airTime;
    outcome.standsOn = onGround ? support.body : JPH::BodyID();
    outcome.standsOnPart = support.part;
    return outcome;
}

// While he looks for a way out.
const Outcome& Person::StandsStill()
{
    outcome.swims = inWater;
    outcome.state = inWater || afloat ? State::Water : onGround ? State::Ground : State::Air;
    outcome.speed = outcome.push = {};
    outcome.pushes = {};
    outcome.mayJump = outcome.goesBack = false;
    outcome.hardTime = 0;
    return outcome;
}

bool Person::HasRoom(const World& world, const Vec& place, float to, bool others)
{
    const float before = heading;
    heading = to;
    const bool room =
        Move(*this, world)
            .Fits({place.x, place.y, place.z + settings.shape.sink}, others ? Who::Everybody : Who::Nobody);
    heading = before;
    return room;
}

bool Person::FindPlace(const World& world, const Vec& from, float deepest, Vec& place, float to)
{
    Person there(settings);
    there.heading = to;
    there.feet = {from.x, from.y, from.z + settings.shape.sink};
    float z = 0;
    if (!Move(there, world).Below(deepest, z))
        return false;
    place = {from.x, from.y, z - settings.shape.sink};
    return true;
}

JPH::RefConst<JPH::Shape> Person::BodyForOthers(float radius, float height, float unit)
{
    Shape his;
    his.radius = radius;
    return BodyForOthers(his, height, unit);
}

JPH::RefConst<JPH::Shape> Person::BodyForOthers(const Shape& shape, float height, float unit)
{
    const float half = std::sqrt(0.5f), ahead = shape.ahead * unit;
    const JPH::Quat upright(half, 0, 0, half);
    const JPH::RefConst<JPH::Shape> round = new JPH::CylinderShape(height / 2 * unit, shape.radius * unit, 0);
    if (ahead <= 0)
        return JPH::RotatedTranslatedShapeSettings(JPH::Vec3::sZero(), upright, round).Create().Get();
    JPH::StaticCompoundShapeSettings all;
    all.AddShape(JPH::Vec3(0, ahead, 0), upright, round);
    all.AddShape(JPH::Vec3(0, -ahead, 0), upright, round);
    all.AddShape(JPH::Vec3::sZero(), JPH::Quat::sIdentity(),
                 new JPH::BoxShape(JPH::Vec3(shape.radius * unit, ahead, height / 2 * unit), 0));
    return all.Create().Get();
}
} // namespace walking
} // namespace septim
