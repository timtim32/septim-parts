// Runs an effect many times without a game and works out what its particles do, as the measurements of the describing
// side do. For the tool and for the tests.
#ifndef SEPTIM_PARTICLES_TOOLS_MEASURE_H
#define SEPTIM_PARTICLES_TOOLS_MEASURE_H

#include "EffectFile.h"
#include "Exact.h"
#include "Random.h"
#include "septim/particles/Effect.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace measure
{
using namespace septim::particles;

enum Quantity
{
    COUNT,
    COVER,
    X,
    Y,
    Z,
    VX,
    VY,
    VZ,
    SPEED,
    SIZE,
    R,
    G,
    B,
    A,
    SPIN,
    AGE,
    LIFE,
    WITHOUT_SPREAD
};
const char* const NAMES[] = {"count", "cover", "x", "y", "z", "vx",   "vy",  "vz",  "speed",
                             "size",  "r",     "g", "b", "a", "spin", "age", "life"};
const Quantity SPREAD[] = {X, Y, Z, SPEED, SIZE, A, AGE, LIFE};
constexpr int SPREADS = 8;
constexpr int ALL = WITHOUT_SPREAD + SPREADS;

// Mean and spread of numbers that come one at a time.
struct Mean
{
    double n = 0, mean = 0, squares = 0;
    void Add(double v)
    {
        n += 1;
        const double d = v - mean;
        mean += d / n;
        squares += d * (v - mean);
    }
    double Spread() const { return n > 1 ? std::sqrt(squares / (n - 1)) : 0; }
};

// Something that happens after a moment.
struct Event
{
    std::string kind;
    double at = 0, seconds = 0;
};

struct Moment
{
    double t = 0, clock = 0;
    bool after = false; // The first step after an event.
};

struct Options
{
    int rate = 60, samples = 6, runs = 50;
    double seconds = 4, start = 1024, phase = -1; // Below 0: by chance from 0 to 100, anew in every run.
    std::uint64_t seed = 1;
    // Of the whole model: its scale, degrees around x and units a second along x.
    double scale = 1, tilt = 0, move = 0;
    double wind = 0, windAngle = 0; // In degrees, 0 is along y.
    double most = 0;                // Births a second; 0 is no limit.
    std::vector<Event> events;
};

inline void Look(const Copy& copy, std::size_t system, Mean* means)
{
    Mean one[WITHOUT_SPREAD];
    double cover = 0;
    const std::size_t living = copy.Living(system);
    for (std::size_t i = 0; i < living; ++i)
    {
        const Particle p = copy.Look(system, i);
        const double speed = std::sqrt(static_cast<double>(p.velocity.x) * p.velocity.x +
                                       static_cast<double>(p.velocity.y) * p.velocity.y +
                                       static_cast<double>(p.velocity.z) * p.velocity.z);
        const double values[WITHOUT_SPREAD] = {
            0,     0,          p.place[0], p.place[1], p.place[2], p.velocity.x, p.velocity.y,         p.velocity.z,
            speed, p.halfSide, p.colour.r, p.colour.g, p.colour.b, p.colour.a,   std::fabs(p.turning), p.age,
            p.life};
        for (int q = X; q < WITHOUT_SPREAD; ++q)
            one[q].Add(values[q]);
        cover += 4.0 * p.halfSide * p.halfSide * p.colour.a;
    }
    means[COUNT].Add(static_cast<double>(living));
    means[COVER].Add(cover);
    for (int q = X; q < WITHOUT_SPREAD && living > 0; ++q)
        means[q].Add(one[q].mean);
    for (int q = 0; q < SPREADS && living > 1; ++q)
        means[WITHOUT_SPREAD + q].Add(one[SPREAD[q]].Spread());
}

// Of each system the quantities of all moments, ALL for each moment.
struct Measured
{
    std::vector<Moment> moments;
    std::vector<std::vector<Mean>> systems;
};

// One copy that runs, with the clock that the changing values follow.
class Running
{
public:
    Running(Copy& what, const effect_file::EffectOfFile& of, const Options& how, double ahead)
        : copy(what), effect(of), o(how), clocks(o.start + ahead), chance(ahead)
    {
        const double turned = o.tilt * detail::PI / 180, blows = o.windAngle * detail::PI / 180;
        input.model.scale = static_cast<float>(o.scale);
        const float c = static_cast<float>(std::cos(turned)), s = static_cast<float>(std::sin(turned));
        input.model.turned[4] = input.model.turned[8] = c;
        input.model.turned[5] = s;
        input.model.turned[7] = -s;
        input.wind = {static_cast<float>(o.wind * std::sin(blows)), static_cast<float>(o.wind * std::cos(blows)), 0};
    }

    void Step(double seconds)
    {
        // The values of the middle of the step, so that the length of the steps does not show.
        for (const effect_file::Changing& c : effect.changing)
        {
            const float value = c.At((c.once ? passed : passed + clocks) + seconds / 2);
            SystemNow& now = copy.Now(c.system);
            if (c.number)
                now.source.*c.number = value;
            for (const std::size_t rule : c.rules)
                if (c.isSwitch)
                    now.rules[rule].on = value != 0;
                else
                    now.rules[rule].strength = value;
        }
        while (told < effect.told.size() && effect.told[told].moment <= passed + seconds + 1e-9)
            Tell(effect.told[told++]);
        passed += seconds;
        moved += std::max(0.0, seconds);
        input.model.at[0] = o.move * moved;
        input.seconds = seconds;
        copy.Step(input);
    }

private:
    void Tell(const effect_file::Told& t)
    {
        using What = effect_file::Told::What;
        SystemNow& now = copy.Now(t.system);
        switch (t.what)
        {
        case What::Timeline:
            copy.Play(t.system, t.births, t.byTheClock ? chance : t.at);
            break;
        case What::SystemPlace:
            now.place = t.place;
            break;
        case What::SourcePlace:
            now.sourcePlace = t.place;
            break;
        case What::SourceNumber:
            now.source.*t.number = t.value;
            break;
        case What::RulePlace:
        case What::RuleStrength:
        case What::RuleOn:
            for (const std::size_t rule : t.rules)
                if (t.what == What::RulePlace)
                    now.rules[rule].place = t.place;
                else if (t.what == What::RuleStrength)
                    now.rules[rule].strength = t.value;
                else
                    now.rules[rule].on = t.value != 0;
            break;
        }
    }

    Copy& copy;
    const effect_file::EffectOfFile& effect;
    const Options& o;
    StepInput input;
    double clocks, chance, passed = 0, moved = 0;
    std::size_t told = 0; // How much of what the game tells was said.
};

// Lets an event happen. Gives the time that it adds to the next step.
inline double Happen(const Event& e, Copy& copy, Running& running)
{
    if (e.kind == "gap")
        return e.seconds;
    if (e.kind == "menu")
        for (int i = 0; i < 100; ++i)
            running.Step(0);
    else if (e.kind == "back")
        running.Step(-e.seconds);
    else if (e.kind == "load")
        for (int i = 0; i < 20; ++i)
            running.Step(std::max(1.0 / 60, e.seconds / 20));
    else if (e.kind == "reset")
        copy.Reset();
    else if (e.kind == "stop")
        for (std::size_t s = 0; s < copy.Systems(); ++s)
            copy.Stop(s);
    return 0;
}

// Gives the checked effect, or nothing and an error.
inline std::shared_ptr<const Effect> Measure(const effect_file::EffectOfFile& read, const Options& o, Measured& result,
                                             std::string& error)
{
    Description description = read.description;
    for (SystemDescription& s : description.systems)
        s.births.mostASecond = static_cast<float>(o.most);
    const std::shared_ptr<const Effect> effect = Effect::Make(std::move(description), error);
    if (!effect)
        return nullptr;
    const std::size_t systems = effect->Data().systems.size();
    const int between = o.rate / o.samples;
    const int steps = static_cast<int>(std::floor(o.seconds * o.samples + 1e-6)) * between;
    result.moments.clear();
    result.systems.assign(systems, {});
    std::vector<Moment>& moments = result.moments;
    std::vector<std::vector<Mean>>& all = result.systems;
    for (int run = 0; run < o.runs; ++run)
    {
        const std::uint64_t seed = o.seed * 1000003 + static_cast<std::uint64_t>(run);
        std::optional<Copy> copy = Copy::Make(effect, seed, error);
        if (!copy)
        {
            error = error.empty() ? "no memory" : error;
            return nullptr;
        }
        const double ahead = o.phase >= 0 ? o.phase : detail::Random(seed, 0).Next() * 100;
        for (std::size_t s = 0; s < systems; ++s)
            if (!effect->Births(s)->Once())
                copy->Play(s, effect->Births(s), o.start + ahead);
        Running running(*copy, read, o, ahead);
        running.Step(0);
        std::size_t m = 0;
        double skipped = 0;
        const auto look = [&](int step, bool after)
        {
            if (run == 0)
            {
                const double t = static_cast<double>(step) / o.rate;
                moments.push_back({t, t + skipped, after});
                for (std::vector<Mean>& means : all)
                    means.resize(moments.size() * ALL);
            }
            for (std::size_t s = 0; s < systems; ++s)
                Look(*copy, s, &all[s][m * ALL]);
            ++m;
        };
        look(0, false);
        for (int step = 1; step <= steps; ++step)
        {
            double longer = 0;
            bool after = false;
            for (const Event& e : o.events)
                if (static_cast<int>(std::floor(e.at * o.rate + 0.5)) == step - 1)
                {
                    longer += Happen(e, *copy, running);
                    skipped += e.kind == "back" ? -e.seconds : e.kind == "gap" || e.kind == "load" ? e.seconds : 0;
                    after = true;
                }
            running.Step(1.0 / o.rate + longer);
            if (after || step % between == 0)
                look(step, after);
        }
    }
    return effect;
}
} // namespace measure

#endif
