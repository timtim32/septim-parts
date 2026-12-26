// A small ball falls straight down on a floor: how fast it comes up again, and when it does not.
#include "Places.h"

using namespace places;

namespace
{
constexpr float GAINS = 515.0f / 60; // Units a second that a fall adds in a step.

struct Landing
{
    float before, after; // The last speed in the air with one step of gravity more, and the most of the steps after it.
    int rests;           // Steps from the floor until it lies still, or 0 when it comes up.
};

// The pearl of the game: 2 units thick, on a floor with a bounce of 0.3. It comes down at about `speed`; `part` of a
// step says when in a step it meets the floor. Tells of each time that it lands.
std::vector<Landing> Falls(float own, float speed, float part, bool triangles)
{
    World world;
    if (triangles)
        AddStill(world, Floor(1000, 5));
    else
        AddStill(world, Box({1000, 1000, 64}), {0, 0, -64});
    Piece ball;
    ball.kind = Piece::Kind::Sphere;
    ball.radius = 2;
    // Up to five steps above the floor. In two parts, each step goes a little less far than its last speed says.
    const int steps = std::min(5, static_cast<int>(speed / GAINS) - 1);
    float height = 2 + speed / 60 * part;
    for (int i = 1; i <= steps; ++i)
        height += (speed - GAINS * (static_cast<float>(i) + 0.25f)) / 60;
    Body body = Thing({ball}, {3, 7, height}, 0.5f);
    body.bounce = own;
    body.damping = 0;
    body.speed.z = -(speed - GAINS * static_cast<float>(steps + 1));
    const BodyId id = world.Add(body);
    std::vector<float> speeds;
    Steps(world, 240, [&] { speeds.push_back(world.Read(id).speed.z); });

    std::vector<Landing> landings;
    for (std::size_t i = 1; i + 6 < speeds.size(); ++i)
    {
        if (!(speeds[i - 1] < -10) || speeds[i] < speeds[i - 1] - 1)
            continue;
        Landing landing{GAINS - speeds[i - 1], -1000, 0};
        for (std::size_t j = i; j < i + 6; ++j)
            landing.after = std::max(landing.after, speeds[j]);
        // Where it stops on its way to the floor, it may fall the last bit.
        while (landing.rests < 6 && std::abs(speeds[i + static_cast<std::size_t>(landing.rests)]) > 2)
            ++landing.rests;
        ++landing.rests;
        landings.push_back(landing);
        if (landing.after <= 2)
            break;
    }
    return landings;
}
} // namespace

// Landings of 85 and slower had no way up in the game. [measured]
TEST_CASE("what lands slowly does not come up again, whatever its bounce")
{
    for (const bool triangles : {false, true})
        for (const float own : {0.0f, 0.3f, 0.6f, 0.9f})
            for (const float speed : {20.0f, 40.0f, 60.0f, 75.0f, 85.0f})
                for (const float part : {0.1f, 0.3f, 0.5f, 0.7f, 0.9f})
                {
                    const std::vector<Landing> landings = Falls(own, speed, part, triangles);
                    REQUIRE(!landings.empty());
                    CHECK(landings[0].before < 86);
                    CHECK(landings[0].after <= 2);
                    CHECK(landings[0].rests <= 3);
                }
}
