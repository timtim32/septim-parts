// What a system does around a step: the places and rules of the moment, and what comes out.
#include "System.h"

#include "Checks.h"
#include "Exact.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>
#include <variant>

namespace septim::particles::detail
{
namespace
{
// Speed per second for a strength of 1 in the file, from BEHAVIOUR.md, "Forces".
constexpr double PULL = 1.6;
constexpr double WIND = 100;
constexpr double TURBULENCE = 500.0 / 60; // In a step of 1/60 s.
// A shorter step is never a gap, however short the lives: a slow computer must not hold a flame still.
constexpr double SHORTEST_GAP = 0.25;
constexpr double LONGEST_STEP = 1e6;
// Particles are kept as 32-bit numbers from a point near them. When the system gets further from it, the point moves.
constexpr double NEAR = 4096;
constexpr float OUT_OF_THE_WORLD = 1e12f;

double Mixed(double a, double b, double part) { return a + (b - a) * part; }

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
            return {static_cast<float>(Mixed(a.colour.r, b.colour.r, part)),
                    static_cast<float>(Mixed(a.colour.g, b.colour.g, part)),
                    static_cast<float>(Mixed(a.colour.b, b.colour.b, part)),
                    static_cast<float>(Mixed(a.colour.a, b.colour.a, part))};
        }
    }
    return moments.back().colour;
}

// How fast the speed fades under a drag, so that after 1/60 s 1 - part / 2 of it is left, as measured. That is the
// natural logarithm of what is left, by its series.
double Fade(float part)
{
    const double lost = std::clamp(static_cast<double>(part), 0.0, 1.0) / 2;
    double power = 1, sum = 0;
    for (int n = 1; n <= 60; ++n)
    {
        power *= lost;
        sum += power / n;
    }
    return 60 * sum;
}
} // namespace

Vec3 Moving::At(double part, const Vec3& point) const
{
    const Vec3 a = Turned(from, point) * from.scale, b = Turned(to, point) * to.scale;
    return {static_cast<float>(Mixed(from.at[0] + a.x, to.at[0] + b.x, part)),
            static_cast<float>(Mixed(from.at[1] + a.y, to.at[1] + b.y, part)),
            static_cast<float>(Mixed(from.at[2] + a.z, to.at[2] + b.z, part))};
}

Vec3 Moving::Direction(const Vec3& d, double part) const
{
    const Vec3 a = Turned(from, d), b = Turned(to, d);
    const Vec3 between = Unit(a * static_cast<float>(1 - part) + b * static_cast<float>(part));
    return Dot(between, between) > 0 ? between : Unit(b);
}

void System::Prepare(const SystemDescription& description, std::shared_ptr<const Timeline> timeline,
                     std::uint64_t mixed)
{
    about = &description;

    births = std::move(timeline);
    moment = births->Begin();
    seed = mixed;
    chance = Random(mixed, ~std::uint64_t{0});
    now.place = description.place;
    now.sourcePlace = description.source.place;
    now.source = description.source.numbers;
    std::size_t bounces = 0;
    for (const Rule& r : description.rules)
    {
        now.rules.push_back(r.start);
        const Drag* drag = std::get_if<Drag>(&r.kind);
        fades.push_back(drag ? static_cast<float>(Fade(drag->part)) : 0);
        bounces += std::holds_alternative<Bounce>(r.kind) ? 1U : 0U;
    }
    if (const Lines* lines = std::get_if<Lines>(&description.source.shape))
        now.lines = linesBefore = lines->start;
    forces.reserve(description.rules.size());
    walls.reserve(bounces);
    before.resize(2 + description.rules.size());
    const std::size_t room = static_cast<std::size_t>(std::max(0, description.room));
    for (std::vector<float>* v : {&x, &y, &z, &vx, &vy, &vz, &age, &life, &size, &angle, &turning})
        v->resize(room);
    generation.resize(room);
    ends.resize(room);
}

// What the game set to something that is no number goes back to what the description says.
void System::Repair()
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
    const Lines* lines = std::get_if<Lines>(&about->source.shape);
    now.lines.resize(lines ? lines->start.size() : 0);
    for (std::size_t i = 0; i < now.lines.size(); ++i)
        if (!Usable(now.lines[i].from) || !Usable(now.lines[i].to))
            now.lines[i] = lines->start[i];
}

void System::MoveAnchor(const Place& to)
{
    const double gone[3] = {to.at[0] - anchor[0], to.at[1] - anchor[1], to.at[2] - anchor[2]};
    if (living > 0 && std::fabs(gone[0]) < NEAR && std::fabs(gone[1]) < NEAR && std::fabs(gone[2]) < NEAR)
        return;
    for (std::size_t i = 0; i < living; ++i)
    {
        x[i] = static_cast<float>(x[i] - gone[0]);
        y[i] = static_cast<float>(y[i] - gone[1]);
        z[i] = static_cast<float>(z[i] - gone[2]);
    }
    for (int k = 0; k < 3; ++k)
        anchor[k] = to.at[k];
}

// Works out where everything is and which rules count in this step.
void System::Ready(const StepInput& input, double seconds)
{
    const Place whole = Usable(input.model) ? input.model : Place();
    const bool stays = about->staysInWorld;
    const Place previous = world;
    world = Within(whole, now.place);
    unit = stays ? world.scale : 1;
    if (stays)
        MoveAnchor(placed ? previous : world);

    const auto next = [&](std::size_t i, const Place& inModel)
    {
        const Place place = stays ? Within(whole, inModel) : SeenFrom(now.place, inModel);
        Moving m{placed ? before[i] : place, place};
        before[i] = place;
        for (int k = 0; stays && k < 3; ++k)
        {
            m.from.at[k] -= anchor[k];
            m.to.at[k] -= anchor[k];
        }
        return m;
    };
    source = next(0, now.sourcePlace);
    model = next(1, Place());

    dies = moves = false;
    turn = nullptr;
    grow = nullptr;
    colours = nullptr;
    others = nullptr;
    forces.clear();
    walls.clear();
    steady = Vec3();
    // A step without length does not say how fast the carrier is.
    const Vec3 last = carried;
    carried = Vec3();
    for (std::size_t i = 0; i < now.rules.size(); ++i)
    {
        const Moving node = next(2 + i, now.rules[i].place);
        if (!now.rules[i].on)
            continue;
        if (const SpeedOfCarrier* c = std::get_if<SpeedOfCarrier>(&about->rules[i].kind))
        {
            if (stays && placed && seconds > 0)
            {
                const double by = c->part / seconds;
                carried = {static_cast<float>((world.at[0] - previous.at[0]) * by),
                           static_cast<float>((world.at[1] - previous.at[1]) * by),
                           static_cast<float>((world.at[2] - previous.at[2]) * by)};
            }
            else if (!(seconds > 0))
                carried = last;
        }
        else
            AddRule(i, node, input.wind);
    }
    fine = !walls.empty();
    for (const Force& f : forces)
        fine = fine || f.kind != Force::Kind::Along || f.decay != 0 || f.kick != 0;
    placed = true;
}

void System::AddRule(std::size_t rule, const Moving& node, const Vec3& wind)
{
    const RuleKind& kind = about->rules[rule].kind;
    const double strength = now.rules[rule].strength;
    const double lengths = std::max(1e-6, static_cast<double>(std::fabs(unit))); // Lengths are in units of the model.
    Force f;
    f.node = node;
    dies = dies || std::holds_alternative<EndOfLife>(kind);
    moves = moves || std::holds_alternative<Move>(kind);
    if (const Turn* t = std::get_if<Turn>(&kind))
        turn = t;
    else if (const GrowAndShrink* g = std::get_if<GrowAndShrink>(&kind))
        grow = g;
    else if (const ColourOverLife* c = std::get_if<ColourOverLife>(&kind))
        colours = c;
    else if (const LeaveOthers* l = std::get_if<LeaveOthers>(&kind))
        others = l;
    else if (const Pull* p = std::get_if<Pull>(&kind))
    {
        f.axis = p->axis;
        f.strength = strength * PULL * unit;
        f.decay = p->decay / lengths;
        f.kick = std::fabs(TURBULENCE * p->turbulence * p->turbulenceScale * unit);
        f.kind = p->towardNode ? Force::Kind::Toward : Force::Kind::Along;
        if (f.strength != 0 || f.kick != 0)
            forces.push_back(f);
    }
    else if (const Drag* d = std::get_if<Drag>(&kind))
    {
        f.kind = Force::Kind::Drag;
        f.axis = d->axis;
        f.strength = fades[rule];
        f.range = d->range * lengths;
        f.end = d->falloff * lengths;
        if (f.strength > 0)
            forces.push_back(f);
    }
    else if (const septim::particles::Push* q = std::get_if<septim::particles::Push>(&kind))
    {
        f.kind = q->shape == PushShape::Point  ? Force::Kind::PushPoint
                 : q->shape == PushShape::Line ? Force::Kind::PushLine
                                               : Force::Kind::PushPlane;
        f.decayType = q->decayType;
        f.axis = q->axis;
        f.strength = strength * unit;
        f.decay = q->decay * lengths;
        if (f.strength != 0)
            forces.push_back(f);
    }
    else if (const Bounce* b = std::get_if<Bounce>(&kind))
    {
        const float half = std::fabs(node.to.scale) / 2;
        walls.push_back({b, node, std::fabs(b->width) * half, std::fabs(b->height) * half});
    }
    else if (std::holds_alternative<Wind>(kind) && Usable(wind))
    {
        const Vec3 blows = wind * static_cast<float>(WIND * strength * unit);
        // Into the space of the system, for particles that are kept there.
        const float* m = world.turned;
        steady = steady + (about->staysInWorld ? blows
                                               : Vec3{m[0] * blows.x + m[3] * blows.y + m[6] * blows.z,
                                                      m[1] * blows.x + m[4] * blows.y + m[7] * blows.z,
                                                      m[2] * blows.x + m[5] * blows.y + m[8] * blows.z});
    }
}

void System::Reset()
{
    living = 0;
    box.reset();
}

void System::Step(const StepInput& input)
{
    Repair();
    if (input.seconds < 0)
    {
        Reset();
        if (births)
            moment = births->Wrap(moment + std::max(input.seconds, -LONGEST_STEP));
    }
    const double seconds = input.seconds > 0 ? std::min(input.seconds, LONGEST_STEP) : 0;
    Ready(input, seconds);
    const double longest = LongestLife(now.source, now.lifeScale);
    // Out of view for longer than a life: a flame is as it was, so it is never empty when the player looks back.
    const bool gap = births && births->Repeats() && dies && seconds > SHORTEST_GAP &&
                     seconds > static_cast<double>(now.source.life) * now.lifeScale;
    if (seconds > 0 && !gap)
        Bear(seconds, longest);
    linesBefore = now.lines;
    Measure();
}

// Where a particle is in the world.
void System::At(std::size_t i, double (&place)[3]) const
{
    const double inside[3] = {x[i], y[i], z[i]};
    if (about->staysInWorld)
        for (int k = 0; k < 3; ++k)
            place[k] = anchor[k] + inside[k];
    else
        PutAt(world, inside, place);
}

float System::HalfSide(std::size_t i) const
{
    float grown = 1;
    if (grow)
    {
        if (grow->grow > 0 && generation[i] == grow->growGeneration)
            grown = std::min(grown, age[i] / grow->grow);
        if (grow->shrink > 0 && generation[i] == grow->shrinkGeneration)
            grown = std::min(grown, (life[i] - age[i]) / grow->shrink);
        grown = std::max(grown, 0.001f);
    }
    return size[i] * grown * world.scale;
}

Colour System::ColourOf(std::size_t i) const
{
    return colours ? ColourAt(colours->moments, age[i] / life[i]) : about->source.colour;
}

Particle System::Look(std::size_t i) const
{
    Particle p;
    At(i, p.place);
    if (moves)
        p.velocity = Vec3{vx[i], vy[i], vz[i]} + carried;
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

// The box, and an end to particles that hit a wall that ends them or left the world: their numbers would soon be none.
void System::Measure()
{
    std::size_t kept = 0;
    for (std::size_t i = 0; i < living; ++i)
        if (life[i] >= 0 && std::fabs(x[i]) + std::fabs(y[i]) + std::fabs(z[i]) < OUT_OF_THE_WORLD &&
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
        b.least[k] = std::numeric_limits<double>::infinity();
        b.most[k] = -std::numeric_limits<double>::infinity();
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
} // namespace septim::particles::detail
