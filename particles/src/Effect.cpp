#include "septim/particles/Effect.h"

#include "Checks.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <variant>
#include <vector>

namespace septim::particles
{
namespace
{
using detail::Usable;

struct Problem
{
    const char* operator()(const EndOfLife&) const { return nullptr; }
    const char* operator()(const Move&) const { return nullptr; }
    const char* operator()(const ColourOverLife& c) const
    {
        for (std::size_t i = 0; i < c.moments.size(); ++i)
        {
            const ColourMoment& m = c.moments[i];
            if (!Usable(m.moment) || !Usable(m.colour) || (i > 0 && m.moment < c.moments[i - 1].moment))
                return "the colours over life are not in order, or not numbers";
        }
        return c.moments.empty() ? "there are no colours in the colours over life" : nullptr;
    }
    const char* operator()(const GrowAndShrink& g) const
    {
        return Usable(g.grow) && Usable(g.shrink) ? nullptr : "growing or shrinking is not a number";
    }
    const char* operator()(const Turn& t) const
    {
        return Usable(t.speed) && Usable(t.speedVariation) && Usable(t.angle) && Usable(t.angleVariation)
                   ? nullptr
                   : "the turning is not a number";
    }
    const char* operator()(const Pull& p) const
    {
        return Usable(p.axis) && Usable(p.decay) && Usable(p.turbulence) && Usable(p.turbulenceScale)
                   ? nullptr
                   : "a pull is not a number";
    }
    const char* operator()(const Drag& d) const
    {
        // Range and falloff may be endless.
        return Usable(d.axis) && Usable(d.part) && !std::isnan(d.range) && !std::isnan(d.falloff)
                   ? nullptr
                   : "a drag is not a number";
    }
    const char* operator()(const Wind&) const { return nullptr; }
    const char* operator()(const Push& p) const
    {
        return Usable(p.axis) && Usable(p.decay) ? nullptr : "a push is not a number";
    }
    const char* operator()(const Bounce& b) const
    {
        return Usable(b.alongWidth) && Usable(b.alongHeight) && Usable(b.width) && Usable(b.height) && Usable(b.bounce)
                   ? nullptr
                   : "a rectangle is not a number";
    }
    const char* operator()(const SpeedOfCarrier& c) const
    {
        return Usable(c.part) ? nullptr : "the part of the carrier's speed is not a number";
    }
    const char* operator()(const LeaveOthers& l) const
    {
        if (l.generations > 200)
            return "too many generations";
        return Usable(l.part) && Usable(l.speedChaos) && Usable(l.directionChaos) && Usable(l.life) &&
                       Usable(l.lifeVariation)
                   ? nullptr
                   : "what a particle leaves is not a number";
    }
    const char* operator()(const Ball& b) const
    {
        return Usable(b.radius) ? nullptr : "the ball of the source is not a number";
    }
    const char* operator()(const Mesh& m) const
    {
        if (!Usable(m.axis))
            return "the axis of the mesh is not a number";
        for (const MeshPart& p : m.parts)
        {
            if (!Usable(p.place))
                return "the place of a mesh is not a number";
            if (!p.normals.empty() && p.normals.size() != p.points.size())
                return "a mesh has not as many normals as points";
            for (const std::vector<Vec3>* all : {&p.points, &p.normals})
                for (const Vec3& v : *all)
                    if (!Usable(v))
                        return "a point of a mesh is not a number";
            for (const std::uint32_t t : p.triangles)
                if (t >= p.points.size())
                    return "a triangle of a mesh has a point that is not there";
        }
        return nullptr;
    }
    const char* operator()(const Lines& l) const
    {
        for (const Line& line : l.start)
            if (!Usable(line.from) || !Usable(line.to))
                return "a line of the source is not a number";
        return nullptr;
    }
    const char* operator()(const Box& b) const
    {
        return Usable(b.x) && Usable(b.y) && Usable(b.z) ? nullptr : "the box of the source is not a number";
    }
    const char* operator()(const Cylinder& c) const
    {
        return Usable(c.radius) && Usable(c.height) ? nullptr : "the cylinder of the source is not a number";
    }
};

const char* ProblemOf(const SystemDescription& s)
{
    if (s.room > MOST_ROOM)
        return "too much room";
    if (!Usable(s.place) || !Usable(s.source.place))
        return "a place is not a number";
    if (!Usable(s.source.numbers) || !Usable(s.source.colour))
        return "a number of the source is not a number";
    if (const char* problem = std::visit(Problem(), s.source.shape))
        return problem;
    for (const Rule& r : s.rules)
    {
        if (!Usable(r.start.strength) || !Usable(r.start.place))
            return "the strength or the place of a rule is not a number";
        if (const char* problem = std::visit(Problem(), r.kind))
            return problem;
    }
    return nullptr;
}
// Meshes made of strips hold triangles that name a point twice and have no surface. When chance falls on one of those,
// the next real one is taken. Measured. Here they are replaced beforehand.
void Mend(MeshPart& part)
{
    std::vector<std::uint32_t>& t = part.triangles;
    t.resize(t.size() / 3 * 3);
    std::size_t next = t.size();
    // Twice around, because the first real one follows on the last.
    for (std::size_t k = 2 * t.size(); k > 0; k -= 3)
    {
        const std::size_t i = (k - 3) % t.size();
        if (t[i] != t[i + 1] && t[i + 1] != t[i + 2] && t[i] != t[i + 2])
            next = i;
        else if (next < t.size())
            std::copy(t.begin() + static_cast<std::ptrdiff_t>(next), t.begin() + static_cast<std::ptrdiff_t>(next) + 3,
                      t.begin() + static_cast<std::ptrdiff_t>(i));
    }
}
} // namespace

std::shared_ptr<const Effect> Effect::Make(Description description, std::string& error) noexcept
{
    try
    {
        error.clear();
        if (description.systems.size() > MOST_SYSTEMS)
        {
            error = "too many systems";
            return nullptr;
        }
        auto effect = std::make_shared<Effect>();
        effect->timelines.reserve(description.systems.size());
        int together = 0;
        for (const SystemDescription& s : description.systems)
        {
            std::shared_ptr<const Timeline> births;
            if (const char* problem = ProblemOf(s))
                error = problem;
            else
            {
                births = Timeline::Make(s.births, error);
                together += std::max(0, s.room); // At most 1000 times 100,000, so it fits.
                if (births && together > MOST_ROOM_TOGETHER)
                    error = "too much room together";
            }
            if (!error.empty() || !births)
            {
                error = s.name + ": " + (error.empty() ? "no memory" : error);
                return nullptr;
            }
            effect->timelines.push_back(std::move(births));
        }
        effect->data = std::move(description);
        for (SystemDescription& s : effect->data.systems)
            if (Mesh* mesh = std::get_if<Mesh>(&s.source.shape))
                for (MeshPart& p : mesh->parts)
                    Mend(p);
        return effect;
    }
    catch (...)
    {
        return nullptr; // No memory.
    }
}

double Effect::Length() const
{
    double length = 0;
    for (std::size_t i = 0; i < data.systems.size(); ++i)
    {
        const Timeline& births = *timelines[i];
        const double life = detail::LongestLife(data.systems[i].source.numbers, 1);
        if (births.BornInRound() <= 0 || data.systems[i].room <= 0 || life <= 0)
            continue;
        if (births.Repeats())
            return std::numeric_limits<double>::infinity();
        length = std::max(length, births.MomentOf(births.BornInRound()) - births.Begin() + life);
    }
    return length;
}
} // namespace septim::particles
