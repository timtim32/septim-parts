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

// The speeds right after the floor in the game, for landings of 111 to 325. [measured]
TEST_CASE("a ball comes up as fast as the root of the two bounces says")
{
    const float lands[5] = {111, 136, 178, 236, 325};
    struct Row
    {
        float own, after[5];
    };
    const Row rows[] = {{0.0f, {0.7f, 0.7f, 0.7f, 0.7f, 0.7f}},
                        {0.1f, {19.7f, 24.0f, 31.2f, 41.1f, 56.4f}},
                        {0.3f, {33.5f, 40.9f, 53.3f, 70.4f, 96.9f}},
                        {0.6f, {47.2f, 57.9f, 75.4f, 99.8f, 137.4f}},
                        {0.9f, {58.5f, 71.7f, 93.4f, 123.7f, 170.4f}}};
    for (const bool triangles : {false, true})
        for (const Row& row : rows)
            for (int i = 0; i < 5; ++i)
                for (const float part : {0.1f, 0.3f, 0.5f, 0.7f, 0.9f})
                {
                    const std::vector<Landing> landings = Falls(row.own, lands[i], part, triangles);
                    REQUIRE(!landings.empty());
                    if (row.own == 0)
                    {
                        CHECK(landings[0].after <= 2);
                        continue;
                    }
                    // It may land a step sooner or later than was asked.
                    const float ought = row.after[i] * landings[0].before / lands[i];
                    CHECK(std::abs(landings[0].after / ought - 1) < 0.05f);
                    // Each time after that goes by the same rule.
                    for (const Landing& landing : landings)
                        if (landing.before >= 98)
                            CHECK(std::abs(landing.after / landing.before / std::sqrt(row.own * 0.3f) - 1) < 0.05f);
                        else if (landing.before <= 85)
                            CHECK(landing.after <= 2 && landing.rests <= 3);
                }
}

TEST_CASE("the slowest landing that bounces in the game does so in full")
{
    for (const float own : {0.3f, 0.6f, 0.9f})
        for (const float part : {0.1f, 0.3f, 0.5f, 0.7f, 0.9f})
        {
            const std::vector<Landing> landings = Falls(own, 98, part, false);
            REQUIRE(!landings.empty());
            CHECK(std::abs(landings[0].before - 98) < 1);
            CHECK(std::abs(landings[0].after / landings[0].before / std::sqrt(own * 0.3f) - 1) < 0.05f);
        }
}
