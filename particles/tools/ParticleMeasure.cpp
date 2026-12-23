// Runs an effect many times without a game and writes what its particles did, in the format of the describing side, so
// that compare_particles.py can hold it against the old particles.
#include "EffectFile.h"
#include "septim/particles/Effect.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace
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

struct Options
{
    int rate = 60, samples = 6, runs = 50;
    double seconds = 4, start = 1024, phase = -1; // Below 0: by chance from 0 to 100, anew in every run.
    std::uint64_t seed = 1;
};

void Look(const Copy& copy, std::size_t system, Mean* means)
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

std::string Text(double v)
{
    char text[40];
    std::snprintf(text, sizeof(text), "%.9g", v);
    return text;
}

void Numbers(std::ostream& out, const std::vector<Mean>& means, int quantity, bool spread)
{
    out << '[';
    for (std::size_t m = 0; m * ALL < means.size(); ++m)
    {
        const Mean& v = means[m * ALL + static_cast<std::size_t>(quantity)];
        out << (m > 0 ? ", " : "") << (v.n > 0 ? Text(spread ? v.Spread() : v.mean) : "null");
    }
    out << ']';
}

void Runs(std::ostream& out, const std::vector<Mean>& means, int quantity)
{
    out << '[';
    for (std::size_t m = 0; m * ALL < means.size(); ++m)
        out << (m > 0 ? ", " : "") << Text(means[m * ALL + static_cast<std::size_t>(quantity)].n);
    out << ']';
}

std::string Quoted(const std::string& text)
{
    std::string r = "\"";
    for (const char c : text)
    {
        if (c == '"' || c == '\\')
            r += '\\';
        if (static_cast<unsigned char>(c) >= 32)
            r += c;
    }
    return r + '"';
}

bool WriteFile(const char* path, const Effect& effect, const Options& o, const std::vector<std::vector<Mean>>& all)
{
    std::ofstream out(path, std::ios::binary);
    out << "{\"format\": \"septim-particles\", \"version\": 1, \"made_by\": \"septim_particles\",\n \"setup\": "
           "{\"rate\": "
        << o.rate << ", \"samples\": " << o.samples << ", \"seconds\": " << Text(o.seconds) << ", \"runs\": " << o.runs
        << ", \"seed\": " << o.seed << ", \"start\": " << Text(o.start);
    if (o.phase >= 0)
        out << ", \"phase\": " << Text(o.phase);
    out << "},\n \"moments\": [";
    const std::size_t moments = all.empty() ? 0 : all[0].size() / ALL;
    for (std::size_t m = 0; m < moments; ++m)
    {
        const std::string t = Text(static_cast<double>(m) / o.samples);
        out << (m > 0 ? ", " : "") << "{\"t\": " << t << ", \"clock\": " << t << '}';
    }
    out << "],\n \"systems\": [";
    for (std::size_t s = 0; s < all.size(); ++s)
    {
        const SystemDescription& about = effect.Data().systems[s];
        out << (s > 0 ? "," : "") << "\n  {\"name\": " << Quoted(about.name) << ", \"room\": " << about.room
            << ", \"world\": " << (about.staysInWorld ? "true" : "false") << ",\n   \"runs_1\": ";
        Runs(out, all[s], X);
        out << ",\n   \"runs_2\": ";
        Runs(out, all[s], WITHOUT_SPREAD);
        out << ",\n   \"quantities\": {";
        for (int q = 0; q < ALL; ++q)
        {
            const bool spread = q >= WITHOUT_SPREAD;
            out << (q > 0 ? "," : "") << "\n    \"" << NAMES[spread ? static_cast<int>(SPREAD[q - WITHOUT_SPREAD]) : q]
                << (spread ? "_sd" : "") << "\": {\"mean\": ";
            Numbers(out, all[s], q, false);
            out << ", \"sd\": ";
            Numbers(out, all[s], q, true);
            out << '}';
        }
        out << "}}";
    }
    out << "]}\n";
    out.close();
    return !out.fail();
}

int Run(const char* from, const char* to, const Options& o)
{
    std::ifstream file(from, std::ios::binary);
    if (!file)
    {
        std::fprintf(stderr, "%s cannot be opened\n", from);
        return 2;
    }
    const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    Description description;
    std::string error;
    std::shared_ptr<const Effect> effect;
    if (effect_file::Read(text, description, error))
        effect = Effect::Make(std::move(description), error);
    if (!effect)
    {
        std::fprintf(stderr, "%s: %s\n", from, error.c_str());
        return 2;
    }

    const std::size_t systems = effect->Data().systems.size();
    const int moments = static_cast<int>(std::floor(o.seconds * o.samples + 1e-6)) + 1;
    const int between = o.rate / o.samples;
    std::vector<std::vector<Mean>> all(systems, std::vector<Mean>(static_cast<std::size_t>(moments) * ALL));
    for (int run = 0; run < o.runs; ++run)
    {
        const std::uint64_t seed = o.seed * 1000003 + static_cast<std::uint64_t>(run);
        std::optional<Copy> copy = Copy::Make(effect, seed, error);
        if (!copy)
        {
            std::fprintf(stderr, "%s: %s\n", from, error.empty() ? "no memory" : error.c_str());
            return 2;
        }
        // Any spread will do here, as long as it is another one for each run.
        const double ahead = o.phase >= 0 ? o.phase : static_cast<double>(seed * 2654435761U % 1000003) / 1000003 * 100;
        for (std::size_t s = 0; s < systems; ++s)
            if (!effect->Births(s)->Once())
                copy->Play(s, effect->Births(s), o.start + ahead);
        for (int m = 0; m < moments; ++m)
        {
            for (int step = 0; m > 0 && step < between; ++step)
            {
                StepInput input;
                input.seconds = 1.0 / o.rate;
                copy->Step(input);
            }
            for (std::size_t s = 0; s < systems; ++s)
                Look(*copy, s, &all[s][static_cast<std::size_t>(m) * ALL]);
        }
    }
    if (!WriteFile(to, *effect, o, all))
    {
        std::fprintf(stderr, "%s cannot be written\n", to);
        return 2;
    }
    return 0;
}
} // namespace

int main(int argc, char** argv)
{
    Options o;
    bool good = argc >= 3 && argc % 2 == 1;
    for (int i = 3; good && i + 1 < argc; i += 2)
    {
        const std::string name = argv[i];
        const double value = std::strtod(argv[i + 1], nullptr);
        if (name == "--rate")
            o.rate = static_cast<int>(value);
        else if (name == "--samples")
            o.samples = static_cast<int>(value);
        else if (name == "--runs")
            o.runs = static_cast<int>(value);
        else if (name == "--seconds")
            o.seconds = value;
        else if (name == "--seed")
            o.seed = static_cast<std::uint64_t>(value);
        else if (name == "--phase")
            o.phase = value;
        else if (name == "--start")
            o.start = value;
        else
            good = false;
    }
    good = good && o.samples > 0 && o.rate > 0 && o.rate % o.samples == 0 && o.runs > 0 && o.seconds >= 0 &&
           o.seconds * o.samples < 1e6;
    if (!good)
    {
        std::fprintf(stderr, "particle_measure EFFECT.json OUT.json [--rate 60] [--runs 50] [--seconds 4] [--seed 1]\n"
                             "                 [--samples 6] [--phase SECONDS] [--start 1024]\n"
                             "--samples is how often a second to look; --rate must be a multiple of it.\n");
        return 2;
    }
    return Run(argv[1], argv[2], o);
}
