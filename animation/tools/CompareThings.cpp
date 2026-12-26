// animation_things FOLDER: plays the doors and levers of animation-3-seen.csv again, which were recorded in the running
// game, and says how far the part is off.
//
// A play begins in the recording where the own time is 0 again. Where the clock goes back a save was loaded: here that
// is a save made at that clock.
#include "septim/animation/Thing.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using namespace septim::animation;

namespace
{
using Line = std::vector<std::string>;

// The lines below the first one, each in its pieces. Nothing when there is no such file.
std::optional<std::vector<Line>> ReadTable(const std::string& path, std::size_t pieces)
{
    std::ifstream in(path);
    if (!in)
        return std::nullopt;
    std::vector<Line> table;
    std::string text;
    std::getline(in, text);
    while (std::getline(in, text))
    {
        Line line(1);
        bool quoted = false;
        for (const char c : text)
        {
            if (c == '"')
                quoted = !quoted;
            else if (c == ',' && !quoted)
                line.emplace_back();
            else if (c != '\r')
                line.back() += c;
        }
        if (line.size() != pieces)
            throw std::runtime_error(path + ": a line with another number of pieces: " + text);
        table.push_back(std::move(line));
    }
    return table;
}

double Number(const std::string& text) { return std::strtod(text.c_str(), nullptr); }

std::shared_ptr<const Animation> Made(const std::string& name, double length, bool loops)
{
    AnimationData data;
    data.name = name;
    data.end = static_cast<float>(length);
    data.loops = loops;
    // A bone, and a number that is the own time.
    Channel<float> time;
    time.keys.resize(2);
    time.keys[1].time = time.keys[1].value = data.end;
    data.tracks.push_back({time, {"Time", "", "", "", ""}, 0});
    std::string error;
    std::optional<Animation> made = Animation::Make(data, error);
    if (!made)
        throw std::runtime_error(name + ": " + error);
    return std::make_shared<const Animation>(std::move(*made));
}

struct Row3
{
    int picture = 0;
    double clock = 0, own = 0;
    std::string name;
    bool changes = false, off = false;
};

// One door or lever through the whole recording.
bool PlayThing(const std::string& what, const std::vector<Row3>& rows)
{
    std::map<std::string, double> lengths; // Each was recorded to its end, a whole number of pictures of 1/30 s.
    for (const Row3& row : rows)
        lengths[row.name] = std::max(lengths[row.name], std::round(row.own * 30) / 30);
    std::vector<std::shared_ptr<const Animation>> animations;
    for (const auto& [name, length] : lengths)
        animations.push_back(Made(name, length, false));
    const auto named = NamedAnimations::Make(animations, {});

    Thing thing(named);
    std::vector<std::pair<double, SavedThing>> saves;
    double largest = 0;
    int plays = 0, loads = 0, ends = 0, latest = 0;
    int endedAt = 0; // The picture in which it ended here.
    bool good = true;
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        const Row3& row = rows[i];
        const Row3* before = i > 0 ? &rows[i - 1] : nullptr;
        const bool starts =
            row.own == 0 && !row.off && (!before || before->off || before->own > 0 || before->name != row.name);
        if (before && row.clock < before->clock)
        {
            const auto save =
                std::min_element(saves.begin(), saves.end(),
                                 [&](const auto& a, const auto& b)
                                 { return std::fabs(a.first - row.clock) < std::fabs(b.first - row.clock); });
            thing = Thing(named);
            good = thing.Load(save->second, row.clock) && good;
            endedAt = 0;
            ++loads;
        }
        else if (starts)
        {
            PlaySettings settings;
            if (row.changes)
            {
                // 0.1 s or 0.5 s was asked. The clock was written down to 0.0001 s.
                std::size_t end = i;
                while (end < rows.size() && rows[end].changes)
                    ++end;
                settings.length = rows[std::min(end, rows.size() - 1)].clock - row.clock > 0.3 ? 0.4999 : 0.0999;
            }
            good = thing.Play(row.name, settings) && good;
            endedAt = 0;
            ++plays;
        }
        thing.Step(row.clock);
        if (thing.Ended().size() > 0)
        {
            endedAt = row.picture;
            ++ends;
        }
        const Playing now = thing.Get(row.name).value_or(Playing());
        const double off = std::fabs(now.time.value_or(-1) - row.own);
        largest = std::max(largest, off);
        const bool same = off <= 0.0005 && now.standsAt.has_value() == row.changes;
        // The recorded program sees the end one or two pictures later.
        const bool endsWell = row.off ? endedAt > 0 : endedAt == 0 || row.picture - endedAt <= 1;
        if (row.off && endedAt > 0)
            latest = std::max(latest, row.picture - endedAt);
        if (!same || !endsWell)
            std::printf("%s, picture %d: own time %.4f and recorded %.4f%s\n", what.c_str(), row.picture,
                        now.time.value_or(-1), row.own, endsWell ? "" : ", and another end");
        good = good && same && endsWell;
        SavedThing save;
        good = thing.Save(save, row.clock) && good;
        saves.emplace_back(row.clock, std::move(save));
    }
    std::printf("%-12s %5zu pictures, %d plays, %d loads, %d ends: own time within %.5f s, the end up to %d pictures "
                "sooner\n",
                what.c_str(), rows.size(), plays, loads, ends, largest, latest);
    return good;
}

bool CompareThings(const std::vector<Line>& table)
{
    std::map<std::string, std::vector<Row3>> things;
    for (const Line& line : table)
        things[line[0] + " " + line[3]].push_back({std::atoi(line[1].c_str()), Number(line[2]), Number(line[5]),
                                                   line[4], line[6].find("changing") != std::string::npos,
                                                   line[6] == "off"});
    bool good = !things.empty();
    for (const auto& [what, rows] : things)
        good = PlayThing(what, rows) && good;
    return good;
}

} // namespace

int main(int count, char** arguments)
{
    if (count != 2)
    {
        std::puts("animation_things FOLDER");
        return 1;
    }
    try
    {
        const std::string folder = arguments[1];
        const auto things = ReadTable(folder + "/animation-3-seen.csv", 7);
        const bool good = things && CompareThings(*things);
        std::puts(good ? "All within the limits." : "NOT all within the limits.");
        return good ? 0 : 1;
    }
    catch (const std::exception& e)
    {
        std::printf("%s\n", e.what());
        return 1;
    }
}
