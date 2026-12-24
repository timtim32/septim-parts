// How particles move.
#include "Exact.h"
#include "System.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace septim::particles::detail
{
namespace
{
// Where a force depends on the place, a long step is taken in pieces of at most this length, up to a number of pieces.
constexpr double PIECE = 1.0 / 60;
constexpr double MOST_PIECES = 240;
// The present program changes the speed first and then moves with the new speed, for a whole step. Measured at 60
// steps, that puts a particle half a step ahead with every change of its speed; under a strong drag it stops a quarter
// earlier. This keeps that, at every frame rate, for the drag and for what is the same everywhere. A force that depends
// on the place needs no such help: there the error of the present program does not grow.
constexpr float EARLY = static_cast<float>(0.5 / 60);
constexpr int MOST_HITS = 8; // In half a piece. A corner between walls could otherwise hold a particle for ever.
} // namespace

// Moves some of the particles on.
void System::Advance(std::size_t first, std::size_t last, double from, double seconds, double whole)
{
    if (!(seconds > 0) || first == last)
        return;
    if (!fine)
    {
        Glide(first, last, from, seconds, whole);
        return;
    }
    const double pieces = std::clamp(std::ceil(seconds / PIECE - 1e-6), 1.0, MOST_PIECES);
    const double h = seconds / pieces;
    // Half of the way, then the forces there, then the other half. This is exact for a pull that is the same
    // everywhere, and close to it for others, so the frame rate does not show.
    for (int n = 0; n < static_cast<int>(pieces); ++n)
    {
        const double part = (from + (n + 0.5) * h) / whole;
        Drift(first, last, static_cast<float>(h / 2), part);
        const Vec3 blown = steady * static_cast<float>(h);
        const float early = moves && walls.empty() ? EARLY : 0;
        if (Dot(blown, blown) > 0)
            for (std::size_t i = first; i < last; ++i)
            {
                vx[i] += blown.x;
                vy[i] += blown.y;
                vz[i] += blown.z;
                x[i] += blown.x * early;
                y[i] += blown.y * early;
                z[i] += blown.z * early;
            }
        for (const Force& f : forces)
            Push(f, first, last, h, part);
        Drift(first, last, static_cast<float>(h / 2), part);
    }
    const float passed = static_cast<float>(seconds);
    const float turned = turn ? passed : 0;
    for (std::size_t i = first; i < last; ++i)
    {
        age[i] += passed;
        angle[i] += turning[i] * turned;
    }
}

// The same, where every force is the same everywhere: then the whole step is one piece, and one particle after another
// can do all of it. Most systems are so, and most hold only a few particles.
void System::Glide(std::size_t first, std::size_t last, double from, double seconds, double whole)
{
    const double part = (from + 0.5 * seconds) / whole;
    const float half = static_cast<float>(seconds / 2);
    const float passed = static_cast<float>(seconds);
    const float turned = turn ? passed : 0;
    if (moves)
    {
        const Vec3 blown = steady * passed;
        const bool blows = Dot(blown, blown) > 0;
        for (Force& f : forces)
            f.adds = f.node.Direction(f.axis, part) * static_cast<float>(f.strength * seconds);
        for (std::size_t i = first; i < last; ++i)
        {
            Vec3 place{x[i], y[i], z[i]}, speed{vx[i], vy[i], vz[i]};
            place = place + (speed + carried) * half;
            const auto add = [&](const Vec3& more)
            {
                speed = speed + more;
                place = place + more * EARLY;
            };
            if (blows)
                add(blown);
            for (const Force& f : forces)
                add(f.adds);
            place = place + (speed + carried) * half;
            x[i] = place.x;
            y[i] = place.y;
            z[i] = place.z;
            vx[i] = speed.x;
            vy[i] = speed.y;
            vz[i] = speed.z;
        }
    }
    for (std::size_t i = first; i < last; ++i)
    {
        age[i] += passed;
        angle[i] += turning[i] * turned;
    }
}

void System::Drift(std::size_t first, std::size_t last, float seconds, double part)
{
    if (!moves)
        return;
    if (!walls.empty())
    {
        for (std::size_t i = first; i < last; ++i)
            Hit(i, seconds, part);
        return;
    }
    for (std::size_t i = first; i < last; ++i)
    {
        x[i] += (vx[i] + carried.x) * seconds;
        y[i] += (vy[i] + carried.y) * seconds;
        z[i] += (vz[i] + carried.z) * seconds;
    }
}

// Moves one particle, and turns it back at every wall on its way.
void System::Hit(std::size_t i, float seconds, double part)
{
    Vec3 at{x[i], y[i], z[i]};
    Vec3 speed = Vec3{vx[i], vy[i], vz[i]} + carried;
    float rest = seconds;
    for (int hits = 0; hits < MOST_HITS && life[i] >= 0; ++hits)
    {
        const Wall* wall = nullptr;
        Vec3 away, middle;
        float soonest = rest, side = 0;
        for (const Wall& w : walls)
        {
            const Vec3 wide = w.node.Direction(w.about->alongWidth, part);
            const Vec3 high = w.node.Direction(w.about->alongHeight, part);
            const Vec3 up = Unit({wide.y * high.z - wide.z * high.y, wide.z * high.x - wide.x * high.z,
                                  wide.x * high.y - wide.y * high.x});
            const Vec3 centre = w.node.At(part);
            const float distance = Dot(at - centre, up), toward = Dot(speed, up);
            if (!(distance * toward < 0))
                continue;
            const float when = -distance / toward;
            const Vec3 there = at + speed * when - centre;
            if (when <= soonest && std::fabs(Dot(there, wide)) <= w.halfWidth &&
                std::fabs(Dot(there, high)) <= w.halfHeight)
            {
                wall = &w;
                soonest = when;
                away = up;
                middle = centre;
                side = distance > 0 ? 1.0f : -1.0f;
            }
        }
        if (!wall)
            break;
        at = at + speed * soonest;
        // Just on its own side of the wall: what rounding puts behind it would fall through.
        const float gap = 0.002f + 1e-6f * (std::fabs(at.x) + std::fabs(at.y) + std::fabs(at.z));
        at = at + away * (side * gap - Dot(at - middle, away));
        speed = (speed - away * (2 * Dot(speed, away))) * wall->about->bounce;
        rest -= soonest;
        if (wall->about->ends)
            life[i] = -1;
        if (hits + 1 == MOST_HITS)
            rest = 0;
    }
    at = at + speed * rest;
    x[i] = at.x;
    y[i] = at.y;
    z[i] = at.z;
    speed = speed - carried;
    vx[i] = speed.x;
    vy[i] = speed.y;
    vz[i] = speed.z;
}

// Changes the speed by one force, for a piece of a step.
void System::Push(const Force& f, std::size_t first, std::size_t last, double seconds, double part)
{
    using Kind = Force::Kind;
    const Vec3 node = f.node.At(part);
    const Vec3 axis = f.node.Direction(f.axis, part);
    const bool same = f.kind == Kind::Drag || (f.kind == Kind::Along && f.decay == 0);
    const float early = moves && walls.empty() && same ? EARLY : 0;
    const double strength = f.strength * seconds;
    const float whole = static_cast<float>(strength);
    const float faded = static_cast<float>(1 - Fading(strength));
    // By chance as wide as at 60 steps a second: the squares of the kicks add up.
    const double kick = f.kick * std::sqrt(seconds * 60);
    for (std::size_t i = first; i < last; ++i)
    {
        const Vec3 to{node.x - x[i], node.y - y[i], node.z - z[i]};
        Vec3 add;
        switch (f.kind)
        {
        case Kind::Along:
            add = axis * whole;
            if (f.decay != 0)
                add = add * static_cast<float>(Fading(f.decay * std::fabs(Dot(to, axis))));
            break;
        case Kind::Toward:
        {
            const float distance = std::sqrt(Dot(to, to));
            if (distance > 0)
                add = to * (whole / distance);
            if (f.decay != 0)
                add = add * static_cast<float>(Fading(f.decay * distance));
            break;
        }
        case Kind::Drag:
        {
            const float along = Dot({vx[i], vy[i], vz[i]}, axis);
            float lost = faded;
            const double distance = std::sqrt(Dot(to, to));
            if (distance > f.range)
                lost = distance < f.end
                           ? static_cast<float>(1 - Fading(strength * (f.end - distance) / (f.end - f.range)))
                           : 0;
            add = axis * (-along * lost);
            break;
        }
        case Kind::PushPoint:
        case Kind::PushLine:
        case Kind::PushPlane:
        {
            const float along = Dot(to, axis);
            const Vec3 away = f.kind == Kind::PushPoint  ? to * -1.0f
                              : f.kind == Kind::PushLine ? axis * along - to
                                                         : axis * -along;
            const double distance = std::sqrt(Dot(away, away));
            double weight = distance > 0 ? 1 / distance : 0;
            if (f.decayType != PushDecay::None)
            {
                if (!(distance < f.decay))
                    weight = 0;
                else
                    weight *= f.decayType == PushDecay::Straight ? 1 - distance / f.decay : Fading(distance / f.decay);
            }
            add = away * static_cast<float>(strength * weight);
            break;
        }
        }
        if (kick > 0)
        {
            add.x += static_cast<float>(chance.Around(0, kick));
            add.y += static_cast<float>(chance.Around(0, kick));
            add.z += static_cast<float>(chance.Around(0, kick));
        }
        vx[i] += add.x;
        vy[i] += add.y;
        vz[i] += add.z;
        x[i] += add.x * early;
        y[i] += add.y * early;
        z[i] += add.z * early;
    }
}
} // namespace septim::particles::detail
