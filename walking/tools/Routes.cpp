// walking_routes FOLDER OUT [TEXT[,TEXT]]: walks the routes of the describing side again. OUT holds routes.txt with a
// line "NAME SCENE FPS" for each track, as compare.py writes it; FOLDER the tracks NAME-FPS.csv and the scenes. OUT
// gets a track of the same name for each.
#include "Scene.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

using namespace septim::walking;

namespace
{
std::vector<std::string> Split(const std::string& line, char at)
{
    std::vector<std::string> parts;
    std::istringstream in(line);
    for (std::string part; std::getline(in, part, at);)
        parts.push_back(part);
    return parts;
}

// Rows of numbers under names.
struct Table
{
    std::map<std::string, std::size_t> names;
    std::vector<std::vector<std::string>> rows;

    bool Read(const std::string& file)
    {
        std::ifstream in(file);
        std::string line;
        if (!std::getline(in, line))
            return false;
        const std::vector<std::string> head = Split(line, ',');
        for (std::size_t i = 0; i < head.size(); ++i)
            names[head[i]] = i;
        while (std::getline(in, line))
            rows.push_back(Split(line, ','));
        return !rows.empty();
    }
    float operator()(std::size_t row, const char* name) const
    {
        const auto found = names.find(name);
        return found != names.end() && found->second < rows[row].size()
                   ? std::strtof(rows[row][found->second].c_str(), nullptr)
                   : 0.0f;
    }
};
} // namespace

int main(int argc, char** argv)
{
    if (argc < 3)
    {
        std::fprintf(stderr, "walking_routes FOLDER OUT [TEXT[,TEXT]]\n");
        return 2;
    }
    const std::string folder = std::string(argv[1]) + "/", out = std::string(argv[2]) + "/";
    const std::vector<std::string> only = argc > 3 ? Split(argv[3], ',') : std::vector<std::string>();
    scene::StartJolt();

    std::ifstream list(out + "routes.txt");
    std::string line, sceneName;
    std::unique_ptr<scene::Scene> place;
    int tracks = 0, steps = 0;
    double seconds = 0;
    while (std::getline(list, line))
    {
        const std::vector<std::string> route = Split(line, ' ');
        if (route.size() != 3)
            continue;
        bool wanted = only.empty();
        for (const std::string& text : only)
            wanted = wanted || route[0].find(text) != std::string::npos;
        if (!wanted)
            continue;
        const std::string name = route[0] + "-" + route[2];
        Table asks, movers;
        if (!asks.Read(folder + name + ".csv"))
        {
            std::fprintf(stderr, "%s: no track\n", name.c_str());
            continue;
        }
        const bool moves = movers.Read(folder + name + ".movers.csv");
        if (moves || route[1] != sceneName)
        {
            place = std::make_unique<scene::Scene>();
            const std::string error = place->Read(folder + route[1]);
            if (!error.empty())
            {
                std::fprintf(stderr, "%s\n", error.c_str());
                return 1;
            }
            sceneName = moves ? "" : route[1];
        }
        const World world = place->World();

        std::ofstream track(out + name + ".csv");
        track << "time,x,y,z,state\n";
        const auto write = [&](std::size_t row, const Outcome& o)
        {
            char text[160];
            std::snprintf(text, sizeof text, "%s,%.4f,%.4f,%.4f,%d\n", asks.rows[row][0].c_str(), o.place.x, o.place.y,
                          o.place.z, static_cast<int>(o.state));
            track << text;
        };
        Person person;
        person.SetDown({asks(0, "x"), asks(0, "y"), asks(0, "z")});
        write(0, person.Now());
        std::size_t next = 0;
        const auto begin = std::chrono::steady_clock::now();
        for (std::size_t row = 1; row < asks.rows.size(); ++row)
        {
            const float now = asks(row, "time");
            for (; moves && next < movers.rows.size() && movers(next, "time") <= now; ++next)
            {
                const float at[3] = {movers(next, "x"), movers(next, "y"), movers(next, "z")};
                const float turn[4] = {movers(next, "qx"), movers(next, "qy"), movers(next, "qz"), movers(next, "qw")};
                place->Place(movers.rows[next][movers.names["body"]], at, turn);
            }
            Ask ask;
            ask.speed = {asks(row, "ask_x"), asks(row, "ask_y"), asks(row, "ask_z")};
            ask.jump = asks(row, "jump");
            write(row, person.Step(world, ask, now - asks(row - 1, "time")));
            ++steps;
        }
        seconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
        ++tracks;
    }
    std::printf("%d tracks, %d steps, %.1f microseconds a step with the files\n", tracks, steps, seconds * 1e6 / steps);
    return tracks > 0 ? 0 : 1;
}
