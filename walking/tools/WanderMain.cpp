// Lets people wander through scenes, and says what a crowd costs.
//
//   walking_wander FOLDER LIST WALKS [TEXT [KIND]]
//   walking_wander FOLDER LIST =SEED TEXT KIND      only that walk
//   walking_wander FOLDER LIST TIMES TEXT set-down  sets persons down inside things instead, so often in each scene
//
// LIST names routes, one a line: NAME SCENE FPS, as compare.py writes them. The walks begin where the tracks of those
// routes begin. TEXT: only scenes that hold it. KIND: only persons, horses or
// ogres.
#include "Wander.h"
#include "septim/jolt/Start.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>

using namespace septim::walking;

namespace
{
struct Kind
{
    const char* name;
    Settings settings;
    float highest; // That it jumps.
};

std::vector<Kind> Kinds()
{
    std::vector<Kind> all = {{"person", {}, 164}, {"horse", {}, 94}, {"ogre", {}, 0}};
    Shape& horse = all[1].settings.shape;
    horse.radius = 40;
    horse.ahead = 78;
    horse.feet = 60;
    all[1].settings.leans = true;
    Shape& ogre = all[2].settings.shape;
    ogre.radius = 51;
    ogre.tip = 14;
    ogre.step = 40;
    return all;
}

struct AllGiveWay final : Others
{
    Meets What(const JPH::BodyID& body) const override
    {
        return std::find(people.begin(), people.end(), body) != people.end() ? Meets::GivesWay : Meets::Thing;
    }
    std::vector<JPH::BodyID> people;
};

struct NotHimself final : JPH::BodyFilter
{
    explicit NotHimself(JPH::BodyID his) : body(his) {}
    bool ShouldCollide(const JPH::BodyID& other) const override { return other != body; }
    JPH::BodyID body;
};

// So many people in one place, who walk about and push each other. Milliseconds for each frame.
void Crowd(scene::Scene& place, const std::vector<Vec>& starts, std::size_t count, const char* how)
{
    constexpr float TALL = 130;
    const auto shape = Person::BodyForOthers(20, TALL);
    AllGiveWay known;
    std::vector<Person> people(count);
    std::vector<Vec> pushes(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        // Everybody walks a while alone, so that they do not begin on one spot.
        people[i].SetDown(starts[i % starts.size()]);
        for (int frame = 0; frame < 300; ++frame)
        {
            Ask ask;
            const float turn = static_cast<float>(i) * 2.4f + static_cast<float>(frame / 60);
            ask.speed = {200 * std::sin(turn), 200 * std::cos(turn), 0};
            people[i].Step(place.World(), ask, 1.0f / 60);
        }
        known.people.push_back(place.Add(shape, TALL, people[i].Now().place));
    }
    std::vector<double> times, each(count);
    for (int frame = 0; frame < 1200; ++frame)
    {
        const auto begin = std::chrono::steady_clock::now();
        std::vector<Vec> next(count);
        for (std::size_t i = 0; i < count; ++i)
        {
            World world = place.World();
            world.others = &known;
            const NotHimself filter(known.people[i]);
            world.filter = &filter;
            Ask ask;
            const float turn = static_cast<float>(i) * 1.7f + static_cast<float>(frame / 90) * 2.1f;
            ask.speed = {150 * std::sin(turn), 150 * std::cos(turn), 0};
            ask.push = pushes[i];
            const auto started = std::chrono::steady_clock::now();
            const Outcome& now = people[i].Step(world, ask, 1.0f / 60);
            each[i] += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - started).count();
            place.Move(known.people[i], TALL, now.place);
            for (std::size_t j = 0; j < count; ++j)
                if (now.pushes == known.people[j])
                {
                    next[j].x += now.push.x;
                    next[j].y += now.push.y;
                }
        }
        pushes = next;
        times.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count());
    }
    const std::size_t dear = static_cast<std::size_t>(std::max_element(each.begin(), each.end()) - each.begin());
    const Vec at = people[dear].Now().place;
    if (each[dear] > 100.0 * 1200)
        std::printf("  the dearest takes %.0f microseconds a step, at %.0f %.0f %.0f\n", each[dear] / 1200, at.x, at.y,
                    at.z);
    for (const JPH::BodyID body : known.people)
        place.Remove(body);
    std::sort(times.begin(), times.end());
    std::printf("  %zu people %s: %.3f ms a frame, %.3f in the slowest of a hundred\n", count, how,
                times[times.size() / 2], times[times.size() * 99 / 100]);
}
} // namespace

int main(int argc, char** argv)
{
    if (argc < 4)
    {
        std::fprintf(stderr, "walking_wander FOLDER LIST WALKS [TEXT [KIND]]\n");
        return 1;
    }
    const std::string folder = std::string(argv[1]) + "/", only = argc > 4 ? argv[4] : "",
                      who = argc > 5 ? argv[5] : "";
    const int seed = argv[3][0] == '=' ? std::atoi(argv[3] + 1) : 0, walks = seed ? seed : std::atoi(argv[3]);
    std::map<std::string, std::vector<Vec>> scenes;
    std::ifstream list(argv[2]);
    for (std::string route, name, rate; list >> route >> name >> rate;)
    {
        std::ifstream track(folder + route + "-" + rate + ".csv");
        std::string row;
        std::getline(track, row);
        if (name.find(only) == std::string::npos || row.rfind("time,x,y,z", 0) != 0 || !std::getline(track, row))
            continue;
        std::replace(row.begin(), row.end(), ',', ' ');
        std::istringstream numbers(row);
        float time = 0;
        Vec at;
        if (numbers >> time >> at.x >> at.y >> at.z)
            scenes[name].push_back(at);
    }
    septim::jolt::Start();
    scene::Report all;
    for (const auto& one : scenes)
    {
        scene::Scene place;
        const std::string error = place.Read(folder + one.first);
        if (!error.empty())
        {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 1;
        }
        if (who == "set-down")
        {
            scene::SetDowns sets;
            for (int i = seed ? seed - 1 : 0; i < walks; ++i)
                SetDown(place, one.second, Settings(), static_cast<std::uint32_t>(i + 1), sets);
            std::sort(sets.lettingOut.begin(), sets.lettingOut.end());
            const auto part = [&](double of)
            {
                const std::size_t count = sets.lettingOut.size();
                return count == 0 ? 0 : sets.lettingOut[static_cast<std::size_t>(of * static_cast<double>(count - 1))];
            };
            std::printf("%s: %ld inside: %d out, %d fell, %d left, %d outside; %ld stood well, %d moved\n",
                        one.first.c_str(), sets.inside, sets.out, sets.fell, sets.left, sets.outside, sets.well,
                        sets.moved);
            std::printf(
                "  microseconds to let out: %.0f in the middle, %.0f in the slowest of a hundred, %.0f at most; %.1f "
                "a step after it\n",
                part(0.5), part(0.99), part(1), sets.later / static_cast<double>(std::max(1L, sets.steps)));
            std::vector<int>& steps = sets.stepsToGetOut;
            std::sort(steps.begin(), steps.end());
            if (!steps.empty())
                std::printf(
                    "  steps: %d in the middle, %d in the slowest of a hundred, %d at most; %ld of %zu in one\n",
                    steps[steps.size() / 2], steps[steps.size() * 99 / 100], steps.back(),
                    static_cast<long>(std::count(steps.begin(), steps.end(), 1)), steps.size());
            for (const std::string& what : sets.first)
                std::printf("  %s\n", what.c_str());
            continue;
        }
        for (const Kind& kind : Kinds())
        {
            scene::Report report;
            if (!who.empty() && who != kind.name)
                continue;
            const bool person = kind.name[0] == 'p';
            std::vector<Vec> starts;
            for (const Vec& at : one.second)
                if (Person(kind.settings).HasRoom(place.World(), {at.x, at.y, at.z + 5}))
                    starts.push_back(at);
            if (starts.empty())
                continue;
            for (int i = seed ? seed - 1 : 0; i < (person || seed ? walks : walks / 5); ++i)
                Wander(place, starts, kind.settings, static_cast<std::uint32_t>(i + 1), 20, report, kind.highest);
            if (!report.Good() || !only.empty())
                std::printf("%s, %s: %ld walks, %d through, %d inside, %d stuck\n", one.first.c_str(), kind.name,
                            report.walks, report.through, report.inside, report.stuck);
            for (const std::string& what : report.first)
                std::printf("  %s\n", what.c_str());
            all.walks += report.walks;
            all.steps += report.steps;
            all.through += report.through;
            all.inside += report.inside;
            all.stuck += report.stuck;
        }
        if (!only.empty() && !seed)
            for (const std::size_t count : {1, 10, 30})
            {
                Crowd(place, one.second, count, "all over the place");
                Crowd(place, {one.second.front()}, count, "in one spot");
            }
    }
    if (who == "set-down")
        return 0;
    std::printf("%zu scenes, %ld walks, %ld steps: %d through, %d inside, %d stuck\n", scenes.size(), all.walks,
                all.steps, all.through, all.inside, all.stuck);
    return all.Good() ? 0 : 1;
}
