// Runs an effect many times without a game and writes what its particles did, in the format of the describing side, so
// that compare_particles.py can hold it against the old particles.
#include "Measure.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

namespace
{
using namespace measure;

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

bool WriteFile(const char* path, const Effect& effect, const Options& o, const std::vector<Moment>& moments,
               const std::vector<std::vector<Mean>>& all)
{
    std::ofstream out(path, std::ios::binary);
    out << "{\"format\": \"septim-particles\", \"version\": 1, \"made_by\": \"septim_particles\",\n \"setup\": "
           "{\"rate\": "
        << o.rate << ", \"samples\": " << o.samples << ", \"seconds\": " << Text(o.seconds) << ", \"runs\": " << o.runs
        << ", \"seed\": " << o.seed << ", \"start\": " << Text(o.start) << ", \"scale\": " << Text(o.scale)
        << ", \"tilt\": " << Text(o.tilt) << ", \"move\": [" << Text(o.move) << ", 0, 0], \"wind\": " << Text(o.wind)
        << ", \"wind_angle\": " << Text(o.windAngle);
    if (o.phase >= 0)
        out << ", \"phase\": " << Text(o.phase);
    out << "},\n \"moments\": [";
    for (std::size_t m = 0; m < moments.size(); ++m)
        out << (m > 0 ? ", " : "") << "{\"t\": " << Text(moments[m].t) << ", \"clock\": " << Text(moments[m].clock)
            << (moments[m].after ? ", \"after\": true}" : "}");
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
    effect_file::EffectOfFile read;
    Measured measured;
    std::string error;
    std::shared_ptr<const Effect> effect;
    json::Value value;
    if (!json::Reader::Read(text, value))
        error = "this is no JSON";
    else if (value["changes"].kind == json::Value::Kind::Nothing
                 ? effect_file::Read(value, read, error)
                 : effect_file::ReadTold(value, static_cast<float>(o.most), read, error))
        effect = Measure(read, o, measured, error);
    if (!effect)
    {
        std::fprintf(stderr, "%s: %s\n", from, error.c_str());
        return 2;
    }
    if (!WriteFile(to, *effect, o, measured.moments, measured.systems))
    {
        std::fprintf(stderr, "%s cannot be written\n", to);
        return 2;
    }
    return 0;
}

// KIND:AT:SECONDS
bool EventOf(const std::string& text, Event& event)
{
    const std::size_t first = text.find(':');
    if (first == std::string::npos)
        return false;
    const std::size_t second = text.find(':', first + 1);
    event.kind = text.substr(0, first);
    event.at = std::strtod(text.c_str() + first + 1, nullptr);
    event.seconds = second == std::string::npos ? 0 : std::strtod(text.c_str() + second + 1, nullptr);
    for (const char* kind : {"gap", "menu", "back", "load", "reset", "stop"})
        if (event.kind == kind)
            return true;
    return false;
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
        else if (name == "--scale")
            o.scale = value;
        else if (name == "--tilt")
            o.tilt = value;
        else if (name == "--move")
            o.move = value;
        else if (name == "--wind")
            o.wind = value;
        else if (name == "--wind-angle")
            o.windAngle = value;
        else if (name == "--most")
            o.most = value;
        else if (name == "--event")
        {
            o.events.emplace_back();
            good = EventOf(argv[i + 1], o.events.back());
        }
        else
            good = false;
    }
    good = good && o.samples > 0 && o.rate > 0 && o.rate % o.samples == 0 && o.runs > 0 && o.seconds >= 0 &&
           o.seconds * o.samples < 1e6;
    if (!good)
    {
        std::fprintf(
            stderr, "particle_measure EFFECT.json|TOLD.json OUT.json [--rate 60] [--runs 50] [--seconds 4] [--seed 1]\n"
                    "                 [--samples 6] [--phase SECONDS] [--start 1024] [--scale 1] [--tilt DEGREES]\n"
                    "                 [--move UNITS A SECOND] [--wind 0..1] [--wind-angle DEGREES] [--most BIRTHS]\n"
                    "                 [--event gap|menu|back|load|reset|stop:AT:SECONDS]\n"
                    "--samples is how often a second to look; --rate must be a multiple of it.\n");
        return 2;
    }
    return Run(argv[1], argv[2], o);
}
