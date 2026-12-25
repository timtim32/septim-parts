// Flies the arrows that were recorded in today's game once more, with the same ball of 0.7 from one frame to the next,
// and says whether it meets the same thing in the same place.
//
// bodies_shots SCENE ARROWS: the bodies near the shot, and CASE-FPS.arrows of the describing side.
#include "Scene.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>

using namespace septim::bodies;

namespace
{
constexpr float BALL = 0.7f;
constexpr int WATER = 17;

float Far(const Vec& a, const Vec& b) { return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z); }

struct Hit
{
    std::string arrow, thing;
    int layer = 0;
    Vec at, away;
};

struct Flight
{
    std::vector<Vec> way;
    Vec next; // Where it would be after one frame more.
};

// Finds everything but the arrows.
class NoArrows final : public Choice
{
public:
    NoArrows(const scene::Scene& its, const std::map<std::string, Flight>& all) : scene(its), arrows(all) {}
    bool Sees(const Named& body) const override
    {
        return arrows.count(scene.items[static_cast<size_t>(body.user)].reference) == 0;
    }

private:
    const scene::Scene& scene;
    const std::map<std::string, Flight>& arrows;
};
} // namespace

int main(int argc, char** argv)
{
    if (argc != 3)
    {
        std::fprintf(stderr, "bodies_shots SCENE ARROWS\n");
        return 2;
    }
    scene::Scene scene;
    std::ifstream in(argv[1]), shots(argv[2]);
    std::string wrong = in && shots ? scene::Read(in, scene) : "cannot be opened";
    World world;
    std::vector<BodyId> all;
    if (wrong.empty())
        wrong = scene::Fill(world, scene, all);
    if (!wrong.empty())
    {
        std::fprintf(stderr, "%s: %s\n", argv[1], wrong.c_str());
        return 1;
    }

    std::map<std::string, Flight> flights;
    std::vector<Hit> hits;
    std::string text;
    float before = 0;
    while (std::getline(shots, text))
    {
        std::istringstream line(text);
        std::string skipped;
        if (text.compare(0, 5, "# met") == 0)
        {
            Hit hit;
            line >> skipped >> skipped >> skipped >> hit.arrow >> hit.thing >> hit.layer >> hit.at.x >> hit.at.y >>
                hit.at.z >> hit.away.x >> hit.away.y >> hit.away.z;
            if (line)
                hits.push_back(hit);
            continue;
        }
        std::vector<std::string> cells;
        for (std::string cell; std::getline(line, cell, ',');)
            cells.push_back(cell);
        if (cells.size() < 13 || cells[0] == "time" || cells[2] != "0")
            continue;
        const auto number = [&](size_t i) { return std::stof(cells[i]); };
        Flight& flight = flights[cells[1]];
        const Vec at{number(4), number(5), number(6)};
        flight.way.push_back(at);
        const float time = number(0), frame = time - before > 0 && time - before < 0.05f ? time - before : 1 / 30.0f;
        flight.next = {at.x + number(10) * frame, at.y + number(11) * frame, at.z + number(12) * frame};
        before = time;
    }

    Piece ball;
    ball.kind = Piece::Kind::Sphere;
    ball.radius = BALL;
    const Shape shape = Shape::Make({ball}, Shape::For::Loose);
    const NoArrows choice(scene, flights);
    for (const auto& [name, flight] : flights)
    {
        std::vector<Vec> way = flight.way;
        way.push_back(flight.next);
        std::vector<Found> met, some;
        for (size_t frame = 1; frame < way.size(); ++frame)
        {
            world.SweepThrough(shape, {way[frame - 1], Turn()}, way[frame], some, &choice);
            met.insert(met.end(), some.begin(), some.end());
        }
        const auto thing = [&](const Found& found)
        { return scene.items[static_cast<size_t>(found.who.user)].reference; };
        for (const Hit& hit : hits)
        {
            if (hit.arrow != name || hit.layer == WATER)
                continue;
            const Found* same = nullptr;
            for (const Found& found : met)
                if (thing(found) == hit.thing &&
                    (same == nullptr || Far(found.point, hit.at) < Far(same->point, hit.at)))
                    same = &found;
            if (same == nullptr)
            {
                std::printf("| %s | %s | not met | |\n", name.c_str(), hit.thing.c_str());
                continue;
            }
            const Vec& a = same->point;
            const float off =
                (a.x - hit.at.x) * hit.away.x + (a.y - hit.at.y) * hit.away.y + (a.z - hit.at.z) * hit.away.z;
            std::printf("| %s | %s | %.2f away, %.2f off its face | %.4f |\n", name.c_str(), hit.thing.c_str(),
                        Far(a, hit.at), off,
                        same->away.x * hit.away.x + same->away.y * hit.away.y + same->away.z * hit.away.z);
        }
        if (!met.empty())
        {
            bool known = false;
            for (const Hit& hit : hits)
                known = known || (hit.arrow == name && Far(hit.at, met[0].point) < 5);
            if (!known)
                std::printf("| %s | first %s, which the game does not tell of | | |\n", name.c_str(),
                            thing(met[0]).c_str());
        }
    }
    return 0;
}
