// walking_routes FOLDER OUT [TEXT[,TEXT]]: walks the routes of the describing side again. OUT holds routes.txt with a
// line "NAME SCENE FPS" for each track, as compare.py writes it; FOLDER the tracks NAME-FPS.csv and the scenes. OUT
// gets a track of the same name for each.
#include "Animals.h"
#include "Scene.h"
#include "septim/jolt/Start.h"

#include <Jolt/Physics/Body/BodyFilter.h>

#include <chrono>
#include <cmath>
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
// By a word in the name of the route.
Settings KindOf(const std::string& route)
{
    for (const std::string& word : Split(route, '-'))
        for (const scene::Animal& animal : scene::ANIMALS)
            if (word == animal.name)
                return scene::Of(animal);
    return {};
}

constexpr float TALL = 130, WIDE = 20; // How others meet a person.

// Somebody on his way, and the track that he follows.
struct Walker
{
    Walker(const std::string& route, const Table& t, const Settings& his)
        : name(route), asks(t), person(his), horse(route[0] == 'h')
    {
    }

    void Begin(scene::Scene& scene, const std::string& file)
    {
        out.open(file);
        out << "time,x,y,z,state\n";
        // A track may say that he swims where he has ground under him, from what he did before. Then it is not so.
        const Vec from{asks(0, "x"), asks(0, "y"), asks(0, "z")};
        Vec ground;
        const bool deep = asks(0, "state") == 5 || std::fabs(from.z + 5 - Surface(scene)) < 0.1f;
        const bool swims = deep && !OnWater(0) && !person.FindPlace(scene.World(), from, 95, ground);
        person.SetDown(from, swims);
        Write(0, person.Now());
        world = scene.World();
        water = Surface(scene);
    }

    // Some places are under water that their scene does not have. The first moments of a track do not count.
    float Surface(const scene::Scene& scene) const
    {
        for (std::size_t at = 0; at < asks.rows.size() && scene.Water() < -1e8f; ++at)
            if (asks(at, "state") == 5 && asks(at, "time") > asks(0, "time") + 0.5f)
                return asks(at, "z") + 5;
        return scene.Water();
    }

    // Water walking has no column. The page about the files says from when until when he has it.
    bool OnWater(float time) const
    {
        if (name.rfind("on-water", 0) == 0)
            return name.find("ends") != std::string::npos     ? time < 2.67f
                   : name.find("begins") != std::string::npos ? time > 2.6f
                                                              : true;
        for (const char* who : {"imp", "ghost", "wraith", "wisp"})
            if (name == std::string("water-") + who)
                return true;
        return false;
    }

    void Write(std::size_t at, const Outcome& o)
    {
        char text[160];
        std::snprintf(text, sizeof text, "%s,%.4f,%.4f,%.4f,%d\n", asks.rows[at][0].c_str(), o.place.x, o.place.y,
                      o.place.z, static_cast<int>(o.state));
        out << text;
    }

    void Step(Vec push)
    {
        Ask ask;
        ask.speed = {asks(row, "ask_x"), asks(row, "ask_y"), asks(row, "ask_z")};
        ask.jump = asks(row, "jump");
        ask.heading = asks(row, "heading") * 3.14159265f / 180;
        ask.knock = {asks(row, "knock_x"), asks(row, "knock_y"), asks(row, "knock_z")};
        ask.knockTime = asks(row, "knock_time");
        ask.push = push;
        // At a gallop the game hands over three times the gravity.
        if (horse && std::hypot(ask.speed.x, ask.speed.y) > 400)
            ask.gravity *= 3;
        // He swims from 100 deep on, and stands again a little sooner.
        const bool swam = person.Now().swims;
        const float feet = person.Now().place.z - (swam ? person.Rules().shape.swims : 0);
        ask.swims = water - feet > (swam ? 95 : 100);
        ask.surface = water;
        ask.onWater = OnWater(asks(row, "time"));
        Write(row, person.Step(world, ask, asks(row, "time") - asks(row - 1, "time")));
        ++row;
    }
    bool Done() const { return row >= asks.rows.size(); }

    const std::string name;
    const Table& asks;
    Person person;
    const bool horse;
    std::ofstream out;
    World world;
    float water = 0;
    std::size_t row = 1;
};

struct NotHimself final : JPH::BodyFilter
{
    bool ShouldCollide(const JPH::BodyID& other) const override { return other != body; }
    JPH::BodyID body;
};

// Of two who meet, one gives way or stands.
struct Pair final : Others
{
    Meets What(const JPH::BodyID& body) const override
    {
        return body == first ? Meets::GivesWay : body == second ? secondIs : Meets::Thing;
    }
    JPH::BodyID first, second;
    Meets secondIs = Meets::Thing;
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
    septim::jolt::Start();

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
        // Who is met in another route goes his way at the same time.
        const std::string otherName = route[0] + "-other-" + route[2];
        const bool meets = route[0].rfind("meet", 0) == 0;
        Table otherAsks;
        if (meets && (route[0].find("-other") != std::string::npos || !otherAsks.Read(folder + otherName + ".csv")))
            continue;
        // In a route in which two meet, the other one is the animal.
        const Settings kind = KindOf(route[0]);
        Walker walker(route[0], asks, route[0].rfind("meet", 0) == 0 ? Settings() : kind),
            other(route[0], otherAsks, kind);
        walker.Begin(*place, out + name + ".csv");
        Pair pair;
        NotHimself notFirst, notSecond;
        if (meets)
        {
            const bool person = route[0].find("person") != std::string::npos;
            pair.secondIs = person ? Meets::GivesWay : Meets::Stands;
            other.Begin(*place, out + otherName + ".csv");
            pair.first = place->Add(Person::BodyForOthers(WIDE, TALL), TALL, walker.person.Now().place);
            pair.second =
                place->Add(person ? Person::BodyForOthers(WIDE, TALL) : Person::BodyForOthers(kind.shape, TALL), TALL,
                           other.person.Now().place);
            walker.world.others = other.world.others = &pair;
            notFirst.body = pair.first;
            notSecond.body = pair.second;
            walker.world.filter = &notFirst;
            other.world.filter = &notSecond;
            sceneName.clear();
            ++tracks;
        }
        std::size_t next = 0;
        const auto begin = std::chrono::steady_clock::now();
        while (!walker.Done())
        {
            const float now = asks(walker.row, "time");
            for (; moves && next < movers.rows.size() && movers(next, "time") <= now; ++next)
            {
                const float at[3] = {movers(next, "x"), movers(next, "y"), movers(next, "z")};
                const float turn[4] = {movers(next, "qx"), movers(next, "qy"), movers(next, "qz"), movers(next, "qw")};
                place->Place(movers.rows[next][movers.names["body"]], at, turn);
            }
            for (; meets && !other.Done() && otherAsks(other.row, "time") <= now; ++steps)
            {
                other.Step(pair.secondIs == Meets::GivesWay ? walker.person.Now().push : Vec());
                place->Move(pair.second, TALL, other.person.Now().place, other.person.Now().heading);
            }
            walker.Step(other.person.Now().push);
            if (meets)
                place->Move(pair.first, TALL, walker.person.Now().place);
            ++steps;
        }
        while (meets && !other.Done())
            other.Step({});
        seconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
        ++tracks;
    }
    std::printf("%d tracks, %d steps, %.1f microseconds a step with the files\n", tracks, steps, seconds * 1e6 / steps);
    return tracks > 0 ? 0 : 1;
}
