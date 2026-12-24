// Where and when particles are born, and how they end.
#include "Checks.h"
#include "Exact.h"
#include "System.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <variant>

namespace septim::particles::detail
{
namespace
{
// In the present program a place that comes free counts from the next step on, so half a step later in the middle. A
// system that is always full has fewer particles because of it. Here that holds at every frame rate.
constexpr double FREE_AFTER = 0.5 / 60;
constexpr double NEVER = std::numeric_limits<double>::infinity();

// Any direction, each with the same chance.
Vec3 AnyDirection(Random& random)
{
    const double up = random.Around(0, 1);
    const SinCos turned = SinCosOf(2 * PI * random.Next());
    const double aside = std::sqrt(std::max(0.0, 1 - up * up));
    return {static_cast<float>(aside * turned.cos), static_cast<float>(aside * turned.sin), static_cast<float>(up)};
}

// One of `count` things.
std::size_t AnyOf(Random& random, std::size_t count)
{
    return std::min(count - 1, static_cast<std::size_t>(random.Next() * static_cast<double>(count)));
}

Vec3 Cross(const Vec3& a, const Vec3& b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
} // namespace

// Where a particle is born and in which direction it flies, in the space the particles are kept in. False when the
// source has no place for it.
bool System::BirthPlace(Random& random, double part, Vec3& place, Vec3& direction) const
{
    // Always the same number of draws, whatever the source, and in this order.
    const double a = random.Next(), b = random.Next(), c = random.Next();
    const Shape& shape = about->source.shape;
    if (const Mesh* mesh = std::get_if<Mesh>(&shape))
    {
        Vec3 point, flies;
        if (!BirthOnMesh(*mesh, random, point, flies))
            return false;
        place = source.At(part, point);
        direction = source.Direction(flies, part);
        return true;
    }
    if (std::holds_alternative<Lines>(shape))
    {
        if (now.lines.empty())
            return false;
        // Here the direction is that of the system: the turn of the source does nothing. Measured on the fire ball,
        // whose source leans over.
        if (about->staysInWorld)
            direction = Unit(Turned(world, direction));
        const std::size_t which = AnyOf(random, now.lines.size());
        const Line &from = linesBefore[which], &to = now.lines[which];
        const float along = static_cast<float>(a), of = static_cast<float>(part);
        const Vec3 begin = from.from * (1 - of) + to.from * of, end = from.to * (1 - of) + to.to * of;
        place = model.At(part, begin * (1 - along) + end * along);
        return true;
    }
    direction = source.Direction(direction, part);
    Vec3 point;
    if (const Box* cuboid = std::get_if<Box>(&shape))
        point = {static_cast<float>((a - 0.5) * cuboid->x), static_cast<float>((b - 0.5) * cuboid->y),
                 static_cast<float>((c - 0.5) * cuboid->z)};
    else if (const Cylinder* cylinder = std::get_if<Cylinder>(&shape))
    {
        const SinCos turned = SinCosOf(2 * PI * a);
        const double far = b * cylinder->radius;
        point = {static_cast<float>(far * turned.cos), static_cast<float>(far * turned.sin),
                 static_cast<float>((c - 0.5) * cylinder->height)};
    }
    else if (const Ball* ball = std::get_if<Ball>(&shape))
    {
        // Both angles run evenly over a full turn, so there are more near the poles. Measured.
        const SinCos turned = SinCosOf(2 * PI * a), up = SinCosOf(2 * PI * c);
        const double far = b * ball->radius;
        point = {static_cast<float>(far * up.sin * turned.cos), static_cast<float>(far * up.sin * turned.sin),
                 static_cast<float>(far * up.cos)};
    }
    place = source.At(part, point);
    return true;
}

bool System::BirthOnMesh(const Mesh& mesh, Random& random, Vec3& place, Vec3& direction) const
{
    const bool onPoint = mesh.bornOn == BornOn::Points;
    const auto count = [&](const MeshPart& p) { return onPoint ? p.points.size() : p.triangles.size() / 3; };
    std::size_t all = 0;
    for (const MeshPart& p : mesh.parts)
        all += count(p);
    if (all == 0)
        return false;
    std::size_t which = AnyOf(random, all);
    const MeshPart* part = mesh.parts.data();
    while (which >= count(*part))
        which -= count(*part++);

    // How much each corner counts in the place.
    float weights[3] = {1, 0, 0};
    std::size_t corners[3] = {which, which, which};
    Vec3 stands{0, 0, 1}; // On the triangle.
    if (!onPoint)
    {
        for (std::size_t k = 0; k < 3; ++k)
            corners[k] = part->triangles[3 * which + k];
        stands = Cross(part->points[corners[1]] - part->points[corners[0]],
                       part->points[corners[2]] - part->points[corners[0]]);
        const float a = static_cast<float>(random.Next()), b = static_cast<float>(random.Next());
        const std::size_t edge = AnyOf(random, 3);
        weights[0] = weights[1] = weights[2] = 0;
        switch (mesh.bornOn)
        {
        case BornOn::Faces:
            // How far toward the second corner is even, and the other two share the rest. So it is denser near the
            // second corner. Measured, and seen where a mesh is two large triangles.
            weights[1] = a;
            weights[0] = (1 - a) * b;
            weights[2] = (1 - a) * (1 - b);
            break;
        case BornOn::Edges:
            weights[edge] = 1 - a;
            weights[(edge + 1) % 3] = a;
            break;
        case BornOn::MiddleOfEdges:
            weights[edge] = weights[(edge + 1) % 3] = 0.5f;
            break;
        default:
            weights[0] = weights[1] = weights[2] = 1.0f / 3;
            break;
        }
    }
    const bool ownNormals = !part->normals.empty();
    // The direction is the mean of the whole triangle or edge, not that of the place on it.
    const bool onEdge = mesh.bornOn == BornOn::Edges || mesh.bornOn == BornOn::MiddleOfEdges;
    Vec3 point, normal = ownNormals ? Vec3() : stands;
    for (std::size_t k = 0; k < 3; ++k)
    {
        point = point + part->points[corners[k]] * weights[k];
        if (ownNormals && (!onEdge || weights[k] > 0))
            normal = normal + part->normals[corners[k]];
    }
    const Moving node{part->place, part->place};
    place = node.At(1, point);
    direction = mesh.direction == MeshDirection::Axis      ? Unit(mesh.axis)
                : mesh.direction == MeshDirection::Normals ? node.Direction(normal, 1)
                                                           : AnyDirection(random);
    return true;
}

// Takes particle i out by putting it where the next living one goes.
void System::Remove(std::size_t kept, std::size_t i)
{
    generation[kept] = generation[i];
    for (float* row : {x, y, z, vx, vy, vz, age, life, size, angle, turning})
        row[kept] = row[i];
}

// Particles whose life ends in the coming seconds.
void System::End(float seconds)
{
    std::size_t kept = 0;
    for (std::size_t i = 0; i < living; ++i)
        if (age[i] + seconds <= life[i])
        {
            if (kept != i)
                Remove(kept, i);
            ++kept;
        }
    living = kept;
}

// The same, for a system in which who ends leaves others.
void System::EndAndLeave(double seconds)
{
    const std::size_t old = living;
    // Lives may be so short that one leaves another many times in a step; there must be an end to that.
    int budget = 4 * static_cast<int>(room) + 4096;
    for (std::size_t i = 0; i < old; ++i)
        if (age[i] + static_cast<float>(seconds) <= life[i])
            Advance(i, i + 1, 0, seconds, seconds);
        else
            Leave(i, 0, seconds, budget);
    std::size_t kept = 0;
    for (std::size_t i = 0; i < living; ++i)
        if (life[i] >= 0)
        {
            if (kept != i)
                Remove(kept, i);
            ++kept;
        }
    living = kept;
}

// Lets particle i live to its end, which comes in this step, and puts others in its place. A life below 0 marks a place
// that is empty.
void System::Leave(std::size_t i, double at, double seconds, int& budget)
{
    const double rest = std::clamp(static_cast<double>(life[i]) - age[i], 0.0, seconds - at);
    Advance(i, i + 1, at, rest, seconds);
    at += rest;
    const bool leaves = life[i] >= 0 && generation[i] < others->generations && chance.Next() < others->part;
    life[i] = -1;
    if (!leaves)
        return;
    const int least = std::max(0, others->least), most = std::max(least, others->most);
    const double many = std::floor(least + chance.Next() * (static_cast<double>(most) - least + 1));
    const Vec3 place{x[i], y[i], z[i]}, speed{vx[i], vy[i], vz[i]};
    const Vec3 direction = Unit(speed);
    const float large = size[i], turned = angle[i], turns = turning[i];
    const std::uint8_t next = static_cast<std::uint8_t>(generation[i] + 1);
    for (int n = 0; n < many && --budget > 0; ++n)
    {
        if (n > 0 && living >= room)
            return;
        const std::size_t k = n == 0 ? i : living++;
        // Aside by an angle that is even up to its most, to any side.
        const SinCos aside = SinCosOf(PI * others->directionChaos * chance.Next());
        const SinCos around = SinCosOf(2 * PI * chance.Next());
        const Vec3 across = Unit(Cross(direction, std::fabs(direction.z) < 0.9f ? Vec3{0, 0, 1} : Vec3{1, 0, 0}));
        const Vec3 third = Cross(direction, across);
        const float faster = static_cast<float>(1 + others->speedChaos * chance.Next());
        const float length = std::sqrt(Dot(speed, speed)) * faster;
        const Vec3 flies = direction * (length * static_cast<float>(aside.cos)) +
                           across * (length * static_cast<float>(aside.sin * around.cos)) +
                           third * (length * static_cast<float>(aside.sin * around.sin));
        x[k] = place.x;
        y[k] = place.y;
        z[k] = place.z;
        vx[k] = flies.x;
        vy[k] = flies.y;
        vz[k] = flies.z;
        size[k] = large;
        angle[k] = turned;
        turning[k] = turns;
        generation[k] = next;
        age[k] = 0;
        life[k] = static_cast<float>(
            chance.Around(static_cast<double>(others->life) * now.lifeScale, others->lifeVariation / 2.0));
        if (!(life[k] > 0))
            life[k] = -1;
        else if (at + life[k] < seconds)
            Leave(k, at, seconds, budget);
        else
            Advance(k, k + 1, at, seconds - at, seconds);
    }
}

// One particle, `at` seconds into the step. Gives the moment before which another cannot be born, for lack of room.
double System::Birth(double at, double seconds, double& alive)
{
    // `ends` holds the moments at which places come free, the earliest on top; `alive` counts who is there at `at`.
    const auto later = std::greater<double>();
    auto top = ends.begin();
    auto bottom = ends.begin() + static_cast<std::ptrdiff_t>(waiting);
    while (waiting > 0 && *top + FREE_AFTER <= at)
    {
        std::pop_heap(top, bottom, later);
        --bottom;
        --waiting;
        --alive;
    }
    if (alive >= static_cast<double>(room))
        return waiting > 0 ? *top + FREE_AFTER : NEVER;

    // Always the same draws in the same order, so that a particle depends on the seed and its number alone.
    Random random(seed, number++);
    const SourceNumbers& s = now.source;
    const double lived = random.Around(static_cast<double>(s.life) * now.lifeScale, s.lifeVariation / 2.0);
    const double speed = random.Around(s.speed, s.speedVariation / 2.0) * now.speedScale;
    const double fromUp = random.Around(s.angleFromUp, s.angleFromUpVariation);
    const double around = random.Around(s.angleAround, s.angleAroundVariation);
    const double wide = random.Around(static_cast<double>(s.size) * now.sizeScale, s.sizeVariation);
    if (!(lived > 0))
        return 0;
    if (dies && at + lived < seconds)
    {
        // Born and gone within this step. Nobody sees it, but it did take room.
        ends[waiting++] = at + lived;
        std::push_heap(top, bottom + 1, later);
        ++alive;
        return 0;
    }

    const double part = at / seconds;
    const SinCos up = SinCosOf(fromUp), turned = SinCosOf(around);
    Vec3 place;
    Vec3 flies{static_cast<float>(up.sin * turned.cos), static_cast<float>(up.sin * turned.sin),
               static_cast<float>(up.cos)};
    if (!BirthPlace(random, part, place, flies))
        return 0;
    const std::size_t i = living++;
    ++alive;
    x[i] = place.x;
    y[i] = place.y;
    z[i] = place.z;
    flies = flies * (static_cast<float>(speed) * unit);
    vx[i] = flies.x;
    vy[i] = flies.y;
    vz[i] = flies.z;
    generation[i] = 0;
    age[i] = 0;
    life[i] = static_cast<float>(lived);
    size[i] = static_cast<float>(wide);
    angle[i] = turning[i] = 0;
    if (turn)
    {
        turning[i] = static_cast<float>(random.Around(turn->speed, turn->speedVariation));
        angle[i] = static_cast<float>(random.Around(turn->angle, turn->angleVariation));
        if (turn->eitherWay && random.Next() < 0.5)
            turning[i] = -turning[i];
    }
    Advance(i, i + 1, at, seconds - at, seconds);
    return 0;
}

// All births of a step, in the order of time. Ends what has lived its life on the way.
void System::Bear(double seconds, double longest)
{
    waiting = 0;
    double alive = static_cast<double>(living);
    double most = 0; // At least as many as can be born in this step.
    if (births)
    {
        const double round = births->End() - births->Begin();
        const bool inRound = births->Once() || moment + seconds <= births->End();
        if (inRound)
        {
            const double before = moment == countedAt ? counted : births->BornUntil(moment);
            countedAt = moment + seconds;
            counted = births->BornUntil(countedAt);
            most = counted - before;
        }
        else
            most = births->BornInRound() * (std::floor(seconds / round) + 2);
    }
    // With room for all there is no need to know when each place comes free.
    const bool tight = alive + most > static_cast<double>(room);
    if (tight && dies && !others)
    {
        for (std::size_t i = 0; i < living; ++i)
        {
            const double rest = static_cast<double>(life[i]) - age[i];
            if (!(age[i] + static_cast<float>(seconds) <= life[i]))
                ends[waiting++] = rest;
        }
        std::make_heap(ends.begin(), ends.begin() + static_cast<std::ptrdiff_t>(waiting), std::greater<double>());
    }
    // Without generations nobody leaves others, and then all can move at once, unless the order of the particles shows:
    // in the kicks of a turbulence, or in who has hit a wall.
    bool alone = others && (others->generations > 0 || !walls.empty());
    for (const Force& f : forces)
        alone = alone || (others && f.kick > 0);
    if (dies && alone)
        EndAndLeave(seconds);
    else
    {
        if (dies)
            End(static_cast<float>(seconds));
        Advance(0, living, 0, seconds, seconds);
    }
    if (!tight || waiting == 0)
        alive = static_cast<double>(living);
    if (!births)
        return;

    const Timeline& t = *births;
    const double after = t.Wrap(moment + seconds);
    if (most <= 0 || room == 0)
    {
        moment = after;
        return;
    }
    // Who is born so early in a long step that the life is over before its end is not looked at.
    double passed = dies ? std::max(0.0, seconds - longest) : 0;
    double m = passed > 0 ? t.Wrap(moment + passed) : moment;
    moment = after;
    // Lives may be so short that places come free all the time; there must be an end to that.
    double tries = 4.0 * static_cast<double>(room) + 4096;
    for (;;)
    {
        const bool last = t.Once() || m + (seconds - passed) <= t.End();
        const double until = last ? m + (seconds - passed) : t.End();
        const double all = t.BornUntil(until);
        for (double n = t.BornUntil(m) + 1; n <= all;)
        {
            if (--tries < 0)
                return;
            const double at = std::min(seconds, passed + std::max(0.0, t.MomentOf(n) - m));
            const double free = Birth(at, seconds, alive);
            if (free > seconds)
                return;
            if (free > at)
            {
                // Full. On to the first birth that is not before a place comes free.
                const double there = m + (free - passed);
                const double born = t.BornUntil(std::min(until, there));
                n = std::max(n + 1, t.MomentOf(born) >= there - 1e-9 ? born : born + 1);
            }
            else
                ++n;
        }
        if (last)
        {
            moment = until;
            return;
        }
        if (--tries < 0)
            return;
        passed += until - m;
        m = t.Begin();
    }
}
} // namespace septim::particles::detail
