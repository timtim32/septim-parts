#include "Check.h"
#include "septim/common/Frame.h"

#include <cmath>
#include <vector>

using namespace septim::common;

TEST_CASE("frame: fog rises from its near to its far end")
{
    Light light{};
    SetFog(light, 1000, 5000);
    CHECK_EQ(light.fogStart, 1000.0f);
    CHECK_EQ((3000 - light.fogStart) * light.fogRise, 0.5f);
    SetFog(light, 100, 100); // A wall of fog, and no division by nothing.
    CHECK((101 - light.fogStart) * light.fogRise >= 1);
    CHECK_EQ(LampFade(4), 1.0f / 16);
    CHECK_EQ(LampFade(0), 0.0f);
}

TEST_CASE("frame: an alpha counts when its nearest whole step is above the cut-off")
{
    for (int cut = 0; cut < 256; ++cut)
    {
        const float number = CutOffFor(static_cast<std::uint8_t>(cut));
        bool good = true;
        for (int tenths = 0; tenths <= 2550; ++tenths)
            if (tenths % 10 != 5) // On the border itself rounding decides.
                good &= (static_cast<float>(tenths) / 2550 > number) == ((tenths + 5) / 10 > cut);
        CHECK(good);
    }
}

TEST_CASE("frame: the shadow of crowns keeps its place far from the middle of the world")
{
    const Crowns near = CrownsOf({-1024, 2048}, 20480, {15, -7}, 512, 0.5f);
    CHECK_EQ(near.corner[1], 2048.0f);
    CHECK_EQ(near.perUnit * 20480, 1.0f);
    CHECK_EQ(near.perRepeat, 1.0f / 512);
    CHECK_EQ(near.sway[1], -7.0f);
    CHECK_EQ(near.strength, 0.5f);
    // A mesh that stands a thousand million repeats away: a float alone would be off by many of them.
    const Crowns far = CrownsOf({0, 0}, 20480, {512e9 + 15.25, -512e9 - 7}, 512);
    CHECK_EQ(far.sway[0], 15.25f);
    CHECK_EQ(far.sway[1], -7.0f);
    CHECK_EQ(far.strength, 1.0f);
    // No size, no shadow.
    CHECK_EQ(CrownsOf({0, 0}, 20480, {1, 1}, 0).strength, 0.0f);
    CHECK_EQ(CrownsOf({0, 0}, 0, {1, 1}, 512).strength, 0.0f);

    std::vector<float> memory(8 + 4);
    Rows rows(memory.data(), memory.size() * 4);
    CHECK(rows.Put(near) == 0);
    CHECK_EQ(memory[3], 0.5f);
    CHECK_EQ(memory[5], -7.0f);
    CHECK(rows.Put(near) == NONE);
}

TEST_CASE("frame: the shadow of crowns on a thing that stands turned in the world")
{
    // Up of the thing goes east, its right goes north, and it is twice as large. It stands far away.
    const float toWorld[3][4] = {{0, 0, 2, 200000}, {2, 0, 0, -300000}, {0, 2, 0, 50}};
    const TurnedCrowns c = TurnedCrownsOf(toWorld, {190000, -310000}, 20480, {1.5, 0}, 512, 0.5f);
    CHECK_EQ(c.crowns.corner[0], -10000.0f);
    CHECK_EQ(c.crowns.corner[1], -10000.0f);
    CHECK_EQ(c.crowns.sway[0], static_cast<float>(std::fmod(200001.5, 512)));
    CHECK_EQ(c.crowns.sway[1], static_cast<float>(std::fmod(-300000.0, 512)));
    CHECK_EQ(c.crowns.strength, 0.5f);
    CHECK_EQ(c.east[2], 2.0f);
    CHECK_EQ(c.north[0], 2.0f);
    CHECK_EQ(c.north[2], 0.0f);
}

TEST_CASE("frame: light and bones stand behind each other, and nothing is written that does not fit")
{
    std::vector<float> memory(3 * 4 + 2 * 12 + 4, -1.0f), bones(MOST_BONES * 12, 5.0f);
    Rows rows(memory.data(), memory.size() * 4);
    Light light{};
    light.sky[0] = 0.25f;
    const std::uint32_t first = rows.Put(light); // CHECK_EQ works out twice what it is given.
    CHECK_EQ(first, 0u);
    CHECK_EQ(memory[0], 0.25f);
    CHECK(rows.PutBones(bones.data(), 3) == NONE);
    CHECK_EQ(memory[12], -1.0f);
    const std::uint32_t second = rows.PutBones(bones.data(), 2);
    CHECK_EQ(second, 3u);
    CHECK(rows.Put(light) == NONE);
    CHECK_EQ(rows.BytesUsed(), std::size_t{3 * 16 + 2 * BONE_BYTES});
    CHECK_EQ(memory.back(), -1.0f);
    CHECK(rows.PutBones(bones.data(), 0) == NONE);
    CHECK(rows.PutBones(nullptr, 1) == NONE);
    Rows none(nullptr, 1000);
    CHECK(none.Put(light) == NONE);
}

TEST_CASE("frame: what a part puts itself, with a list right behind it, or nothing of it when it does not fit")
{
    struct Own : Rows
    {
        using Rows::PutBytes;
        using Rows::Rows;
    };
    std::vector<float> memory(5 * 4, -1.0f), head(4, 1.0f), list(8, 2.0f);
    Own rows(memory.data(), memory.size() * 4);
    CHECK(rows.PutBytes(head.data(), 16) == 0);
    CHECK(rows.PutBytes(head.data(), 16, list.data(), 32) == 1);
    CHECK_EQ(memory[7], 1.0f);
    CHECK_EQ(memory[8], 2.0f);
    CHECK_EQ(memory[15], 2.0f);
    CHECK(rows.PutBytes(head.data(), 16, list.data(), 32) == NONE);
    CHECK_EQ(memory[16], -1.0f);
    CHECK(rows.PutBytes(head.data(), 16) == 4);
    CHECK_EQ(rows.BytesUsed(), std::size_t{80});
}
