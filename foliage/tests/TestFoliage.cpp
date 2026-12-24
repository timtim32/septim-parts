#include "Check.h"
#include "septim/foliage/Foliage.h"

#include <cmath>
#include <cstring>
#include <vector>

using namespace septim::foliage;

TEST_CASE("the numbers stand where the shaders read them")
{
    CHECK_EQ(offsetof(Numbers, wind), std::size_t{64});
    CHECK_EQ(offsetof(Numbers, card), std::size_t{68});
    CHECK_EQ(offsetof(Numbers, corners), std::size_t{72});
    CHECK_EQ(offsetof(Numbers, cutOff), std::size_t{76});
    CHECK_EQ(offsetof(Wind, way), std::size_t{12 * 16});
    CHECK_EQ(offsetof(Wind, bobPhase), std::size_t{13 * 16});
    CHECK_EQ(offsetof(Wind, rock), std::size_t{14 * 16});
    CHECK_EQ(offsetof(Numbers, light), std::size_t{80});
    CHECK_EQ(offsetof(Numbers, tree), std::size_t{84});
    CHECK_EQ(offsetof(Light, sun), std::size_t{16});
    CHECK_EQ(offsetof(Light, fog), std::size_t{32});
    CHECK_EQ(offsetof(TreeLight, eye), std::size_t{16});
    CHECK_EQ(offsetof(TreeLight, lampLight), std::size_t{32});
    CHECK_EQ(offsetof(TreeLight, lampPlace), std::size_t{48});
    CHECK_EQ(offsetof(TreeLight, crown), std::size_t{64});
    CHECK_EQ(offsetof(TreeLight, shineLight), std::size_t{80});
    CHECK_EQ(offsetof(Card, up), std::size_t{16});
    CHECK_EQ(offsetof(FlatNumbers, sunWay), std::size_t{64});
    CHECK_EQ(offsetof(FlatNumbers, cutOff), std::size_t{76});
    CHECK_EQ(offsetof(FlatNumbers, light), std::size_t{80});
    CHECK_EQ(offsetof(FlatNumbers, woods), std::size_t{84});
    CHECK_EQ(offsetof(FlatNumbers, sizeShift), std::size_t{88});
    CHECK_EQ(offsetof(FarTree, size), std::size_t{12});
    CHECK_EQ(offsetof(Woods, goneAt), std::size_t{12});
    CHECK_EQ(offsetof(Woods, right), std::size_t{16});
}

TEST_CASE("a cut-off keeps every whole alpha above it")
{
    for (int cut = 0; cut < 256; ++cut)
    {
        const float number = CutOffFor(static_cast<std::uint8_t>(cut));
        bool good = true;
        for (int a = 0; a < 256; ++a)
            good &= (static_cast<float>(a) / 255 > number) == (a > cut);
        CHECK(good);
    }
}

TEST_CASE("no wind leaves every point where it is")
{
    const Wind w = NoWind();
    for (const auto& group : w.group)
        for (int r = 0; r < 3; ++r)
            for (int k = 0; k < 4; ++k)
                CHECK_EQ(group[r][k], r == k ? 1.0f : 0.0f);
    CHECK_EQ(w.bob, 0.0f);
    CHECK_EQ(w.rock, 0.0f);
    CHECK_EQ(w.rustle, 0.0f);
}

TEST_CASE("fog rises from near to far, and a lamp or crown without size does nothing")
{
    Light light{};
    SetFog(light, -750, 10000);
    CHECK_EQ(light.fogStart, -750.0f);
    CHECK(std::fabs((10000 - light.fogStart) * light.fogRise - 1) < 1e-6f);
    SetFog(light, 500, 500);
    CHECK((501 - light.fogStart) * light.fogRise >= 1);
    CHECK((499 - light.fogStart) * light.fogRise <= 0);
    TreeLight tree{};
    SetLamp(tree, {1, 2, 3}, {4, 5, 6}, 200);
    CHECK_EQ(tree.lampLight[2], 3.0f);
    CHECK_EQ(tree.lampPlace[0], 4.0f);
    CHECK(std::fabs(tree.lampFade * 40000 - 1) < 1e-6f);
    SetLamp(tree, {1, 2, 3}, {4, 5, 6}, 0);
    CHECK_EQ(tree.lampLight[2], 0.0f);
    CHECK_EQ(tree.lampFade, 0.0f);
    SetCrown(tree, {7, 8, 9}, 4);
    CHECK_EQ(tree.crown[1], 8.0f);
    CHECK_EQ(tree.crownNarrow, 0.25f);
    SetCrown(tree, {7, 8, 9}, 0);
    CHECK_EQ(tree.crownNarrow, 0.0f);
}

TEST_CASE("things stand behind each other, and nothing is written that does not fit")
{
    std::vector<float> memory((sizeof(Card) + sizeof(Wind) + 16) / 4 + 2, -1.0f);
    Rows rows(memory.data(), memory.size() * 4);
    Card card{{1, 2, 3}, 0, {4, 5, 6}, 0};
    Wind wind = NoWind();
    wind.push = 9;
    const std::uint32_t first = rows.Put(card), second = rows.Put(wind);
    CHECK_EQ(first, 0u);
    CHECK_EQ(second, 2u);
    CHECK(std::memcmp(memory.data(), &card, sizeof(card)) == 0);
    CHECK(std::memcmp(&memory[8], &wind, sizeof(wind)) == 0);
    CHECK_EQ(rows.BytesUsed(), sizeof(card) + sizeof(wind));
    CHECK(rows.Put(card) == NONE);
    CHECK_EQ(rows.BytesUsed(), sizeof(card) + sizeof(wind));
    CHECK_EQ(memory[8 + 60], -1.0f);
    Rows none(nullptr, 1000);
    CHECK(none.Put(card) == NONE);
}

TEST_CASE("far trees turn by the level part of where the camera looks, and end where the game says")
{
    Woods woods{};
    SetView(woods, {1, 2, 3}, {0, 0.6f, -0.8f});
    CHECK_EQ(woods.eye[2], 3.0f);
    CHECK_EQ(woods.right[0], 1.0f);
    CHECK_EQ(woods.right[1], 0.0f);
    SetView(woods, {1, 2, 3}, {0.5f, 0, 0});
    CHECK_EQ(woods.right[0], 0.0f);
    CHECK_EQ(woods.right[1], -1.0f);
    SetView(woods, {1, 2, 3}, {0, 0, 1});
    CHECK_EQ(woods.right[0], 1.0f);
    SetEnd(woods, 100352, 12288);
    CHECK(std::fabs(woods.goneAt - 112148.5f) < 0.1f);
    CHECK_EQ(woods.thinRise, 0.0f);
    SetEnd(woods, 100352, 12288, 2000);
    CHECK(std::fabs(woods.thinFrom - 110148.5f) < 0.1f);
    CHECK_EQ(woods.thinRise, 1.0f / 2000);
}
