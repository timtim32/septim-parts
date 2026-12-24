#include "Check.h"
#include "septim/foliage/Foliage.h"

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
    CHECK_EQ(offsetof(Card, up), std::size_t{16});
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
