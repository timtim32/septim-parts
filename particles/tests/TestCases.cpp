// Holds the part against measured/cases.json: small effects, made up by the describing side, with what the present
// particles do in them. There is almost nothing by chance in those, so this is no judgement of how good the part is,
// but it shows at once when a rule goes wrong.
#include "Check.h"
#include "Measure.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace measure;

namespace
{
// A difference that nobody would see, as part of the largest value there is in the case.
constexpr double SEEN = 0.055;

struct Compared
{
    const char* name;
    int quantity;
    int group; // 0 number, 1 cover, 2 place, 3 speed, 4 size, 5 colour, 6 life.
};
const Compared QUANTITIES[] = {{"count", COUNT, 0},
                               {"cover", COVER, 1},
                               {"x", X, 2},
                               {"y", Y, 2},
                               {"z", Z, 2},
                               {"vx", VX, 3},
                               {"vy", VY, 3},
                               {"vz", VZ, 3},
                               {"size", SIZE, 4},
                               {"a", A, 5},
                               {"x_sd", WITHOUT_SPREAD, 2},
                               {"y_sd", WITHOUT_SPREAD + 1, 2},
                               {"z_sd", WITHOUT_SPREAD + 2, 2},
                               {"speed_sd", WITHOUT_SPREAD + 3, 3},
                               {"size_sd", WITHOUT_SPREAD + 4, 4},
                               {"life_sd", WITHOUT_SPREAD + 7, 6}};

std::string Wrong(const json::Value& c)
{
    effect_file::EffectOfFile effect;
    std::string error;
    if (!effect_file::Read(c["effect"], effect, error))
        return error;
    Options o;
    const json::Value& setup = c["setup"];
    const auto number = [&](const char* name, double usual)
    { return setup[name].kind == json::Value::Kind::Nothing ? usual : setup[name].number; };
    o.rate = static_cast<int>(number("rate", 60));
    o.runs = static_cast<int>(number("runs", 50));
    o.seconds = number("seconds", 4);
    o.phase = number("phase", 0);
    o.scale = number("scale", 1);
    o.tilt = number("tilt", 0);
    o.wind = number("wind", 0);
    if (!setup["move"].list.empty())
        o.move = setup["move"].list[0].number;
    for (const json::Value& e : setup["events"].list)
        o.events.push_back({e["kind"].text, e["at"].number, e["seconds"].number});
    o.most = 900; // At most 15 in a step of 1/60 s, as the present program.
    Measured result;
    if (!Measure(effect, o, result, error))
        return error;

    double largest[7] = {0, 0, 1, 1, 0, 1, 1};
    for (const Compared& q : QUANTITIES)
        for (const json::Value& v : c["means"][q.name].list)
            largest[q.group] = std::max(largest[q.group], std::fabs(v.number));
    std::string wrong;
    std::size_t n = 0;
    for (std::size_t m = 0; m < result.moments.size(); ++m)
    {
        if (result.moments[m].after)
            continue;
        for (const Compared& q : QUANTITIES)
        {
            const Mean& mean = result.systems[0][m * ALL + static_cast<std::size_t>(q.quantity)];
            const std::vector<json::Value>& old = c["means"][q.name].list;
            if (n >= old.size())
                return "other moments";
            if (old[n].kind == json::Value::Kind::Nothing && mean.n == 0)
                continue;
            // One particle more or less may be there, because the old ones end up to a step early.
            const double one = c["means"]["count"].list[n].number > 0 ? 1.01 / c["means"]["count"].list[n].number : 1;
            const double most = largest[q.group] * (q.group == 0 ? std::max(SEEN, 1.01 / largest[0]) : SEEN + one / 2) +
                                (mean.n > 1 ? 6 * mean.Spread() / std::sqrt(mean.n) : 0); // And what chance may do.
            if ((old[n].kind == json::Value::Kind::Nothing) != (mean.n == 0) ||
                !(std::fabs(old[n].number - mean.mean) <= most))
                wrong += std::string(wrong.empty() ? "" : ", ") + q.name + " " + std::to_string(old[n].number) +
                         " -> " + std::to_string(mean.mean) + " at " + std::to_string(result.moments[m].t);
        }
        ++n;
    }
    return wrong;
}
} // namespace

TEST_CASE("cases: every rule does what was measured")
{
    std::ifstream file(SEPTIM_PARTICLE_CASES, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    json::Value all;
    REQUIRE(json::Reader::Read(text, all));
    CHECK(all["cases"].list.size() > 40);
    for (const json::Value& c : all["cases"].list)
    {
        const std::string wrong = Wrong(c);
        check::Report(wrong.empty(), c["name"].text.c_str(), __FILE__, __LINE__, wrong.substr(0, 300));
    }
}
