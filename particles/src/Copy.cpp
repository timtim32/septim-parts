#include "Exact.h"
#include "System.h"
#include "septim/particles/Effect.h"

#include <cmath>
#include <utility>

namespace septim::particles
{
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
            copy.systems[i].Prepare(all[i], of->Births(i), detail::Mixed(seed) + i);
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
    detail::System& s = systems[system];
    s.births = std::move(births);
    s.moment = s.births ? s.births->Wrap(moment) : 0;
}

void Copy::Reset()
{
    for (detail::System& s : systems)
        s.Reset();
}

void Copy::Step(const StepInput& input) noexcept
{
    for (detail::System& s : systems)
        s.Step(input);
}

void Copy::Step(std::size_t system, const StepInput& input) noexcept { systems[system].Step(input); }

std::size_t Copy::Living(std::size_t system) const { return systems[system].living; }

std::optional<Bounds> Copy::BoundsOf(std::size_t system) const { return systems[system].box; }

void Copy::Write(std::size_t system, Drawn* out, const double (&origin)[3]) const noexcept
{
    const detail::System& s = systems[system];
    for (std::size_t i = 0; i < s.living; ++i)
    {
        double place[3];
        s.At(i, place);
        const Colour colour = s.ColourOf(i);
        Drawn& d = out[i];
        for (int k = 0; k < 3; ++k)
            d.place[k] = static_cast<float>(place[k] - origin[k]);
        d.halfSide = s.HalfSide(i);
        d.angle = static_cast<float>(s.angle[i] - 2 * detail::PI * std::floor(s.angle[i] / (2 * detail::PI) + 0.5));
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
