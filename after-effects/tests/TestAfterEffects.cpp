// What moves on from one picture to the next, and the numbers of the blurs.
#include "Check.h"
#include "septim/after_effects/AfterEffects.h"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace septim::after_effects;

namespace
{
bool Near(float a, float b, float room = 0.0001f) { return std::fabs(a - b) <= room; }

// How much of one bright pixel comes `far` pixels from it, by smooth reading from a picture of `size`.
std::vector<float> SpotOf(const Blur& blur, std::uint32_t size, std::size_t most)
{
    std::vector<float> spot(most + 2, 0.0f);
    spot[0] = blur.middle;
    for (std::uint32_t i = 0; i < blur.count; ++i)
    {
        const float at = blur.pairs[i][0] * static_cast<float>(size), low = std::floor(at + 0.0001f);
        const float part = std::max(at - low, 0.0f);
        const std::size_t k = static_cast<std::size_t>(low);
        spot.at(k) += blur.pairs[i][1] * (1 - part);
        spot.at(k + 1) += blur.pairs[i][1] * part;
    }
    return spot;
}
} // namespace

TEST_CASE("The average moves by time, not by the number of pictures")
{
    // What is done after so many seconds, in pictures of 1/60 and of 1/30 second.
    const struct
    {
        float seconds, outside, inside;
    } tries[] = {{0.1f, 0.41f, 0.65f}, {0.5f, 0.93f, 0.99f}};
    for (const auto& t : tries)
        for (const float each : {1.0f / 60, 1.0f / 30})
        {
            float outside = 1, inside = 1;
            for (int i = 0; i < static_cast<int>(std::lround(t.seconds / each)); ++i)
            {
                outside *= AverageLeft(OUTSIDE, each);
                inside *= AverageLeft(INSIDE, each);
            }
            CHECK(Near(1 - outside, t.outside, 0.006f));
            CHECK(Near(1 - inside, t.inside, 0.006f));
        }
    CHECK(Near(AverageLeft(OUTSIDE, 1.0f / 15), 0.7f));
    CHECK(Near(AverageLeft(OUTSIDE, 5), 0.7f)); // A long picture does not make a jump.
    CHECK(Near(AverageLeft(INSIDE, 0), 1));
    CHECK(Near(AverageLeft(INSIDE, -1), 1));
}

TEST_CASE("The spot of the glow has its width, all of the light, and the same width in a larger picture")
{
    const float outside[] = {1, 0.94f, 0.77f, 0.55f, 0.34f, 0.18f, 0.08f, 0.03f, 0.01f, 0};
    const float inside[] = {1, 0.96f, 0.85f, 0.69f, 0.52f, 0.36f, 0.23f, 0.14f, 0, 0};
    for (const bool in : {false, true})
    {
        const Eye& eye = in ? INSIDE : OUTSIDE;
        Blur blur;
        REQUIRE(SetGlow(blur, eye));
        const std::vector<float> spot = SpotOf(blur, SMALL, 10);
        for (std::size_t i = 0; i < 10; ++i)
            CHECK(Near(spot[i] / spot[0], in ? inside[i] : outside[i], 0.006f)); // Those are rounded.
        // Its middle after across and down.
        CHECK(Near(spot[0] * spot[0], in ? 0.0139f : 0.0218f, 0.0001f));
        for (const std::uint32_t size : {SMALL, 384u, 512u, 3 * SMALL})
        {
            REQUIRE(SetGlow(blur, eye, size));
            float all = blur.middle, wide = 0;
            for (std::uint32_t i = 0; i < blur.count; ++i)
            {
                all += 2 * blur.pairs[i][1];
                wide += 2 * blur.pairs[i][1] * blur.pairs[i][0] * blur.pairs[i][0];
            }
            CHECK(Near(all, 1));
            CHECK(Near(std::sqrt(wide) * SMALL, in ? 3.1f : 2.6f, 0.25f)); // How wide it lies on the screen.
        }
        blur.middle = 7;
        CHECK(!SetGlow(blur, eye, SMALL - 1));
        CHECK(!SetGlow(blur, eye, 3 * SMALL + 1));
        CHECK_EQ(blur.middle, 7.0f);
    }
}

TEST_CASE("The nine points are 0.9 together, spread over their share of the picture")
{
    Blur older, hit;
    SetOlderBlur(older);
    SetHitBlur(hit);
    float all = older.middle;
    for (std::uint32_t i = 0; i < older.count; ++i)
        all += 2 * older.pairs[i][1];
    CHECK(Near(all, 0.9f));
    CHECK(Near(older.pairs[3][0], 0.0267f));
    CHECK(Near(hit.pairs[0][0], 0.0022f));
    CHECK_EQ(hit.Down().way[1], 1.0f);
    CHECK_EQ(hit.Down().way[0], 0.0f);
    CHECK_EQ(hit.Down().Across().way[0], 1.0f);
}

TEST_CASE("The glow of a vampire in the sun")
{
    BrightPartNumbers numbers;
    SetBrightPart(numbers, INSIDE, 2);
    CHECK(Near(numbers.limit, 0.1125f));
    CHECK(Near(numbers.times, 4.5f));
    CHECK(Near(Rise(1, true, 0.25f), 1.25f));
    CHECK(Near(Rise(1.9f, true, 0.25f), 2));
    CHECK(Near(Rise(2.9f, true, 0.25f, 3), 3));
    CHECK(Near(Rise(1.1f, false, 0.25f), 1));
}

TEST_CASE("A hit takes the larger shift and the new blur, and goes down in a straight line")
{
    Hit hit;
    CHECK(!hit.On());
    hit.Take(BY_WEAPON);
    hit.Pass(0.1f);
    CHECK(Near(hit.shift, 0.003f));
    CHECK(Near(hit.blur, 0.95f));
    hit.Take(BLOCKED);
    CHECK(Near(hit.shift, 0.003f));
    CHECK(Near(hit.blur, 0.3f));
    hit.Take(PAIN);
    CHECK(Near(hit.shift, 0.0075f));
    hit.Pass(0.5f);
    CHECK_EQ(hit.shift, 0.0f);
    CHECK(hit.On());
    hit.Pass(2);
    CHECK(!hit.On());

    CHECK(Near(HitByExplosion(0).shift, 0.025f));
    CHECK(Near(HitByExplosion(2500).shift, 0.0128f));
    CHECK(Near(HitByExplosion(2500).blur, 1.16f, 0.006f));
    CHECK(Near(HitByExplosion(5000).shift, 0.0005f));
    CHECK(Near(HitByExplosion(5000).blur, 0.91f));
    CHECK(!HitByExplosion(5001).On());

    HitNumbers numbers;
    SetHit(numbers, BY_WEAPON, 0);
    CHECK(Near(numbers.shift[0], 0) && Near(numbers.shift[1], 0.005f));
    SetHit(numbers, BY_WEAPON, 90);
    CHECK(Near(numbers.shift[0], 0.005f) && Near(numbers.shift[1], 0));
    CHECK_EQ(numbers.blur, 1.0f);
}
