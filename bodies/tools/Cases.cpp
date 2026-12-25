// Lets scenes of the describing side go on in this part, and writes the way of each body as they do.
//
// bodies_cases LIST: a file with a line "SCENE OUT STEPS" for each case. With "far X Y Z" after it the thing is held by
// telekinesis, and leaves with that speed.
#include "Scene.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

using namespace septim::bodies;

namespace
{
constexpr int DEAD = 8;             // The layer of limbs.
constexpr float DEAD_PULL = 225000; // Weight times speed gained in a second: the hand pulls each limb equally hard.

// Its number in the scene is what the world calls the user.
class Apart final : public Meetings
{
public:
    explicit Apart(const scene::Scene& its) : scene(its) {}
    bool MayMeet(const Named& one, const Named& other) const override
    {
        return scene.apart.count(std::minmax(static_cast<int>(one.user), static_cast<int>(other.user))) == 0;
    }

private:
    const scene::Scene& scene;
};

// Where a point of a body is.
Vec Middle(const Place& place, const Vec& m)
{
    const Turn& t = place.turn;
    // Twice across the axis of the turning.
    const Vec once = {t.y * m.z - t.z * m.y + t.w * m.x, t.z * m.x - t.x * m.z + t.w * m.y,
                      t.x * m.y - t.y * m.x + t.w * m.z};
    return {place.at.x + m.x + 2 * (t.y * once.z - t.z * once.y), place.at.y + m.y + 2 * (t.z * once.x - t.x * once.z),
            place.at.z + m.z + 2 * (t.x * once.y - t.y * once.x)};
}

std::string Run(const std::string& file, const std::string& out, int steps, const Vec* thrown)
{
    scene::Scene scene;
    std::ifstream in(file);
    if (!in)
        return "cannot be opened";
    std::string wrong = scene::Read(in, scene);
    if (!wrong.empty())
        return wrong;

    const Apart apart(scene);
    Settings settings;
    settings.meetings = &apart;
    World world(settings);
    for (const scene::Scene::Tie& tie : scene.ties)
        if (std::max(tie.one, tie.other) >= static_cast<int>(scene.items.size()))
            return "a joint to a body that is not there";
    std::vector<BodyId> all(scene.items.size());
    std::vector<std::pair<size_t, BodyId>> loose;
    for (size_t i = 0; i < scene.items.size(); ++i)
    {
        scene::Item& item = scene.items[i];
        if (item.pieces.empty())
            continue;
        const bool moves = item.body.weight > 0;
        item.body.shape = Shape::Make(item.pieces, moves ? Shape::For::Loose : Shape::For::Still, &wrong);
        item.body.user = i;
        if (item.layer == DEAD)
        {
            item.body.awake = item.body.awake || item.recorded; // The scenes say that all limbs sleep; the ways do not.
            item.body.rounds = 4;
            item.body.rest.seconds = 0.5f;
            item.body.rest.way = 3; // Limbs stir a little for long.
        }
        const BodyId id = item.body.shape ? world.Add(item.body, &wrong) : BodyId();
        if (!id)
            return item.reference + " " + item.name + ": " + wrong;
        all[i] = id;
        if (moves)
            loose.emplace_back(i, id);
    }
    for (scene::Scene::Tie& tie : scene.ties)
    {
        tie.joint.one = all[static_cast<size_t>(tie.one)];
        tie.joint.other = tie.other >= 0 ? all[static_cast<size_t>(tie.other)] : BodyId();
        const bool still = scene.items[static_cast<size_t>(tie.one)].body.weight <= 0 &&
                           (tie.other < 0 || scene.items[static_cast<size_t>(tie.other)].body.weight <= 0);
        if (!still && !world.AddJoint(tie.joint, &wrong))
            return "a joint: " + wrong;
    }

    std::FILE* csv = std::fopen(out.c_str(), "w");
    if (csv == nullptr)
        return "cannot write " + out;
    for (const auto& [i, id] : loose)
        std::fprintf(csv, "# body %zu %s %s\n", i, scene.items[i].reference.c_str(), scene.items[i].name.c_str());
    std::fprintf(csv, "step,body,x,y,z,qx,qy,qz,qw,vx,vy,vz,wx,wy,wz,awake\n");
    bool room = true;
    size_t hold = 0;
    BodyId held;
    for (int step = 0; step <= steps; ++step)
    {
        while (hold < scene.holds.size() && scene.holds[hold].step < step)
            ++hold;
        if (hold < scene.holds.size() && scene.holds[hold].step == step)
        {
            if (!held)
            {
                // The files name the thing, not which body of it: that is the one whose point is nearest to the hand.
                float nearest = 1e9f;
                for (const auto& [i, id] : loose)
                {
                    if (scene.items[i].reference != scene.holds[hold].reference)
                        continue;
                    const Vec point = Middle(world.Read(id).place, scene.holds[hold].point);
                    const Vec& to = scene.holds[hold].to;
                    const float away = std::hypot(point.x - to.x, point.y - to.y, point.z - to.z);
                    if (away < nearest)
                    {
                        nearest = away;
                        held = id;
                    }
                }
            }
            Grip grip = thrown != nullptr ? Grip::Far() : Grip();
            grip.point = scene.holds[hold].point;
            for (const auto& [i, id] : loose)
                if (id == held && scene.items[i].layer == DEAD)
                    grip.most = DEAD_PULL / scene.items[i].body.weight;
            if (!world.Hold(held, grip, scene.holds[hold].to))
                return "nothing to hold";
        }
        else if (held)
        {
            world.LetGo(held);
            if (thrown != nullptr)
                world.SetSpeed(held, *thrown, {});
            held = BodyId();
        }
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
        std::string file, out, how;
        int steps = 0;
        Vec speed;
        line >> file >> out >> steps >> how >> speed.x >> speed.y >> speed.z;
        const std::string wrong = Run(file, out, steps, how == "far" && line ? &speed : nullptr);
        if (!wrong.empty())
        {
            std::fprintf(stderr, "%s: %s\n", file.c_str(), wrong.c_str());
            ++bad;
        }
    }
    return bad ? 1 : 0;
}
