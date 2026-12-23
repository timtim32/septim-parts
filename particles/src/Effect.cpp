#include "septim/particles/Effect.h"

#include "Checks.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <utility>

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
        return Usable(p.axis) && Usable(p.decay) ? nullptr : "a pull is not a number";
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
