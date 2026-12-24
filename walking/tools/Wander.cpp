#include "Wander.h"

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>

using namespace septim::walking;

namespace scene
{
namespace
{
float Apart(const Vec& a, const Vec& b)
{
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
}

// Is there a surface between two points?
bool Between(const World& world, Vec a, Vec b, float up)
{
    const float u = world.unit;
    const JPH::RVec3 from(a.x * u, a.y * u, (a.z + up) * u), to(b.x * u, b.y * u, (b.z + up) * u);
    if ((to - from).IsNearZero())
        return false;
    JPH::RayCastResult hit;
    return world.query->CastRay(JPH::RRayCast(from, JPH::Vec3(to - from)), hit);
}

// Are most surfaces around it seen from behind?
bool Outside(const World& world, const Vec& at, float up)
{
    const float u = world.unit;
    int front = 0, behind = 0;
    for (int i = 0; i < 60; ++i)
    {
        // Evenly over all directions.
        const float z = 1 - (static_cast<float>(i) + 0.5f) / 30, flat = std::sqrt(1 - z * z);
        const float turn = static_cast<float>(i) * 2.3999632f;
        const JPH::RRayCast ray(JPH::RVec3(at.x * u, at.y * u, (at.z + up) * u),
                                JPH::Vec3(flat * std::sin(turn), flat * std::cos(turn), z) * (3000 * u));
        JPH::RayCastResult hit;
        if (!world.query->CastRay(ray, hit))
            continue;
        const JPH::BodyLockRead lock(*world.bodies, hit.mBodyID);
        if (lock.Succeeded())
            ++(lock.GetBody()
                           .GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, ray.GetPointOnRay(hit.mFraction))
                           .Dot(ray.mDirection) > 0
                   ? behind
                   : front);
    }
    return behind > front;
}

// Does any way lead on from here? Also with a jump, if he can, and also when he turns to it first.
bool GetsAway(const World& world, const Person& person, const Ask& now, float highest)
{
    const Vec from = person.Now().place;
    for (const bool turns : {false, true})
        for (const float jump : {0.0f, std::min(69.0f, highest)})
            for (int i = 0; i < 16; ++i)
            {
                Person other = person;
                Ask ask = now;
                const float turn = static_cast<float>(i) * 3.14159265f / 8;
                ask.speed = {250 * std::sin(turn), 250 * std::cos(turn), 0};
                ask.jump = jump;
                if (turns)
                    ask.heading = turn;
                for (int frame = 0; frame < 60; ++frame)
                {
                    if (Apart(other.Step(world, ask, 1.0f / 60).place, from) > 20 && frame > 40)
                        return true;
                    ask.jump = 0;
                }
            }
    return false;
}
} // namespace

void Wander(const Scene& place, const std::vector<Vec>& starts, const Settings& settings, std::uint32_t seed,
            float seconds, Report& report, float highest)
{
    std::mt19937 random(seed);
    const auto any = [&](float from, float to)
    { return from + (to - from) * static_cast<float>(random() % 65536) / 65536.0f; };
    const World world = place.World();
    Person person(settings);
    const Vec start = starts[random() % starts.size()];
    person.SetDown(start);
    ++report.walks;

    // An even rate, a tenth of a second always, or anything between.
    const float frames[] = {1.0f / 30, 1.0f / 60, 1.0f / 144, 0.1f, 0, 0};
    const float even = frames[random() % 6];
    const Shape& shape = settings.shape;
    Ask ask;
    float until = 0, eager = 0, still = 0, inside = 0, wish = 0;
    bool wasInside = false;
    Vec rested = start;
    const auto tell = [&](const char* what, int& count, float time)
    {
        ++count;
        if (report.first.size() >= 12)
            return;
        const Vec at = person.Now().place;
        char text[200];
        std::snprintf(text, sizeof text, "%s: seed %u after %.2f s at %.1f %.1f %.1f, frames of %.4f, asked %.0f %.0f",
                      what, seed, time, at.x, at.y, at.z, even, ask.speed.x, ask.speed.y);
        report.first.push_back(text);
    };
    for (float time = 0; time < seconds;)
    {
        const float frame = even > 0 ? even : any(0, 1) < 0.1f ? 0.1f : any(1.0f / 240, 1.0f / 20);
        if (time >= until)
        {
            until = time + any(0.2f, 2.0f);
            const float speeds[] = {0, 80, 112, 334, 334, 334};
            wish = speeds[random() % 6];
            ask.heading = any(0, 6.2831853f);
            ask.speed = {wish * std::sin(ask.heading), wish * std::cos(ask.heading), 0};
            eager = highest <= 0 || any(0, 1) < 0.5f ? 0.0f : any(0.1f, 1.0f);
        }
        const float heights[] = {69, 114, 164};
        ask.jump = person.Now().mayJump && any(0, 1) < eager * frame * 3 ? std::min(highest, heights[random() % 3]) : 0;
        ask.knockTime = any(0, 1) < frame * 0.1f ? 0.2f : 0;
        ask.knock = {any(-300, 300), any(-300, 300), 0};

        const Vec before = person.Now().place;
        const Vec at = person.Step(world, ask, frame).place;
        time += frame;
        ++report.steps;

        if (!std::isfinite(at.x + at.y + at.z))
        {
            tell("nowhere", report.through, time);
            return;
        }
        // While he comes out of something in which he began, he may go through its sides.
        const bool in = !person.HasRoom(world, at, person.Now().heading);
        inside = in ? inside + frame : 0;
        if (inside > 0.5f && inside - frame <= 0.5f)
            tell("inside", report.inside, time);
        const float up = shape.sink + shape.step + 2, high = shape.height * 0.8f;
        if (!in && !wasInside && time > 0.5f && Between(world, before, at, up) && Between(world, before, at, high))
            tell("through", report.through, time);
        wasInside = in;

        if (Apart(at, rested) > 5 || wish == 0)
        {
            rested = at;
            still = 0;
        }
        still += frame;
        if (still > 1)
        {
            if (!GetsAway(world, person, ask, highest))
            {
                tell("stuck", report.stuck, time);
                return;
            }
            still = 0;
        }
        if (at.z < start.z - 5000)
            return; // Over the end of the scene.
    }
}

void SetDown(const Scene& place, const std::vector<Vec>& starts, const Settings& settings, std::uint32_t seed,
             SetDowns& report)
{
    std::mt19937 random(seed);
    const auto any = [&](float from, float to)
    { return from + (to - from) * static_cast<float>(random() % 65536) / 65536.0f; };
    const World world = place.World();
    const Vec start = starts[random() % starts.size()];
    // A walk of some seconds, to be anywhere.
    Person person(settings);
    person.SetDown(start);
    Ask ask;
    for (int i = 0; i < 6; ++i)
    {
        const float turn = any(0, 6.2831853f);
        ask.speed = {250 * std::sin(turn), 250 * std::cos(turn), 0};
        for (int frame = 0; frame < 30; ++frame)
            person.Step(world, ask, 1.0f / 60);
    }
    for (int frame = 0; frame < 120; ++frame)
        person.Step(world, {}, 1.0f / 60);
    const Vec here = person.Now().place;
    const auto tell = [&](const char* what, const Vec& at, const Vec& now)
    {
        char text[200];
        std::snprintf(text, sizeof text, "%s: seed %u at %.1f %.1f %.1f, then %.1f %.1f %.1f", what, seed, at.x, at.y,
                      at.z, now.x, now.y, now.z);
        if (report.first.size() < 12)
            report.first.push_back(text);
    };
    if (person.Now().state == State::Ground && person.Now().mayJump && person.HasRoom(world, here))
    {
        ++report.well;
        Person again(settings);
        again.SetDown(here);
        const Vec now = again.Step(world, {}, 1.0f / 60).place;
        if (Apart(now, here) > 1)
        {
            ++report.moved;
            tell("moved", here, now);
        }
    }

    // Beyond the first surface in some direction.
    const float turn = any(0, 6.2831853f), high = settings.shape.height * 0.6f, u = world.unit, far = 1500;
    const Vec ahead{std::sin(turn), std::cos(turn), 0};
    JPH::RayCastResult hit;
    if (!world.query->CastRay(JPH::RRayCast(JPH::RVec3(here.x * u, here.y * u, (here.z + high) * u),
                                            JPH::Vec3(ahead.x, ahead.y, 0) * (far * u)),
                              hit))
        return;
    const float beyond = hit.mFraction * far + any(-15, 80);
    const Vec at{here.x + ahead.x * beyond, here.y + ahead.y * beyond, here.z + any(-10, 40)};
    if (person.HasRoom(world, at))
        return;
    ++report.inside;
    person.SetDown(at);
    // Where room is hard to find, that takes more than one step.
    bool room = false;
    int steps = 0;
    for (; steps < 300 && !room; ++steps)
    {
        const auto begin = std::chrono::steady_clock::now();
        person.Step(world, {}, 1.0f / 60);
        const std::chrono::duration<double, std::micro> one = std::chrono::steady_clock::now() - begin;
        report.lettingOut.push_back(one.count());
        room = person.HasRoom(world, person.Now().place);
    }
    report.stepsToGetOut.push_back(steps);
    const Vec there = person.Now().place;
    const auto next = std::chrono::steady_clock::now();
    for (int frame = 0; frame < 60; ++frame)
        person.Step(world, {}, 1.0f / 60);
    const std::chrono::duration<double, std::micro> rest = std::chrono::steady_clock::now() - next;
    if (room && Outside(world, there, high))
    {
        ++report.outside;
        tell("outside", at, there);
    }
    report.later += rest.count();
    report.steps += 60;
    for (int frame = 0; frame < 300 && person.Now().state == State::Air; ++frame)
        person.Step(world, {}, 1.0f / 60);
    if (person.Now().state == State::Air)
        ++report.fell;
    else if (room && GetsAway(world, person, {}, 69))
        ++report.out;
    else
    {
        ++report.left;
        tell(room ? "cannot go on" : "inside", at, there);
    }
}
} // namespace scene
