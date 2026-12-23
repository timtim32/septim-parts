#include "Checks.h"
#include "Exact.h"
#include "Geometry.h"
#include "Random.h"
#include "septim/particles/Effect.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <utility>
#include <variant>

namespace septim::particles
{
using namespace detail;

namespace
{
// The strength of a pull in the file, as speed per second (BEHAVIOUR.md, "Forces").
constexpr float PULL = 1.6f;
// Where a force depends on the place, a long step is taken in pieces of at most this length, up to a number of pieces.
constexpr double PIECE = 1.0 / 60;
constexpr double MOST_PIECES = 240;
// A shorter step is never a gap, however short the lives: a slow computer must not hold a flame still.
constexpr double SHORTEST_GAP = 0.25;
constexpr double LONGEST_STEP = 1e6;
// Particles are kept as 32-bit numbers from a point near them. When the system gets further from it, the point moves.
constexpr double NEAR = 4096;
constexpr float OUT_OF_THE_WORLD = 1e12f;
constexpr double NEVER = std::numeric_limits<double>::infinity();

float Mixed(float a, float b, double part) { return static_cast<float>(a + (static_cast<double>(b) - a) * part); }

Vec3 Mixed(const Vec3& a, const Vec3& b, double part)
{
    return {Mixed(a.x, b.x, part), Mixed(a.y, b.y, part), Mixed(a.z, b.z, part)};
}

Colour ColourAt(const std::vector<ColourMoment>& moments, float passed)
{
    if (!(passed > moments.front().moment))
        return moments.front().colour;
    for (std::size_t i = 1; i < moments.size(); ++i)
    {
        const ColourMoment &a = moments[i - 1], &b = moments[i];
        if (passed < b.moment)
        {
            const double part = (static_cast<double>(passed) - a.moment) / (static_cast<double>(b.moment) - a.moment);
            return {Mixed(a.colour.r, b.colour.r, part), Mixed(a.colour.g, b.colour.g, part),
                    Mixed(a.colour.b, b.colour.b, part), Mixed(a.colour.a, b.colour.a, part)};
        }
    }
    return moments.back().colour;
}

// Where a node is at the begin and at the end of a step, in the space the particles are kept in.
struct Moving
{
    Place from, to;

    Vec3 At(double part) const
    {
        Vec3 r;
        r.x = static_cast<float>(from.at[0] + (to.at[0] - from.at[0]) * part);
        r.y = static_cast<float>(from.at[1] + (to.at[1] - from.at[1]) * part);
        r.z = static_cast<float>(from.at[2] + (to.at[2] - from.at[2]) * part);
        return r;
    }
    // A direction of the node. When it turns right around within a step there is no way between; then the end counts.
    Vec3 Direction(const Vec3& d, double part) const
    {
        const Vec3 end = Turned(to, d);
        const Vec3 between = Unit(Mixed(Turned(from, d), end, part));
        return Dot(between, between) > 0 ? between : Unit(end);
    }
};
} // namespace

struct Copy::System
{
    const SystemDescription* about = nullptr;
    SystemNow now;
    std::shared_ptr<const Timeline> births;
    double moment = 0;
    std::uint64_t seed = 0, number = 0; // `number`: of the next particle.

    // The particles, the oldest first. Their places are in the world, seen from `anchor`, or in the space of the
    // system.
    std::size_t living = 0;
    std::vector<float> x, y, z, vx, vy, vz, age, life, size, angle, turning;
    std::vector<double> ends; // Working memory: when in this step a place comes free. The first `waiting` count.
    std::size_t waiting = 0;

    double anchor[3] = {0, 0, 0};
    Place world; // Of the system, after the last step.
    std::vector<Place>
        before;          // After the last step: the source, then the node of each rule. In the world or the system.
    bool placed = false; // Whether the two above are filled.
    std::optional<Bounds> box;

    // Which rules are on in this step. The last of a kind counts, except for pulls: those add up.
    bool dies = false, moves = false;
    const Turn* turn = nullptr;
    const GrowAndShrink* grow = nullptr;
    const ColourOverLife* colours = nullptr;

    struct Force
    {
        const Pull* pull;
        Moving node;
        float strength; // Speed per second, in the space the particles are kept in.
    };
    std::vector<Force> forces;
    Moving source;
    float unit = 1;    // A unit of the model in that space.
    bool fine = false; // Whether the forces depend on the place.

    void Prepare(const SystemDescription& description, std::shared_ptr<const Timeline> timeline, std::uint64_t mixed);
    void Repair();
    void Places(const Place& model);
    void Rules();
    void Step(const StepInput& input);
    void Reset();
    void Clear();
    void End(float seconds);
    void Advance(std::size_t first, std::size_t last, double from, double seconds, double whole);
    void Bear(double seconds, double longest);
    double Birth(double at, double seconds, double& alive);
    void Measure();
    void Remove(std::size_t kept, std::size_t i);
    void At(std::size_t i, double (&place)[3]) const;
    float HalfSide(std::size_t i) const;
    Colour ColourOf(std::size_t i) const;
    Particle Look(std::size_t i) const;
};

void Copy::System::Prepare(const SystemDescription& description, std::shared_ptr<const Timeline> timeline,
                           std::uint64_t mixed)
{
    about = &description;
    births = std::move(timeline);
    moment = births->Begin();
    seed = mixed;
    now.place = description.place;
    now.sourcePlace = description.source.place;
    now.source = description.source.numbers;
    for (const Rule& r : description.rules)
        now.rules.push_back(r.start);
    forces.reserve(description.rules.size());
    before.resize(1 + description.rules.size());
    const std::size_t room = static_cast<std::size_t>(std::max(0, description.room));
    for (std::vector<float>* v : {&x, &y, &z, &vx, &vy, &vz, &age, &life, &size, &angle, &turning})
        v->resize(room);
    ends.resize(room);
}

// What the game set to something that is no number goes back to what the description says.
void Copy::System::Repair()
{
    if (!Usable(now.place))
        now.place = about->place;
    if (!Usable(now.sourcePlace))
        now.sourcePlace = about->source.place;
    if (!Usable(now.source))
        now.source = about->source.numbers;
    for (float* scale : {&now.speedScale, &now.sizeScale, &now.lifeScale})
        if (!Usable(*scale))
            *scale = 1;
    now.rules.resize(about->rules.size());
    for (std::size_t i = 0; i < now.rules.size(); ++i)
    {
        if (!Usable(now.rules[i].strength))
            now.rules[i].strength = about->rules[i].start.strength;
        if (!Usable(now.rules[i].place))
            now.rules[i].place = about->rules[i].start.place;
    }
}

void Copy::System::Places(const Place& model)
{
    const Place previous = world;
    world = Within(Usable(model) ? model : Place(), now.place);
    const bool stays = about->staysInWorld;
    unit = stays ? world.scale : 1;
    if (stays)
    {
        const Place& start = placed ? previous : world;
        const double gone[3] = {start.at[0] - anchor[0], start.at[1] - anchor[1], start.at[2] - anchor[2]};
        if (living == 0 || !(std::fabs(gone[0]) < NEAR && std::fabs(gone[1]) < NEAR && std::fabs(gone[2]) < NEAR))
        {
            for (std::size_t i = 0; i < living; ++i)
            {
                x[i] = static_cast<float>(x[i] - gone[0]);
                y[i] = static_cast<float>(y[i] - gone[1]);
                z[i] = static_cast<float>(z[i] - gone[2]);
            }
            for (int k = 0; k < 3; ++k)
                anchor[k] = start.at[k];
        }
    }
    const auto next = [&](std::size_t i, const Place& inModel)
    {
        const Place place = stays ? Within(Usable(model) ? model : Place(), inModel) : SeenFrom(now.place, inModel);
        Moving m{placed ? before[i] : place, place};
        before[i] = place;
        if (stays)
            for (int k = 0; k < 3; ++k)
            {
                m.from.at[k] -= anchor[k];
                m.to.at[k] -= anchor[k];
            }
        return m;
    };
    source = next(0, now.sourcePlace);
    forces.clear();
    for (std::size_t i = 0; i < now.rules.size(); ++i)
    {
        const Moving node = next(1 + i, now.rules[i].place);
        const Pull* pull = std::get_if<Pull>(&about->rules[i].kind);
        if (pull && now.rules[i].on && now.rules[i].strength != 0)
            forces.push_back({pull, node, now.rules[i].strength * PULL * unit});
    }
    placed = true;
}

void Copy::System::Rules()
{
    dies = moves = fine = false;
    turn = nullptr;
    grow = nullptr;
    colours = nullptr;
    for (std::size_t i = 0; i < about->rules.size(); ++i)
    {
        if (!now.rules[i].on)
            continue;
        const RuleKind& kind = about->rules[i].kind;
        dies = dies || std::holds_alternative<EndOfLife>(kind);
        moves = moves || std::holds_alternative<Move>(kind);
        if (const Turn* t = std::get_if<Turn>(&kind))
            turn = t;
        if (const GrowAndShrink* g = std::get_if<GrowAndShrink>(&kind))
            grow = g;
        if (const ColourOverLife* c = std::get_if<ColourOverLife>(&kind))
            colours = c;
    }
    for (const Force& f : forces)
        fine = fine || f.pull->towardNode || f.pull->decay != 0;
}

void Copy::System::Clear()
{
    living = 0;
    box.reset();
}

void Copy::System::Reset()
{
    Clear();
    if (births && (!births->Once() || moment < births->End()))
        moment = births->Begin();
}

// Takes particle i out by putting it where the next living one goes.
void Copy::System::Remove(std::size_t kept, std::size_t i)
{
    for (std::vector<float>* v : {&x, &y, &z, &vx, &vy, &vz, &age, &life, &size, &angle, &turning})
        (*v)[kept] = (*v)[i];
}

// Particles whose life ends in the coming seconds.
void Copy::System::End(float seconds)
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

// Moves some of the particles on. `from` is the moment in the step where that begins, and `whole` how long the step is.
void Copy::System::Advance(std::size_t first, std::size_t last, double from, double seconds, double whole)
{
    if (!(seconds > 0) || first == last)
        return;
    const double pieces = fine ? std::clamp(std::ceil(seconds / PIECE - 1e-6), 1.0, MOST_PIECES) : 1;
    const float h = static_cast<float>(seconds / pieces);
    const float half = moves ? h / 2 : 0;
    // Half of the way, then the forces there, then the other half. This is exact for a pull that is the same
    // everywhere, and close to it for others, so the frame rate does not show.
    for (int n = 0; n < static_cast<int>(pieces); ++n)
    {
        for (std::size_t i = first; i < last; ++i)
        {
            x[i] += vx[i] * half;
            y[i] += vy[i] * half;
            z[i] += vz[i] * half;
        }
        const double part = (from + (n + 0.5) * (seconds / pieces)) / whole;
        for (const Force& f : forces)
        {
            const Vec3 node = f.node.At(part);
            const Vec3 axis = f.node.Direction(f.pull->axis, part);
            const float strength = f.strength * h;
            const double decay = unit != 0 ? static_cast<double>(f.pull->decay) / std::fabs(unit) : 0;
            const Vec3 along = axis * strength;
            for (std::size_t i = first; i < last; ++i)
            {
                Vec3 add = along;
                if (fine)
                {
                    const Vec3 to{node.x - x[i], node.y - y[i], node.z - z[i]};
                    float distance = 0;
                    if (f.pull->towardNode)
                    {
                        distance = std::sqrt(Dot(to, to));
                        add = distance > 0 ? to * (strength / distance) : Vec3();
                    }
                    else
                        distance = std::fabs(Dot(to, axis));
                    if (decay != 0)
                        add = add * static_cast<float>(Fading(decay * distance));
                }
                vx[i] += add.x;
                vy[i] += add.y;
                vz[i] += add.z;
            }
        }
        for (std::size_t i = first; i < last; ++i)
        {
            x[i] += vx[i] * half;
            y[i] += vy[i] * half;
            z[i] += vz[i] * half;
        }
    }
    const float passed = static_cast<float>(seconds);
    const float turned = turn ? passed : 0;
    for (std::size_t i = first; i < last; ++i)
    {
        age[i] += passed;
        angle[i] += turning[i] * turned;
    }
}

// One particle, `at` seconds into the step. Gives the moment before which another cannot be born, for lack of room.
double Copy::System::Birth(double at, double seconds, double& alive)
{
    // `ends` holds the moments at which places come free, the earliest on top; `alive` counts who is there at `at`.
    const auto later = std::greater<double>();
    auto top = ends.begin();
    auto bottom = ends.begin() + static_cast<std::ptrdiff_t>(waiting);
    while (waiting > 0 && *top <= at)
    {
        std::pop_heap(top, bottom, later);
        --bottom;
        --waiting;
        --alive;
    }
    if (alive >= static_cast<double>(x.size()))
        return waiting > 0 ? *top : NEVER;

    // Always the same draws in the same order, so that a particle depends on the seed and its number alone.
    Random random(seed, number++);
    const SourceNumbers& s = now.source;
    const double lived = random.Around(static_cast<double>(s.life) * now.lifeScale, s.lifeVariation / 2.0);
    const double speed = random.Around(s.speed, s.speedVariation / 2.0) * now.speedScale;
    const double fromUp = random.Around(s.angleFromUp, s.angleFromUpVariation);
    const double around = random.Around(s.angleAround, s.angleAroundVariation);
    const double wide = random.Around(static_cast<double>(s.size) * now.sizeScale, s.sizeVariation);
    const double a = random.Next(), b = random.Next(), c = random.Next();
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

    Vec3 place;
    if (const Box* cuboid = std::get_if<Box>(&about->source.shape))
        place = {static_cast<float>((a - 0.5) * cuboid->x), static_cast<float>((b - 0.5) * cuboid->y),
                 static_cast<float>((c - 0.5) * cuboid->z)};
    else if (const Cylinder* cylinder = std::get_if<Cylinder>(&about->source.shape))
    {
        const SinCos turned = SinCosOf(2 * PI * a);
        const double far = b * cylinder->radius;
        place = {static_cast<float>(far * turned.cos), static_cast<float>(far * turned.sin),
                 static_cast<float>((c - 0.5) * cylinder->height)};
    }
    const SinCos up = SinCosOf(fromUp), turned = SinCosOf(around);
    const Vec3 direction{static_cast<float>(up.sin * turned.cos), static_cast<float>(up.sin * turned.sin),
                         static_cast<float>(up.cos)};

    const double part = at / seconds;
    const std::size_t i = living++;
    ++alive;
    const Vec3 middle = source.At(part);
    const float distance = std::sqrt(Dot(place, place)) * Mixed(source.from.scale, source.to.scale, part);
    const Vec3 out = source.Direction(place, part) * distance;
    x[i] = middle.x + out.x;
    y[i] = middle.y + out.y;
    z[i] = middle.z + out.z;
    const Vec3 flies = source.Direction(direction, part) * (static_cast<float>(speed) * unit);
    vx[i] = flies.x;
    vy[i] = flies.y;
    vz[i] = flies.z;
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
void Copy::System::Bear(double seconds, double longest)
{
    waiting = 0;
    double alive = static_cast<double>(living);
    double most = 0; // At least as many as can be born in this step.
    if (births)
    {
        const double round = births->End() - births->Begin();
        const bool inRound = births->Once() || moment + seconds <= births->End();
        most = inRound ? births->BornUntil(moment + seconds) - births->BornUntil(moment)
                       : births->BornInRound() * (std::floor(seconds / round) + 2);
    }
    // With room for all there is no need to know when each place comes free.
    const bool tight = alive + most > static_cast<double>(x.size());
    if (tight && dies)
    {
        for (std::size_t i = 0; i < living; ++i)
        {
            const double rest = static_cast<double>(life[i]) - age[i];
            if (!(age[i] + static_cast<float>(seconds) <= life[i]))
                ends[waiting++] = rest;
        }
        std::make_heap(ends.begin(), ends.begin() + static_cast<std::ptrdiff_t>(waiting), std::greater<double>());
    }
    if (dies)
        End(static_cast<float>(seconds));
    if (!tight)
        alive = static_cast<double>(living);
    Advance(0, living, 0, seconds, seconds);
    if (!births)
        return;

    const Timeline& t = *births;
    const double after = t.Wrap(moment + seconds);
    if (most <= 0 || x.empty())
    {
        moment = after;
        return;
    }
    // Who is born so early in a long step that the life is over before its end is not looked at.
    double passed = dies ? std::max(0.0, seconds - longest) : 0;
    double m = passed > 0 ? t.Wrap(moment + passed) : moment;
    moment = after;
    // Lives may be so short that places come free all the time; there must be an end to that.
    double tries = 4.0 * static_cast<double>(x.size()) + 4096;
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

void Copy::System::Step(const StepInput& input)
{
    Repair();
    if (input.seconds < 0)
        Reset();
    const double seconds = input.seconds > 0 ? std::min(input.seconds, LONGEST_STEP) : 0;
    Places(input.model);
    Rules();
    const double longest = LongestLife(now.source, now.lifeScale);
    // Out of view for longer than a life: a flame is as it was, so it is never empty when the player looks back.
    const bool gap = births && births->Repeats() && dies && seconds > longest && seconds > SHORTEST_GAP;
    if (seconds > 0 && !gap)
        Bear(seconds, longest);
    Measure();
}

// Where a particle is in the world.
void Copy::System::At(std::size_t i, double (&place)[3]) const
{
    const double inside[3] = {x[i], y[i], z[i]};
    if (about->staysInWorld)
        for (int k = 0; k < 3; ++k)
            place[k] = anchor[k] + inside[k];
    else
        PutAt(world, inside, place);
}

float Copy::System::HalfSide(std::size_t i) const
{
    float grown = 1;
    if (grow)
    {
        if (grow->grow > 0)
            grown = std::min(grown, age[i] / grow->grow);
        if (grow->shrink > 0)
            grown = std::min(grown, (life[i] - age[i]) / grow->shrink);
        grown = std::max(grown, 0.001f);
    }
    return size[i] * grown * world.scale;
}

Colour Copy::System::ColourOf(std::size_t i) const
{
    return colours ? ColourAt(colours->moments, age[i] / life[i]) : about->source.colour;
}

Particle Copy::System::Look(std::size_t i) const
{
    Particle p;
    At(i, p.place);
    if (moves)
        p.velocity = {vx[i], vy[i], vz[i]};
    if (!about->staysInWorld)
        p.velocity = Turned(world, p.velocity) * world.scale;
    p.halfSide = HalfSide(i);
    p.angle = angle[i];
    p.turning = turn ? turning[i] : 0;
    p.colour = ColourOf(i);
    p.age = age[i];
    p.life = life[i];
    return p;
}

// The box, and an end to particles that left the world: their numbers would soon be none.
void Copy::System::Measure()
{
    std::size_t kept = 0;
    for (std::size_t i = 0; i < living; ++i)
        if (std::fabs(x[i]) + std::fabs(y[i]) + std::fabs(z[i]) < OUT_OF_THE_WORLD &&
            std::fabs(vx[i]) + std::fabs(vy[i]) + std::fabs(vz[i]) < OUT_OF_THE_WORLD)
        {
            if (kept != i)
                Remove(kept, i);
            ++kept;
        }
    living = kept;
    box.reset();
    if (living == 0)
        return;
    Bounds b;
    for (int k = 0; k < 3; ++k)
    {
        b.least[k] = NEVER;
        b.most[k] = -NEVER;
    }
    for (std::size_t i = 0; i < living; ++i)
    {
        double place[3];
        At(i, place);
        const double reach = std::fabs(HalfSide(i)) * 1.41421356237309505; // To a corner.
        for (int k = 0; k < 3; ++k)
        {
            b.least[k] = std::min(b.least[k], place[k] - reach);
            b.most[k] = std::max(b.most[k], place[k] + reach);
        }
    }
    box = b;
}

Copy::Copy() = default;
Copy::Copy(Copy&&) noexcept = default;
Copy& Copy::operator=(Copy&&) noexcept = default;
Copy::~Copy() = default;

std::optional<Copy> Copy::Make(std::shared_ptr<const Effect> of, std::uint64_t seed, std::string& error) noexcept
{
    try
    {
        error.clear();
        if (!of)
        {
            error = "there is no effect";
            return std::nullopt;
        }
        Copy copy;
        const std::vector<SystemDescription>& all = of->Data().systems;
        copy.systems.resize(all.size());
        for (std::size_t i = 0; i < all.size(); ++i)
            copy.systems[i].Prepare(all[i], of->Births(i), Mixed(seed) + i);
        copy.effect = std::move(of);
        return copy;
    }
    catch (...)
    {
        return std::nullopt; // No memory.
    }
}

std::size_t Copy::Systems() const { return systems.size(); }

SystemNow& Copy::Now(std::size_t system) { return systems[system].now; }

void Copy::Play(std::size_t system, std::shared_ptr<const Timeline> births, double moment)
{
    System& s = systems[system];
    s.births = std::move(births);
    s.moment = s.births ? s.births->Wrap(moment) : 0;
}

void Copy::Reset()
{
    for (System& s : systems)
        s.Reset();
}

void Copy::Step(const StepInput& input) noexcept
{
    for (System& s : systems)
        s.Step(input);
}

void Copy::Step(std::size_t system, const StepInput& input) noexcept { systems[system].Step(input); }

std::size_t Copy::Living(std::size_t system) const { return systems[system].living; }

std::optional<Bounds> Copy::BoundsOf(std::size_t system) const { return systems[system].box; }

void Copy::Write(std::size_t system, Drawn* out, const double (&origin)[3]) const noexcept
{
    const System& s = systems[system];
    for (std::size_t i = 0; i < s.living; ++i)
    {
        double place[3];
        s.At(i, place);
        const Colour colour = s.ColourOf(i);
        Drawn& d = out[i];
        for (int k = 0; k < 3; ++k)
            d.place[k] = static_cast<float>(place[k] - origin[k]);
        d.halfSide = s.HalfSide(i);
        d.angle = static_cast<float>(s.angle[i] - 2 * PI * std::floor(s.angle[i] / (2 * PI) + 0.5));
        d.colour[0] = colour.r;
        d.colour[1] = colour.g;
        d.colour[2] = colour.b;
        d.colour[3] = colour.a;
    }
}

void Copy::Write(std::size_t system, Drawn* out) const noexcept
{
    const double origin[3] = {0, 0, 0};
    Write(system, out, origin);
}

Particle Copy::Look(std::size_t system, std::size_t particle) const { return systems[system].Look(particle); }
} // namespace septim::particles
