#include "Check.h"
#include "septim/shadows/Shadows.h"

#include <cmath>
#include <cstring>
#include <vector>

using namespace septim::shadows;

TEST_CASE("the numbers stand where the shaders read them")
{
    CHECK_EQ(offsetof(Numbers, toScreen), std::size_t{0});
    CHECK_EQ(offsetof(Numbers, cutOff), std::size_t{64});
    CHECK_EQ(offsetof(Numbers, firstBoneRow), std::size_t{68});
    CHECK_EQ(BytesOf(Shape::Solid), 64u);
    CHECK_EQ(BytesOf(Shape::Holes), 68u);
    CHECK_EQ(BytesOf(Shape::Body), 72u);
    CHECK_EQ(BytesOf(Shape::BodyHoles), 72u);
}

TEST_CASE("an alpha is brought to the nearest whole step and then compared, with every test")
{
    CHECK(CutOffFor(Test::Above, 84).number == CutOffFor(Test::AtOrAbove, 85).number);
    CHECK(TestNumber(CutOffFor(Test::Above, 84).kept) == 0); // What the shader does without being told.
    for (const Test test : {Test::Above, Test::AtOrAbove, Test::Same, Test::NotSame, Test::Below, Test::AtOrBelow,
                            Test::Always, Test::Never})
        for (int cut = 0; cut < 256; ++cut)
        {
            const CutOff off = CutOffFor(test, static_cast<std::uint8_t>(cut));
            bool good = true, all = true, none = true;
            for (int tenths = 0; tenths <= 2550; ++tenths)
            {
                if (tenths % 10 == 5) // On the border itself rounding decides.
                    continue;
                const int a = (tenths + 5) / 10;
                const bool want = test == Test::Above       ? a > cut
                                  : test == Test::AtOrAbove ? a >= cut
                                  : test == Test::Same      ? a == cut
                                  : test == Test::NotSame   ? a != cut
                                  : test == Test::Below     ? a < cut
                                  : test == Test::AtOrBelow ? a <= cut
                                                            : test == Test::Always;
                // As holes.frag does it.
                const float alpha = static_cast<float>(tenths) / 2550;
                const bool same = std::fabs(alpha - off.number) < 0.5f / 255;
                const std::uint32_t number = TestNumber(off.kept);
                const bool stays =
                    off.kept != Kept::Nothing && (off.kept == Kept::Everything || (number == 0   ? alpha > off.number
                                                                                   : number == 1 ? same
                                                                                   : number == 2 ? alpha < off.number
                                                                                                 : !same));
                good &= stays == want;
                all &= want;
                none &= !want;
            }
            CHECK(good);
            CHECK((off.kept == Kept::Everything) == all);
            CHECK((off.kept == Kept::Nothing) == none);
        }
}

TEST_CASE("bones stand behind each other, and nothing is written that does not fit")
{
    std::vector<float> memory(40 * 12 + 3, -1.0f), body(MOST_BONES * 12);
    for (std::size_t i = 0; i < body.size(); ++i)
        body[i] = static_cast<float>(i);
    BoneRows rows(memory.data(), memory.size() * 4);
    const std::uint32_t first = rows.Put(body.data(), 7), second = rows.Put(body.data(), 18);
    CHECK_EQ(first, 0u);
    CHECK_EQ(second, 21u);
    CHECK(std::memcmp(&memory[21 * 4], body.data(), 18 * BONE_BYTES) == 0);
    CHECK(rows.Put(body.data(), 0) == NONE);
    CHECK(rows.Put(body.data(), 19) == NONE);
    CHECK(rows.Put(nullptr, 1) == NONE);
    CHECK(rows.Put(body.data(), 16) == NONE); // 15 are left.
    CHECK_EQ(memory[25 * 12], -1.0f);
    const std::uint32_t third = rows.Put(body.data(), 15);
    CHECK_EQ(third, 75u);
    CHECK(rows.Put(body.data(), 1) == NONE);
    CHECK_EQ(rows.BytesUsed(), std::size_t{40} * BONE_BYTES);
    CHECK_EQ(memory.back(), -1.0f);
    BoneRows none(nullptr, 1000);
    CHECK(none.Put(body.data(), 1) == NONE);
}

TEST_CASE("the picture lies half a pixel to the right and down, with up up")
{
    const Viewport v = ViewportFor(100, 200, 512, 256);
    // From -1..1, y up, to pixels, as Vulkan does it.
    const auto across = [&](float x) { return v.x + (x + 1) / 2 * v.width; };
    const auto down = [&](float y) { return v.y + (y + 1) / 2 * v.height; };
    CHECK_EQ(across(-1), 100.5f);
    CHECK_EQ(across(1), 612.5f);
    CHECK_EQ(down(1), 200.5f);
    CHECK_EQ(down(-1), 456.5f);
    CHECK_EQ(v.nearest, 0.0f);
    CHECK_EQ(v.farthest, 1.0f);
}
