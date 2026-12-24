// Lets scenes of the describing side go on in this part, and writes the way of each body as they do.
//
// bodies_cases LIST: a file with a line "SCENE OUT STEPS" for each case.
#include "Scene.h"

#include <cstdio>
#include <fstream>
#include <sstream>

using namespace septim::bodies;

namespace
{
Vec Middle(const Place& place, const Vec& m)
{
    const Turn& t = place.turn;
    // Twice across the axis of the turning.
    const Vec once = {t.y * m.z - t.z * m.y + t.w * m.x, t.z * m.x - t.x * m.z + t.w * m.y,
                      t.x * m.y - t.y * m.x + t.w * m.z};
    return {place.at.x + m.x + 2 * (t.y * once.z - t.z * once.y), place.at.y + m.y + 2 * (t.z * once.x - t.x * once.z),
            place.at.z + m.z + 2 * (t.x * once.y - t.y * once.x)};
}

std::string Run(const std::string& file, const std::string& out, int steps)
{
    scene::Scene scene;
    std::ifstream in(file);
    if (!in)
        return "cannot be opened";
    std::string wrong = scene::Read(in, scene);
    if (!wrong.empty())
        return wrong;

    World world;
    std::vector<std::pair<size_t, BodyId>> loose;
    for (size_t i = 0; i < scene.items.size(); ++i)
    {
        scene::Item& item = scene.items[i];
        if (item.pieces.empty())
            continue;
        const bool moves = item.body.weight > 0;
        item.body.shape = Shape::Make(item.pieces, moves ? Shape::For::Loose : Shape::For::Still, &wrong);
        const BodyId id = item.body.shape ? world.Add(item.body, &wrong) : BodyId();
        if (!id)
            return item.reference + " " + item.name + ": " + wrong;
        if (moves)
            loose.emplace_back(i, id);
    }

    std::FILE* csv = std::fopen(out.c_str(), "w");
    if (csv == nullptr)
        return "cannot write " + out;
    for (const auto& [i, id] : loose)
        std::fprintf(csv, "# body %zu %s %s\n", i, scene.items[i].reference.c_str(), scene.items[i].name.c_str());
    std::fprintf(csv, "step,body,x,y,z,qx,qy,qz,qw,vx,vy,vz,wx,wy,wz,awake\n");
    bool room = true;
    for (int step = 0; step <= steps; ++step)
    {
        if (step > 0)
            room = world.Step() && room;
        for (const auto& [i, id] : loose)
        {
            const State now = world.Read(id);
            // The ways of today tell of the middle.
            const Turn t = now.place.turn;
            const Vec at = Middle(now.place, scene.items[i].body.middle);
            std::fprintf(csv, "%d,%zu,%.4f,%.4f,%.4f,%.6f,%.6f,%.6f,%.6f,%.3f,%.3f,%.3f,%.4f,%.4f,%.4f,%d\n", step, i,
                         at.x, at.y, at.z, t.x, t.y, t.z, t.w, now.speed.x, now.speed.y, now.speed.z, now.spin.x,
                         now.spin.y, now.spin.z, now.awake ? 1 : 0);
        }
    }
    std::fclose(csv);
    return room ? "" : "too little room in the world";
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        std::fprintf(stderr, "bodies_cases LIST\n");
        return 2;
    }
    std::ifstream list(argv[1]);
    std::string text;
    int bad = 0;
    while (std::getline(list, text))
    {
        std::istringstream line(text);
        std::string file, out;
        int steps = 0;
        line >> file >> out >> steps;
        const std::string wrong = Run(file, out, steps);
        if (!wrong.empty())
        {
            std::fprintf(stderr, "%s: %s\n", file.c_str(), wrong.c_str());
            ++bad;
        }
    }
    return bad ? 1 : 0;
}
