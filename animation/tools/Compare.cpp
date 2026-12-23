// animation_compare FOLDER...: holds the part against measurements of the present program. For each NAME.keys.jsonl in
// a folder it works out every moment of NAME.values.csv, and says how far off it is and how often beyond the limits of
// chapter 4 of BEHAVIOUR.md.
#include "Json.h"
#include "Measured.h"
#include "septim/animation/Animation.h"
#include "septim/animation/Clock.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace septim::animation;

namespace
{
constexpr double DEGREES = 57.29577951308232;

struct Differences
{
    std::vector<float> all;
    double largest = 0;
    double limit = 0; // The least strict one, as it is not the same for every track.
    std::size_t beyond = 0;
    std::string where;

    void Add(double off, double most, const std::string& at)
    {
        all.push_back(static_cast<float>(off));
        limit = std::max(limit, most);
        if (!(off <= most))
            ++beyond;
        if (off > largest || std::isnan(off))
        {
            largest = off;
            where = at;
        }
    }
};
using Table = std::map<std::string, Differences>;

struct Known
{
    Animation animation;
    std::string track;
    std::string placeKind, turnKind, sizeKind, valueKind;
    double sizeLimit = 0, valueLimit = 0, turnLimit = 0;
    std::optional<Controller> controller; // For what runs by itself.
};

std::string KindOf(const json::Value& line, const char* name)
{
    const json::Value* channel = line.Find(name);
    return channel ? channel->Find("kind")->text : "constant";
}

// A ten-thousandth of the range of the track. One that hardly changes gets the same share of its size: a float cannot
// be asked for more.
double LimitOf(const json::Value& line, const char* name)
{
    const json::Value* channel = line.Find(name);
    const json::Value* fixed = line.Find("constant");
    double least = 0, most = 0, largest = fixed && fixed->list.empty() ? std::fabs(fixed->number) : 1;
    if (channel && channel->Find("keys") && channel->Find("keys")->list[0].list.size() < 7)
    {
        least = 1e30;
        most = -1e30;
        for (const json::Value& key : channel->Find("keys")->list)
        {
            least = std::min(least, key.list[1].number);
            most = std::max(most, key.list[1].number);
        }
        largest = std::max(std::fabs(least), std::fabs(most));
    }
    else if (channel && channel->Find("half range"))
    {
        most = 2 * channel->Find("half range")->number;
        largest = std::max(most, std::fabs(channel->Find("offset")->number));
    }
    return 0.0001 * (most - least > 0.001 * largest ? most - least : std::max(largest, 1e-6));
}

// The largest angle between two keys that follow each other.
double LargestStep(const json::Value& keys)
{
    double most = 0;
    for (std::size_t i = 1; i < keys.list.size(); ++i)
    {
        double dot = 0;
        for (std::size_t part = 1; part <= 4; ++part)
            dot += keys.list[i].list[part].number * keys.list[i - 1].list[part].number;
        most = std::max(most, 2 * std::acos(std::min(1.0, std::fabs(dot))) * DEGREES);
    }
    return most;
}

// Which file, which sequence or controller, and which of its tracks.
std::string NameOf(const std::string& file, const std::string& sequence, const std::string& track)
{
    return file + "," + sequence + "," + track;
}

bool ReadKeys(const std::filesystem::path& path, std::map<std::string, Known>& tracks)
{
    std::ifstream in(path);
    std::size_t number = 0;
    for (std::string text; std::getline(in, text);)
    {
        ++number;
        json::Value line;
        if (text.empty())
            continue;
        if (!json::Reader(text).Read(line))
        {
            std::printf("%s line %zu: not JSON\n", path.string().c_str(), number);
            return false;
        }
        AnimationData data;
        data.tracks.push_back({measured::ReadTrack(line), {}, 0});
        std::string error;
        std::optional<Animation> made = Animation::Make(data, error);
        if (!made)
        {
            std::printf("%s line %zu: %s\n", path.string().c_str(), number, error.c_str());
            return false;
        }
        Known known;
        known.animation = std::move(*made);
        known.track = line.Find("track")->text;
        known.placeKind = KindOf(line, "place");
        known.sizeKind = KindOf(line, "size");
        known.valueKind = KindOf(line, "value");
        known.turnKind = KindOf(line, "turn");
        for (const char* angle : {"turn-x", "turn-y", "turn-z"})
            if (line.Find(angle))
                known.turnKind = "angles";
        known.sizeLimit = LimitOf(line, "size");
        known.valueLimit = LimitOf(line, "value");
        known.turnLimit = 0.05;
        if (known.turnKind == "tcb" || known.turnKind == "linear")
        {
            // The present program does not go at fully even speed, and less so the further two keys lie apart. A bent
            // way is made of three straight ones, so there it adds up.
            const bool bent = known.turnKind == "tcb";
            const double step = LargestStep(*line.Find("turn")->Find("keys"));
            known.turnLimit = step > 150 ? 2.5 : step > 120 ? 0.84 : step > 90 ? 0.14 : 0.04;
            if (bent)
                known.turnLimit = step > 90 ? 7.5 : 1;
        }
        if (line.Find("controller"))
        {
            Controller controller;
            controller.begin = line.Find("begin time")->Float();
            controller.end = line.Find("end time")->Float();
            controller.speed = line.Find("frequency")->Float();
            controller.phase = line.Find("phase")->Float();
            controller.atEnd = line.Find("cycle")->text == "loop" ? AtEnd::StartAgain : AtEnd::Stay;
            known.controller = controller;
        }
        const json::Value* sequence = line.Find("sequence");
        const std::string which =
            sequence ? std::to_string(static_cast<int>(sequence->number)) : line.Find("controller")->text;
        tracks[NameOf(line.Find("file")->text, which, std::to_string(static_cast<int>(line.Find("index")->number)))] =
            std::move(known);
    }
    return true;
}

std::vector<std::string> Fields(const std::string& line)
{
    std::vector<std::string> fields(1);
    for (const char c : line)
    {
        if (c == ',')
            fields.emplace_back();
        else if (c != '\r')
            fields.back() += c;
    }
    return fields;
}

double AngleBetween(const Turn& a, const std::array<double, 4>& q)
{
    const std::array<double, 4> p{a.w, a.x, a.y, a.z};
    double length = 0, dot = 0, apart = 0;
    for (std::size_t i = 0; i < 4; ++i)
    {
        length += q[i] * q[i];
        dot += p[i] * q[i];
    }
    const double scale = (dot < 0 ? -1 : 1) / std::sqrt(length);
    for (std::size_t i = 0; i < 4; ++i)
        apart += (p[i] - q[i] * scale) * (p[i] - q[i] * scale);
    return 4 * std::asin(std::min(1.0, std::sqrt(apart) / 2)) * DEGREES;
}

double Apart(const Vec3& a, const double* b)
{
    return std::sqrt((a.x - b[0]) * (a.x - b[0]) + (a.y - b[1]) * (a.y - b[1]) + (a.z - b[2]) * (a.z - b[2]));
}

bool CompareRow(const std::map<std::string, Known>& tracks, const std::vector<std::string>& field, Table& table)
{
    const auto found = tracks.find(NameOf(field[0], field[1], field[2]));
    if (found == tracks.end())
        return false;
    const Known& known = found->second;
    const double time = std::strtof(field[5].c_str(), nullptr);
    std::array<double, 8> want{};
    std::array<bool, 8> has{};
    for (std::size_t i = 0; i < 8 && 6 + i < field.size(); ++i)
    {
        has[i] = !field[6 + i].empty();
        want[i] = has[i] ? std::strtod(field[6 + i].c_str(), nullptr) : 0;
    }
    const std::string file = field[0].substr(field[0].find_last_of('\\') + 1);
    const std::string at = file + " " + field[1] + " " + field[3] + " at " + field[5];
    if (known.controller)
        table["time of a controller"].Add(
            std::fabs(TimeOf(*known.controller, std::strtof(field[4].c_str(), nullptr)) - time), 0.00002, at);
    const auto said = [&](bool ours, bool theirs) { table["what is said"].Add(ours == theirs ? 0 : 1, 0, at); };

    if (known.track.find("Path") != std::string::npos || known.track.find("Transform") != std::string::npos)
    {
        const bool path = known.track.find("Path") != std::string::npos;
        const Pose pose = known.animation.PoseAt(0, time);
        said(pose.hasPlace, has[0]);
        said(pose.hasTurn, has[3]);
        said(pose.hasSize, has[7]);
        if (has[0] && pose.hasPlace)
            table["place " + (path ? "along a curve" : known.placeKind)].Add(Apart(pose.place, want.data()),
                                                                             path ? 0.5 : 0.001, at);
        if (has[3] && pose.hasTurn)
            table["turn " + (path ? "along a curve" : known.turnKind)].Add(
                AngleBetween(pose.turn, {want[3], want[4], want[5], want[6]}), path ? 360 : known.turnLimit, at);
        if (has[7] && pose.hasSize)
            table["size " + known.sizeKind].Add(std::fabs(pose.size - want[7]), known.sizeLimit, at);
    }
    else if (known.track.find("Point3") != std::string::npos)
    {
        const std::optional<Vec3> got = known.animation.PointAt(0, time);
        said(got.has_value(), has[0]);
        if (got && has[0])
            table["point " + known.valueKind].Add(Apart(*got, want.data()), known.valueLimit, at);
    }
    else if (known.track.find("Bool") != std::string::npos)
    {
        const std::optional<bool> got = known.animation.YesNoAt(0, time);
        said(got.has_value(), has[0]);
        if (got && has[0])
            table["yes or no"].Add(*got == (want[0] != 0) ? 0 : 1, 0, at);
    }
    else
    {
        const std::optional<float> got = known.animation.NumberAt(0, time);
        said(got.has_value(), has[0]);
        if (got && has[0])
            table["number " + known.valueKind].Add(std::fabs(*got - want[0]), known.valueLimit, at);
    }
    return true;
}

// Gives how many differences are beyond their limit.
std::size_t Print(Table& table)
{
    std::size_t beyond = 0, values = 0;
    std::printf("%-24s %9s %10s %10s %8s %7s  %s\n", "", "moments", "middle", "largest", "limit", "beyond",
                "the largest is in");
    for (auto& [name, differences] : table)
    {
        std::vector<float>& all = differences.all;
        const auto middle = all.begin() + static_cast<std::ptrdiff_t>(all.size() / 2);
        std::nth_element(all.begin(), middle, all.end());
        std::printf("%-24s %9zu %10.3g %10.3g %8.2g %7zu  %s\n", name.c_str(), all.size(), static_cast<double>(*middle),
                    differences.largest, differences.limit, differences.beyond, differences.where.c_str());
        beyond += differences.beyond;
        values += name == "what is said" ? 0 : all.size();
    }
    std::printf("%zu values compared\n", values);
    return beyond;
}

int Run(int count, char** arguments)
{
    std::size_t beyond = 0, files = 0, unknown = 0;
    Table table;
    for (int i = 1; i < count; ++i)
        for (const auto& entry : std::filesystem::directory_iterator(arguments[i]))
        {
            const std::string name = entry.path().filename().string();
            const std::size_t end = name.rfind(".keys.jsonl");
            const std::filesystem::path values = entry.path().parent_path() / (name.substr(0, end) + ".values.csv");
            if (end == std::string::npos || !std::filesystem::exists(values))
                continue;
            std::map<std::string, Known> tracks;
            if (!ReadKeys(entry.path(), tracks))
                return 1;
            ++files;
            std::ifstream in(values);
            std::string line;
            std::getline(in, line); // The names of the columns.
            while (std::getline(in, line))
            {
                const std::vector<std::string> field = Fields(line);
                if (field.size() > 6 && !CompareRow(tracks, field, table))
                    ++unknown;
            }
        }
    beyond = Print(table);
    std::printf("%zu files, %zu beyond a limit, %zu rows without keys\n", files, beyond, unknown);
    return files > 0 && beyond == 0 && unknown == 0 ? 0 : 1;
}
} // namespace

int main(int count, char** arguments)
{
    if (count < 2)
    {
        std::puts("animation_compare FOLDER...");
        return 1;
    }
    try
    {
        return Run(count, arguments);
    }
    catch (const std::exception& e)
    {
        std::printf("%s\n", e.what());
        return 1;
    }
}
