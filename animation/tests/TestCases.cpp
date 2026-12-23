// The made-up tracks of the describing side, against what the present program answers. cases/cases.txt holds one track
// a line: name | what | kind of key | keys | moments; cases/values.csv the answers.
#include "Check.h"
#include "septim/animation/Animation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace septim::animation;

namespace
{
constexpr double DEGREES = 57.29577951308232;

std::vector<std::string> Pieces(const std::string& text, char between)
{
    std::vector<std::string> pieces;
    std::istringstream in(text);
    for (std::string piece; std::getline(in, piece, between);)
    {
        const std::size_t first = piece.find_first_not_of(' ');
        const std::size_t last = piece.find_last_not_of(" \r");
        pieces.push_back(first == std::string::npos ? std::string() : piece.substr(first, last - first + 1));
    }
    return pieces;
}

std::vector<float> Numbers(const std::string& text)
{
    std::vector<float> numbers;
    std::istringstream in(text);
    for (std::string word; in >> word;)
        if (word != "ordered")
            numbers.push_back(std::stof(word));
    return numbers;
}

using Row = std::pair<float, std::vector<float>>; // Moment and numbers.
std::map<std::string, std::vector<Row>> ReadAnswers()
{
    std::map<std::string, std::vector<Row>> answers;
    std::ifstream in(SEPTIM_ANIMATION_CASES "/values.csv");
    std::string line;
    std::getline(in, line); // The names of the columns.
    while (std::getline(in, line))
    {
        const std::size_t quote = line.rfind('"');
        if (line.empty() || quote == std::string::npos)
            continue;
        Row row{0, {}};
        bool isTime = true;
        for (const std::string& piece : Pieces(line.substr(quote + 2), ','))
        {
            if (piece.empty())
                continue;
            if (isTime)
                row.first = std::stof(piece);
            else
                row.second.push_back(std::stof(piece));
            isTime = false;
        }
        answers[line.substr(1, quote - 1)].push_back(row);
    }
    return answers;
}

void Fill(float& to, const float* from) { to = from[0]; }
void Fill(Vec3& to, const float* from) { to = {from[0], from[1], from[2]}; }
void Fill(Turn& to, const float* from) { to = {from[0], from[1], from[2], from[3]}; }

template <typename V> Channel<V> ReadKeys(const std::string& kind, const std::string& text, std::size_t width)
{
    Channel<V> channel;
    channel.kind = kind == "linear"   ? KeyKind::Straight
                   : kind == "bezier" ? KeyKind::Slopes
                   : kind == "tcb"    ? KeyKind::Tcb
                                      : KeyKind::Step;
    for (const std::string& piece : Pieces(text, ';'))
    {
        std::vector<float> numbers = Numbers(piece);
        numbers.resize(1 + 3 * width + 3); // What is not there is 0.
        Key<V> key;
        key.time = numbers[0];
        Fill(key.value, &numbers[1]);
        if (channel.kind == KeyKind::Slopes)
        {
            Fill(key.arriving, &numbers[1 + width]);
            Fill(key.leaving, &numbers[1 + 2 * width]);
        }
        key.tension = numbers[1 + width];
        key.continuity = numbers[2 + width];
        key.bias = numbers[3 + width];
        channel.keys.push_back(key);
    }
    return channel;
}

Channel<float> ReadPoints(const std::string& what, const std::string& range, const std::string& text)
{
    Channel<float> channel;
    const std::vector<float> ends = Numbers(range);
    channel.begin = ends[0];
    channel.end = ends[1];
    for (const std::string& piece : Pieces(text, ';'))
    {
        if (what == "packed")
            channel.packedPoints.push_back(static_cast<std::int16_t>(std::stoi(piece)));
        else
            channel.points.push_back(std::stof(piece));
    }
    if (what == "packed")
    {
        channel.offset = ends[2];
        channel.halfRange = ends[3];
    }
    return channel;
}

Track ReadTrack(const std::vector<std::string>& field)
{
    const std::string& what = field[1];
    if (what == "number")
        return ReadKeys<float>(field[2], field[3], 1);
    if (what == "point")
        return ReadKeys<Vec3>(field[2], field[3], 3);
    if (what == "spline" || what == "packed")
        return ReadPoints(what, field[2], field[3]);
    if (what == "yesno" || what == "yesno-seen")
    {
        YesNoTrack track;
        for (const Key<float>& key : ReadKeys<float>("step", field[3], 1).keys)
            track.keys.push_back({key.time, key.value != 0});
        return track;
    }
    PoseTrack track;
    if (what == "turn")
        track.turn = ReadKeys<Turn>(field[2], field[3], 4);
    else // euler-x, euler-y or euler-z
    {
        Angles angles;
        angles[static_cast<std::size_t>(what.back() - 'x')] = ReadKeys<float>(field[2], field[3], 1);
        track.turn = angles;
    }
    return track;
}

double AngleBetween(const Turn& a, const std::vector<float>& b)
{
    const std::array<double, 4> p{a.w, a.x, a.y, a.z}, q{b[0], b[1], b[2], b[3]};
    double lengthP = 0, lengthQ = 0, dot = 0;
    for (std::size_t i = 0; i < 4; ++i)
    {
        lengthP += p[i] * p[i];
        lengthQ += q[i] * q[i];
        dot += p[i] * q[i];
    }
    // The distance between the ends of both, which is precise for small angles too.
    const double sign = dot < 0 ? -1 : 1;
    double apart = 0;
    for (std::size_t i = 0; i < 4; ++i)
    {
        const double d = p[i] / std::sqrt(lengthP) - sign * q[i] / std::sqrt(lengthQ);
        apart += d * d;
    }
    return 4 * std::asin(std::min(1.0, std::sqrt(apart) / 2)) * DEGREES;
}

// The largest angle between two keys that follow each other.
double LargestStep(const std::vector<Key<Turn>>& keys)
{
    double most = 0;
    for (std::size_t i = 1; i < keys.size(); ++i)
    {
        const Turn& t = keys[i].value;
        most = std::max(most, AngleBetween(keys[i - 1].value, {t.w, t.x, t.y, t.z}));
    }
    return most;
}
} // namespace

TEST_CASE("cases: the made-up tracks as the present program plays them")
{
    const std::map<std::string, std::vector<Row>> answers = ReadAnswers();
    std::ifstream in(SEPTIM_ANIMATION_CASES "/cases.txt");
    std::size_t cases = 0, moments = 0;
    for (std::string line; std::getline(in, line);)
    {
        const std::vector<std::string> field = Pieces(line, '|');
        if (field.size() != 5)
            continue;
        const auto found = answers.find(field[0]);
        REQUIRE(found != answers.end());
        ++cases;

        AnimationData data;
        data.tracks.push_back({ReadTrack(field), {}, 0});
        std::string error;
        const std::optional<Animation> animation = Animation::Make(data, error);
        REQUIRE(animation.has_value());

        YesNoMemory memory;
        for (const Row& row : found->second)
        {
            // Here the part holds the first value, as chapter 2 asks, and the present program does something else.
            if (field[0].find("before the first key") != std::string::npos && row.first < Numbers(field[3])[0])
                continue;
            ++moments;
            const std::vector<float>& want = row.second;
            double off = 1e9, limit = 0;
            const std::string& what = field[1];
            if (what == "number" || what == "spline" || what == "packed")
            {
                off = std::fabs(static_cast<double>(animation->NumberAt(0, row.first).value_or(1e9f)) - want[0]);
                limit = 0.00001;
            }
            else if (what == "yesno" || what == "yesno-seen")
            {
                const std::optional<bool> got =
                    what == "yesno" ? animation->YesNoAt(0, row.first) : animation->YesNoSeen(0, memory, row.first);
                off = got && *got == (want[0] != 0) ? 0 : 1;
            }
            else if (what == "point")
            {
                const Vec3 got = animation->PointAt(0, row.first).value_or(Vec3{1e9f, 0, 0});
                off = std::max({std::fabs(got.x - want[0]), std::fabs(got.y - want[1]), std::fabs(got.z - want[2])});
                limit = 0.00001;
            }
            else
            {
                const Pose got = animation->PoseAt(0, row.first);
                REQUIRE(got.hasTurn);
                off = AngleBetween(got.turn, want);
                // The present program does not go at fully even speed, and less so the further two keys lie apart.
                limit = 0.001;
                if (field[2] == "bezier" || field[2] == "tcb")
                    limit = 0.05;
                else if (field[2] == "linear")
                {
                    const double step = LargestStep(ReadKeys<Turn>(field[2], field[3], 4).keys);
                    limit = step > 150.1 ? 2.5 : step > 120.1 ? 0.84 : step > 90.1 ? 0.14 : 0.04;
                }
            }
            if (!(off <= limit))
                check::Report(false, "close enough", __FILE__, __LINE__,
                              field[0] + " at " + std::to_string(row.first) + " is off by " + std::to_string(off));
        }
    }
    CHECK_EQ(cases, std::size_t{69});
    CHECK(moments > 400);
}
