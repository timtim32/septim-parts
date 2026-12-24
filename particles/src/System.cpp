// What a system does around a step: the places and rules of the moment, and what comes out.
#include "System.h"

#include "Checks.h"
#include "Exact.h"

#include <algorithm>
#include <cmath>
#include <cstring>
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

// To the bit, so that what is worked out from it is the same to the bit.
bool Same(const Place& a, const Place& b) { return std::memcmp(&a, &b, sizeof(Place)) == 0; }
bool Same(const Vec3& a, const Vec3& b) { return std::memcmp(&a, &b, sizeof(Vec3)) == 0; }

// The others stand nowhere: their place does nothing.
bool HasNode(const RuleKind& kind)
{
    return std::holds_alternative<Pull>(kind) || std::holds_alternative<Drag>(kind) ||
           std::holds_alternative<septim::particles::Push>(kind) || std::holds_alternative<Bounce>(kind);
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
        nodes = nodes || HasNode(r.kind);
        bounces += std::holds_alternative<Bounce>(r.kind) ? 1U : 0U;
    }
    if (const Lines* lines = std::get_if<Lines>(&description.source.shape))
        now.lines = linesBefore = lines->start;
    forces.reserve(description.rules.size());
    walls.reserve(bounces);
    before.resize(2 + description.rules.size());
    room = static_cast<std::size_t>(std::max(0, description.room));
    // What the rules were, eleven rows of numbers, and behind them a byte for each particle.
    rows = std::make_unique<float[]>(2 * description.rules.size() + 11 * room + (room + 3) / 4);
    rulesBefore = rows.get();
    float* next = rulesBefore + 2 * description.rules.size();
    for (float** row : {&x, &y, &z, &vx, &vy, &vz, &age, &life, &size, &angle, &turning})
    {
        *row = next;
        next += room;
    }
    generation = reinterpret_cast<std::uint8_t*>(next);
    ends.resize(room);
}

// Whether Ready would find exactly what it found in the last step. Then all that it filled still holds.
bool System::SameAsBefore(const StepInput& input) const
{
    if (!settled || now.rules.size() != about->rules.size() || !Same(input.model, modelBefore) ||
        !Same(now.place, placeBefore) || !Same(now.sourcePlace, sourceBefore) || !Same(input.wind, windBefore))
        return false;
    // Without particles the point they are seen from goes to where the system is.
    if (about->staysInWorld && living == 0 && std::memcmp(anchor, world.at, sizeof(anchor)) != 0)
        return false;
    for (std::size_t i = 0; i < now.rules.size(); ++i)
    {
        const RuleNow& rule = now.rules[i];
        if (std::memcmp(&rule.strength, &rulesBefore[2 * i], sizeof(float)) != 0 ||
            rule.on != (rulesBefore[2 * i + 1] != 0) ||
            (nodes && HasNode(about->rules[i].kind) && !Same(rule.place, before[2 + i].inModel)))
            return false;
    }
    return true;
}

// What the game set to something that is no number goes back to what the description says.
void System::Repair()
{
    if (!Usable(now.source))
        now.source = about->source.numbers;
    for (float* scale : {&now.speedScale, &now.sizeScale, &now.lifeScale})
        if (!Usable(*scale))
            *scale = 1;
    const Lines* lines = std::get_if<Lines>(&about->source.shape);
    if (!lines)
        return;
    now.lines.resize(lines->start.size());
    for (std::size_t i = 0; i < now.lines.size(); ++i)
        if (!Usable(now.lines[i].from) || !Usable(now.lines[i].to))
            now.lines[i] = lines->start[i];
}

// The same for what does not change in most steps.
void System::RepairPlaces()
{
    if (!Usable(now.place))
        now.place = about->place;
    if (!Usable(now.sourcePlace))
        now.sourcePlace = about->source.place;
    now.rules.resize(about->rules.size());
    for (std::size_t i = 0; i < now.rules.size(); ++i)
    {
        if (!Usable(now.rules[i].strength))
            now.rules[i].strength = about->rules[i].start.strength;
        if (HasNode(about->rules[i].kind) && !Usable(now.rules[i].place))
            now.rules[i].place = about->rules[i].start.place;
    }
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

// Where a node was and is. `parentsStand`: what it hangs under has not moved since the last step.
Moving System::Next(std::size_t node, const Place& inModel, const Place& whole, bool parentsStand)
{
    Node& last = before[node];
    Moving m;
    if (placed && parentsStand && Same(last.inModel, inModel))
        m.from = m.to = last.place;
    else
    {
        m.to = about->staysInWorld ? Within(whole, inModel) : SeenFrom(now.place, inModel);
        m.from = placed ? last.place : m.to;
        settled = settled && placed && Same(m.from, m.to);
        last = {inModel, m.to};
    }
    for (int k = 0; about->staysInWorld && k < 3; ++k)
    {
        m.from.at[k] -= anchor[k];
        m.to.at[k] -= anchor[k];
    }
    return m;
}

// Works out where everything is and which rules count in this step.
void System::Ready(const StepInput& input, double seconds)
{
    RepairPlaces();
    const Place whole = Usable(input.model) ? input.model : Place();
    const bool stays = about->staysInWorld;
    const Place previous = world;
    const bool modelStands = placed && Same(modelBefore, whole), systemStands = placed && Same(placeBefore, now.place);
    const bool parentsStand = stays ? modelStands : systemStands;
    if (!modelStands || !systemStands)
        world = Within(whole, now.place);
    settled = true; // Unless a node turns out to have moved, or the carrier has a speed.
    modelBefore = whole;
    placeBefore = now.place;
    sourceBefore = now.sourcePlace;
    windBefore = input.wind;
    unit = stays ? world.scale : 1;
    if (stays)
        MoveAnchor(placed ? previous : world);

    source = Next(0, now.sourcePlace, whole, parentsStand);
    model = Next(1, Place(), whole, parentsStand);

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
        const RuleKind& kind = about->rules[i].kind;
        rulesBefore[2 * i] = now.rules[i].strength;
        rulesBefore[2 * i + 1] = now.rules[i].on ? 1.0f : 0.0f;
        if (HasNode(kind))
        {
            // Also while the rule is off, so that it knows where it came from.
            const Moving node = Next(2 + i, now.rules[i].place, whole, parentsStand);
            if (now.rules[i].on)
                AddForce(i, node);
            continue;
        }
        if (!now.rules[i].on)
            continue;
        if (const SpeedOfCarrier* c = std::get_if<SpeedOfCarrier>(&kind))
        {
            if (placed && seconds > 0)
            {
                // The speed in the world, times the scale of the system.
                const double by = c->part * static_cast<double>(world.scale) / seconds;
                carried = {static_cast<float>((world.at[0] - previous.at[0]) * by),
                           static_cast<float>((world.at[1] - previous.at[1]) * by),
                           static_cast<float>((world.at[2] - previous.at[2]) * by)};
                // Who moves with the model gets it on top of that, in the space of the system.
                if (!stays && world.scale != 0)
                    carried = TurnedBack(world, carried) * (1 / world.scale);
            }
            else if (!(seconds > 0))
                carried = last;
        }
        else
            AddRule(i, input.wind);
    }
    fine = !walls.empty();
    for (const Force& f : forces)
        fine = fine || f.kind != Force::Kind::Along || f.decay != 0 || f.kick != 0;
    settled = settled && carried.x == 0 && carried.y == 0 && carried.z == 0;
    placed = true;
}

// A rule that has no place of its own.
void System::AddRule(std::size_t rule, const Vec3& wind)
{
    const RuleKind& kind = about->rules[rule].kind;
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
    else if (std::holds_alternative<Wind>(kind) && Usable(wind))
    {
        const Vec3 blows = wind * static_cast<float>(WIND * now.rules[rule].strength * unit);
        // Into the space of the system, for particles that are kept there.
        steady = steady + (about->staysInWorld ? blows : TurnedBack(world, blows));
    }
}

// A rule that works from its node.
void System::AddForce(std::size_t rule, const Moving& node)
{
    const RuleKind& kind = about->rules[rule].kind;
    const double strength = now.rules[rule].strength;
    const double lengths = std::max(1e-6, static_cast<double>(std::fabs(unit))); // Lengths are in units of the model.
    Force f;
    f.node = node;
    if (const Pull* p = std::get_if<Pull>(&kind))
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
    if (!SameAsBefore(input))
        Ready(input, seconds);
    const double longest = LongestLife(now.source, now.lifeScale);
    // Out of view for longer than a life: a flame is as it was, so it is never empty when the player looks back.
    const bool gap = births && births->Repeats() && dies && seconds > SHORTEST_GAP &&
                     seconds > static_cast<double>(now.source.life) * now.lifeScale;
    if (seconds > 0 && !gap)
        Bear(seconds, longest);
    if (!linesBefore.empty())
        linesBefore = now.lines;
    Measure();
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

void System::Write(Drawn* out, const double (&origin)[3]) const
{
    for (std::size_t i = 0; i < living; ++i)
    {
        double place[3];
        At(i, place);
        const Colour colour = ColourOf(i);
        Drawn& d = out[i];
        for (int k = 0; k < 3; ++k)
            d.place[k] = static_cast<float>(place[k] - origin[k]);
        d.halfSide = HalfSide(i);
        d.angle = static_cast<float>(angle[i] - 2 * PI * std::floor(angle[i] / (2 * PI) + 0.5));
        d.colour[0] = colour.r;
        d.colour[1] = colour.g;
        d.colour[2] = colour.b;
        d.colour[3] = colour.a;
    }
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
    constexpr double FAR = std::numeric_limits<double>::infinity();
    double least[3] = {FAR, FAR, FAR}, most[3] = {-FAR, -FAR, -FAR};
    for (std::size_t i = 0; i < living; ++i)
    {
        double place[3];
        At(i, place);
        const double reach = std::fabs(HalfSide(i)) * 1.41421356237309505; // To a corner.
        for (int k = 0; k < 3; ++k)
        {
            least[k] = std::min(least[k], place[k] - reach);
            most[k] = std::max(most[k], place[k] + reach);
        }
    }
    box = Bounds{{least[0], least[1], least[2]}, {most[0], most[1], most[2]}};
}
} // namespace septim::particles::detail
