// animation_plays FOLDER: plays the recorded plays of several animations again, and says how far the part is off. It
// also plays each of them at other numbers of steps a second and compares those with one another.
#include "Json.h"
#include "Measured.h"
#include "septim/animation/Player.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace septim::animation;

namespace
{
constexpr double DEGREES = 57.29577951308232;
constexpr double FRAME = 60; // Steps a second of the recordings, unless a command says otherwise.

using Matrix = std::array<double, 9>;

struct Bone
{
    std::array<double, 3> place{};
    Matrix turn{};
    double size = 1;
};

Matrix ToMatrix(const Turn& t)
{
    const double w = t.w, x = t.x, y = t.y, z = t.z;
    return {1 - 2 * (y * y + z * z), 2 * (x * y - w * z),     2 * (x * z + w * y),
            2 * (x * y + w * z),     1 - 2 * (x * x + z * z), 2 * (y * z - w * x),
            2 * (x * z - w * y),     2 * (y * z + w * x),     1 - 2 * (x * x + y * y)};
}
double Angle(const Matrix& a, const Matrix& b)
{
    double apart = 0;
    for (std::size_t i = 0; i < 9; ++i)
        apart += (a[i] - b[i]) * (a[i] - b[i]);
    return 2 * std::asin(std::min(1.0, std::sqrt(apart / 8))) * DEGREES;
}

std::vector<std::string> Pieces(const std::string& text, char between)
{
    std::vector<std::string> pieces(1);
    for (const char c : text)
    {
        if (c == between)
            pieces.emplace_back();
        else if (c != '\r')
            pieces.back() += c;
    }
    return pieces;
}

std::vector<json::Value> ReadLines(const std::string& path)
{
    std::vector<json::Value> lines;
    std::ifstream in(path);
    for (std::string line; std::getline(in, line);)
        if (json::Value value; json::Reader(line).Read(value))
            lines.push_back(std::move(value));
    return lines;
}

struct RecordedState
{
    double time = 0;
    std::string state;
    double own = 0;
};

// One file of what the present program did.
struct Recording
{
    std::vector<std::pair<double, std::array<double, 3>>> root; // After each step.
    std::map<std::string, std::map<std::string, Bone>> bones;   // By moment and by name.
    std::vector<RecordedState> states;
};
Recording ReadRecording(const std::string& path)
{
    Recording recording;
    std::ifstream in(path);
    std::string line;
    std::getline(in, line); // The names of the columns.
    while (std::getline(in, line))
    {
        const std::vector<std::string> field = Pieces(line, ',');
        const auto number = [&](std::size_t i) { return std::strtod(field[i].c_str(), nullptr); };
        if (field[0] == "#root" && field.size() >= 5)
            recording.root.push_back({number(1), {number(2), number(3), number(4)}});
        else if (field[0] == "#state" && field.size() >= 5)
            recording.states.push_back({number(1), field[3], number(4)});
        else if (field.size() >= 15)
        {
            Bone bone;
            for (std::size_t i = 0; i < 3; ++i)
                bone.place[i] = number(2 + i);
            for (std::size_t i = 0; i < 9; ++i)
                bone.turn[i] = number(5 + i);
            bone.size = number(14);
            recording.bones[field[0]][field[1]] = bone;
        }
    }
    return recording;
}

Turn ToTurn(const Matrix& m)
{
    // Good enough for the few turns of a skeleton at rest that no animation touches.
    const std::array<double, 4> square{1 + m[0] + m[4] + m[8], 1 + m[0] - m[4] - m[8], 1 - m[0] + m[4] - m[8],
                                       1 - m[0] - m[4] + m[8]};
    const std::size_t most = static_cast<std::size_t>(std::max_element(square.begin(), square.end()) - square.begin());
    std::array<double, 4> q{};
    const double s = 1 / (2 * std::sqrt(square[most]));
    const double wx = m[7] - m[5], wy = m[2] - m[6], wz = m[3] - m[1];
    const double xy = m[1] + m[3], xz = m[2] + m[6], yz = m[5] + m[7];
    if (most == 0)
        q = {square[0], wx, wy, wz};
    else if (most == 1)
        q = {wx, square[1], xy, xz};
    else if (most == 2)
        q = {wy, xy, square[2], yz};
    else
        q = {wz, xz, yz, square[3]};
    return {static_cast<float>(q[0] * s), static_cast<float>(q[1] * s), static_cast<float>(q[2] * s),
            static_cast<float>(q[3] * s)};
}

const char* NameOf(State state)
{
    switch (state)
    {
    case State::Off:
        return "off";
    case State::On:
        return "on";
    case State::FadingIn:
        return "ease-in";
    case State::FadingOut:
        return "ease-out";
    case State::ChangingTo:
        return "blend-to";
    case State::ChangingFrom:
        return "blend-from";
    }
    return "";
}

struct Skeleton
{
    Layout layout;
    std::vector<Bone> rest;
    std::size_t root = 0;
};

// What a play came to at the end of each `run`, to compare two of them.
struct Moment
{
    std::string name; // As the command has it.
    std::vector<Bone> bones;
    std::array<double, 3> root{};
    std::vector<std::string> keys; // Passed since the moment before, with who passed them.
};
struct Result
{
    std::vector<Moment> moments;
    std::vector<RecordedState> states; // At each command `state`, for all animations in a row.
    std::vector<std::array<double, 3>> root;      // After each step.
    std::vector<std::array<double, 3>> presently; // The same by the rules of the present program.
};

// Works out the root as the present program does, from what the Player says of itself: the shares at the end of each
// step, and the two flaws of chapter 7. One that had no share at the step before has no way yet either. That shows
// whether everything else about the root is the same.
class PresentRoot
{
public:
    void Step(const Player& player, const std::vector<std::shared_ptr<const Animation>>& animations, std::size_t bone)
    {
        std::map<Id, Before> now;
        std::array<double, 3> way{};
        double shares = 0;
        for (Id id = 0; id < animations.size(); ++id)
        {
            const double share = player.ShareOf(id, bone);
            const std::optional<Playing> playing = player.Get(id);
            const std::optional<std::size_t> track = animations[id]->RootTrack();
            if (!playing || playing->state == State::Off || !playing->time || !track)
                continue;
            const Animation& a = *animations[id];
            const Vec3 place = a.PoseAt(*track, *playing->time).place;
            now[id] = {*playing->time, place, share > 0};
            const auto before = m_before.find(id);
            Vec3 from = before == m_before.end() ? Vec3{} : before->second.counted ? before->second.place : place;
            if (before != m_before.end() && before->second.counted && *playing->time < before->second.time)
            {
                const Vec3 round = a.RootWay();
                from = {from.x - round.x, from.y - round.y, from.z - round.z};
            }
            way[0] += (static_cast<double>(place.x) - from.x) * share;
            way[1] += (static_cast<double>(place.y) - from.y) * share;
            way[2] += (static_cast<double>(place.z) - from.z) * share;
            shares += share;
        }
        bool same = now.size() == m_before.size();
        for (const auto& [id, unused] : now)
            same = same && m_before.count(id) == 1;
        if ((same && !now.empty()) || (m_isFirst && now.size() > 1))
            for (std::size_t i = 0; i < 3 && shares > 0; ++i)
                m_total[i] += way[i] / shares;
        m_isFirst = false;
        m_before = std::move(now);
    }
    const std::array<double, 3>& Total() const { return m_total; }

private:
    struct Before
    {
        double time = 0;
        Vec3 place;
        bool counted = false;
    };
    std::map<Id, Before> m_before;
    std::array<double, 3> m_total{};
    bool m_isFirst = true;
};

// `rate` 0 plays as recorded. Otherwise with so many steps a second, and with a step at the moment of each command, so
// that everything starts at the same moment at every rate.
Result PlayOnce(const json::Value& play, const std::map<std::string, std::shared_ptr<const Animation>>& known,
                const Skeleton& skeleton, double rate)
{
    Result result;
    Player player;
    std::vector<std::shared_ptr<const Animation>> animations;
    for (const json::Value& name : play.Find("animations")->list)
    {
        animations.push_back(known.at(name.text));
        player.Add(Bind(animations.back(), skeleton.layout));
    }
    std::vector<Bone> bones = skeleton.rest;
    std::vector<Pose> poses(bones.size());
    PresentRoot present;
    std::vector<std::string> keys;
    double clock = 0;
    const auto step = [&]
    {
        player.Step(clock);
        player.Poses(poses.data(), poses.size());
        for (std::size_t i = 0; i < bones.size(); ++i)
        {
            if (poses[i].hasPlace)
                bones[i].place = {poses[i].place.x, poses[i].place.y, poses[i].place.z};
            if (poses[i].hasTurn)
                bones[i].turn = ToMatrix(poses[i].turn);
            if (poses[i].hasSize)
                bones[i].size = poses[i].size;
        }
        present.Step(player, animations, skeleton.root);
        for (Id id = 0; id < animations.size(); ++id)
        {
            std::array<std::uint32_t, 64> passed{};
            const std::size_t count = std::min(player.Passed(id, passed.data(), passed.size()), passed.size());
            for (std::size_t i = 0; i < count; ++i)
                keys.push_back(std::to_string(id) + " " + animations[id]->TextKeys()[passed[i]].text);
        }
        result.root.push_back({player.Root().x, player.Root().y, player.Root().z});
        result.presently.push_back(present.Total());
    };

    bool commanded = false;
    for (const json::Value& command : play.Find("commands")->list)
    {
        std::istringstream in(command.text);
        std::string what;
        in >> what;
        std::vector<double> n((std::istream_iterator<double>(in)), std::istream_iterator<double>());
        n.resize(6);
        const auto id = [&n](std::size_t i) { return static_cast<Id>(n[i]); };
        // The present program begins every fading out at 1, also for one that was not fully in yet. The part goes on
        // from where it is. To compare the rest, put it at 1 here too.
        const auto fadeFromOne = [&](Id which)
        {
            Playing playing = player.Get(which).value_or(Playing());
            playing.from = 1;
            return rate > 0 || playing.state != State::FadingOut || player.Set(which, playing);
        };
        const auto settings = [&n](std::size_t length, std::size_t priority, std::size_t weight)
        {
            StartSettings s;
            s.length = n[length];
            s.priority = priority < n.size() ? static_cast<std::uint8_t>(n[priority]) : std::uint8_t{0};
            s.weight = weight < n.size() ? static_cast<float>(n[weight]) : 1.0f;
            return s;
        };
        constexpr std::size_t NONE = 99;
        bool good = true;
        if (what == "on")
        {
            StartSettings s = settings(3, 1, 2);
            s.afresh = n[4] != 0;
            good = player.Start(id(0), s);
        }
        else if (what == "off")
            good = player.Stop(id(0), n[1]) && fadeFromOne(id(0));
        else if (what == "fade")
            good = player.CrossFade(id(0), id(1), settings(2, 3, 4)) && fadeFromOne(id(0));
        else if (what == "morph")
            good = player.MatchedChange(id(0), id(1), settings(2, NONE, NONE));
        else if (what == "frompose")
        {
            std::vector<Pose> now(bones.size());
            for (std::size_t i = 0; i < bones.size(); ++i)
            {
                now[i].place = {static_cast<float>(bones[i].place[0]), static_cast<float>(bones[i].place[1]),
                                static_cast<float>(bones[i].place[2])};
                now[i].turn = ToTurn(bones[i].turn);
                now[i].size = static_cast<float>(bones[i].size);
                now[i].hasPlace = now[i].hasTurn = now[i].hasSize = true;
            }
            good = player.ChangeFromPose(id(0), now.data(), now.size(), settings(1, 2, NONE), n[3]);
        }
        if (!good)
            std::printf("not done: %s\n", command.text.c_str());
        commanded = commanded || (what != "run" && what != "state");

        if (what == "state")
            for (Id i = 0; i < animations.size(); ++i)
            {
                const Playing playing = player.Get(i).value_or(Playing());
                result.states.push_back({clock, NameOf(playing.state), playing.time.value_or(0)});
            }
        if (what == "run")
        {
            const double perSecond = rate > 0 ? rate : n[1] > 0 ? n[1] : FRAME;
            const double from = clock;
            if (rate > 0 && commanded)
                step();
            const int steps = static_cast<int>(std::ceil((n[0] - from) * perSecond - 0.001));
            for (int i = 1; i <= steps; ++i)
            {
                clock = i == steps ? n[0] : from + i / perSecond;
                step();
            }
            commanded = false;
            std::istringstream again(command.text);
            Moment moment;
            again >> moment.name >> moment.name;
            moment.bones = bones;
            moment.root = result.root.empty() ? std::array<double, 3>{} : result.root.back();
            moment.keys = std::move(keys);
            keys.clear();
            result.moments.push_back(std::move(moment));
        }
    }
    return result;
}

double Apart(const std::array<double, 3>& a, const std::array<double, 3>& b)
{
    return std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
}

// The largest differences, and whether everything is within the limits of chapter 4.
struct Off
{
    double place = 0, turn = 0, size = 0, root = 0;
    std::string where;

    void Add(const Bone& a, const Bone& b, const std::string& at)
    {
        place = std::max(place, Apart(a.place, b.place));
        size = std::max(size, std::fabs(a.size - b.size));
        const double angle = Angle(a.turn, b.turn);
        if (angle >= turn)
        {
            turn = angle;
            where = at;
        }
    }
    bool Within() const { return place <= 0.001 && turn <= 0.05 && size <= 0.0001 && root <= 0.0005; }
};

int Run(const std::string& folder)
{
    std::map<std::string, std::vector<json::Value>> keys;
    for (json::Value& line : ReadLines(folder + "/keys.jsonl"))
        keys[line.Find("file")->text].push_back(std::move(line));
    std::map<std::string, std::shared_ptr<const Animation>> known;
    for (const json::Value& file : ReadLines(folder + "/animations.jsonl"))
    {
        const std::string name = file.Find("file")->text;
        std::string error;
        std::optional<Animation> made =
            Animation::Make(measured::ReadSequence(file.Find("sequences")->list.at(0), keys[name]), error);
        if (!made)
        {
            std::printf("%s: %s\n", name.c_str(), error.c_str());
            return 1;
        }
        // The plays leave out the first folder.
        known[name.substr(name.find('\\') + 1)] = std::make_shared<const Animation>(std::move(*made));
    }

    Skeleton skeleton;
    std::ifstream rest(folder + "/rest.csv");
    std::string line;
    std::getline(rest, line);
    const std::map<std::string, Bone> atRest = ReadRecording(folder + "/rest.csv").bones["0"];
    while (std::getline(rest, line))
    {
        const std::string bone = Pieces(line, ',').at(1);
        if (bone == "Bip01")
            skeleton.root = skeleton.layout.bones.size();
        skeleton.layout.bones.push_back(bone);
        skeleton.rest.push_back(atRest.at(bone));
    }

    std::ifstream in(folder + "/plays.json");
    std::stringstream text;
    text << in.rdbuf();
    json::Value plays;
    if (!json::Reader(text.str()).Read(plays))
        return 1;

    bool good = true;
    std::printf("Against the recordings. `root` is with the rules of the present program, `end` how much further the\n"
                "part itself comes.\n%-50s %9s %9s %9s %9s %9s %8s  %s\n",
                "", "place", "degrees", "size", "own time", "root", "end", "largest turn");
    for (const json::Value& play : plays.list)
    {
        const Recording recording = ReadRecording(folder + "/" + play.Find("file")->text);
        const Result result = PlayOnce(play, known, skeleton, 0);
        Off off;
        double own = 0;
        for (const Moment& moment : result.moments)
        {
            const auto found = recording.bones.find(moment.name);
            if (found == recording.bones.end())
            {
                std::printf("no recording at %s\n", moment.name.c_str());
                good = false;
                continue;
            }
            for (std::size_t i = 0; i < skeleton.layout.bones.size(); ++i)
                if (i != skeleton.root)
                    off.Add(moment.bones[i], found->second.at(skeleton.layout.bones[i]),
                            skeleton.layout.bones[i] + " at " + moment.name);
        }
        for (std::size_t i = 0; i < std::max(result.states.size(), recording.states.size()); ++i)
        {
            if (i >= result.states.size() || i >= recording.states.size() ||
                result.states[i].state != recording.states[i].state)
            {
                std::printf("state %zu is not the one recorded\n", i);
                good = false;
            }
            else if (std::fabs(recording.states[i].own) < 1e30)
                own = std::max(own, std::fabs(result.states[i].own - recording.states[i].own));
        }
        if (result.root.size() != recording.root.size())
        {
            std::printf("%zu steps, and %zu recorded\n", result.root.size(), recording.root.size());
            good = false;
        }
        for (std::size_t i = 0; i < std::min(result.root.size(), recording.root.size()); ++i)
            off.root = std::max(off.root, Apart(result.presently[i], recording.root[i].second));
        const double end = result.root.back()[1] - recording.root.back().second[1];
        good = good && off.Within() && own <= 0.00001;
        std::printf("%-50s %9.2g %9.2g %9.2g %9.2g %9.2g %8.3f  %s\n", play.Find("what")->text.c_str(), off.place,
                    off.turn, off.size, own, off.root, end, off.where.c_str());
    }

    std::printf("\nWith so many steps a second against 960.\n%-50s %5s %9s %9s %9s %9s  %s\n", "", "", "place",
                "degrees", "size", "root", "text keys");
    for (const json::Value& play : plays.list)
    {
        const Result fine = PlayOnce(play, known, skeleton, 960);
        for (const double rate : {30.0, 60.0, 144.0})
        {
            const Result result = PlayOnce(play, known, skeleton, rate);
            Off off;
            bool same = true;
            for (std::size_t m = 0; m < fine.moments.size(); ++m)
            {
                for (std::size_t i = 0; i < skeleton.layout.bones.size(); ++i)
                    off.Add(result.moments[m].bones[i], fine.moments[m].bones[i], "");
                off.root = std::max(off.root, Apart(result.moments[m].root, fine.moments[m].root));
                // Two animations can pass their keys in another order when a step holds both.
                std::vector<std::string> a = result.moments[m].keys, b = fine.moments[m].keys;
                std::sort(a.begin(), a.end());
                std::sort(b.begin(), b.end());
                same = same && a == b;
            }
            good = good && same && off.place <= 0.001 && off.turn <= 0.05;
            std::printf("%-50s %5.0f %9.2g %9.2g %9.2g %9.2g  %s\n", play.Find("what")->text.c_str(), rate, off.place,
                        off.turn, off.size, off.root, same ? "the same" : "NOT the same");
        }
    }
    std::puts(good ? "\nAll within the limits." : "\nNOT all within the limits.");
    return good ? 0 : 1;
}
} // namespace

int main(int count, char** arguments)
{
    if (count != 2)
    {
        std::puts("animation_plays FOLDER");
        return 1;
    }
    try
    {
        return Run(arguments[1]);
    }
    catch (const std::exception& e)
    {
        std::printf("%s\n", e.what());
        return 1;
    }
}
