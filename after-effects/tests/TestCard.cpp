// The steps on a graphics card, with made-up pictures. Without a card everything passes, unless SEPTIM_CARD is set.
#include "CardTest.h"
#include "Steps.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <limits>

using namespace septim::after_effects;
using namespace made;
using steps::Step;

namespace
{
// All of one colour.
card::Picture Plain(std::uint32_t width, std::uint32_t height, Four colour)
{
    std::vector<float> four;
    for (std::uint32_t i = 0; i < width * height; ++i)
        four.insert(four.end(), colour.begin(), colour.end());
    return steps::PictureOf(width, height, four);
}

struct Seen
{
    std::uint32_t width = 0;
    std::vector<float> four;
    bool good = false;
    Four At(std::uint32_t x, std::uint32_t y) const
    {
        const std::size_t i = 4 * (std::size_t{y} * width + x);
        return {four.at(i), four.at(i + 1), four.at(i + 2), four.at(i + 3)};
    }
};

template <class T>
Seen Draw(card::Card& card, std::uint32_t width, std::uint32_t height, const char* pixel, const T& numbers,
          const std::vector<const card::Picture*>& pictures)
{
    std::string error;
    const Step step(pixel, numbers, pictures);
    Seen seen;
    seen.width = width;
    seen.four = steps::Floats(steps::Draw(card, width, height, step, error));
    seen.good = !seen.four.empty();
    if (!seen.good)
        std::printf("%s\n", error.c_str());
    return seen;
}

bool Close(const Four& a, const Three& b, float room = 0.002f)
{
    return made::Close(a[0], b[0], room) && made::Close(a[1], b[1], room) && made::Close(a[2], b[2], room);
}
} // namespace

TEST_CASE("Night sight adds the colours up, and is cut at 1")
{
    card::Card* const card = Here();
    if (!card)
        return;
    const struct
    {
        Four from;
        std::array<float, 3> to;
    } tries[] = {{{0.2f, 0.2f, 0.2f, 1}, {0.126f, 0.3f, 0.468f}},
                 {{0, 1, 0, 1}, {0.21f, 0.5f, 0.78f}},
                 {{0.5f, 0.5f, 0.5f, 1}, {0.315f, 0.75f, 1}},
                 {{9, 9, 9, 1}, {1, 1, 1}}};
    for (const auto& t : tries)
    {
        const card::Picture p = Plain(4, 4, t.from);
        const Seen s = Draw(*card, 4, 4, "night_sight.frag", Where(4, 4), {&p});
        REQUIRE(s.good);
        CHECK(Close(s.At(0, 0), t.to));
        CHECK(Close(s.At(3, 3), t.to));
    }
}

TEST_CASE(
    "Making a picture smaller takes the mean of all that goes in, also when it does not fit a whole number of times")
{
    card::Card* const card = Here();
    if (!card)
        return;
    const struct
    {
        std::uint32_t width, height, across, down;
    } tries[] = {{64, 32, 16, 16}, {50, 27, 16, 16}, {67, 41, 7, 5}, {16, 16, 1, 1}, {5, 3, 8, 8}};
    for (const auto& t : tries)
    {
        std::vector<float> from;
        for (std::uint32_t i = 0; i < t.width * t.height; ++i)
        {
            const float x = static_cast<float>(i * 7919 % 101) / 100;
            from.insert(from.end(), {x, i == 100 ? 1000.0f : 0.0f, 1, 1});
        }
        const card::Picture p = steps::PictureOf(t.width, t.height, from);
        const Seen s = Draw(*card, t.across, t.down, "smaller.frag", Where(t.across, t.down), {&p});
        REQUIRE(s.good);
        const double wide = static_cast<double>(t.width) / t.across, high = static_cast<double>(t.height) / t.down;
        for (std::uint32_t y = 0; y < t.down; ++y)
            for (std::uint32_t x = 0; x < t.across; ++x)
            {
                double want[2] = {}, parts = 0;
                for (std::uint32_t j = 0; j < t.height; ++j)
                    for (std::uint32_t i = 0; i < t.width; ++i)
                    {
                        const double a = std::min<double>(i + 1, (x + 1) * wide) - std::max<double>(i, x * wide),
                                     b = std::min<double>(j + 1, (y + 1) * high) - std::max<double>(j, y * high);
                        if (a <= 0 || b <= 0)
                            continue;
                        for (std::size_t k = 0; k < 2; ++k)
                            want[k] += a * b * from[4 * (j * t.width + i) + k];
                        parts += a * b;
                    }
                const Four got = s.At(x, y);
                CHECK(Close(got[0], static_cast<float>(want[0] / parts), 0.006f));
                // One very bright pixel: it is not lost, and it counts once.
                CHECK(Close(got[1], static_cast<float>(want[1] / parts), 0.006f * 1000 / static_cast<float>(parts)));
                CHECK(Close(got[2], 1));
            }
    }
}

TEST_CASE("The average moves, is held between 0.01 and 1, and never keeps what is no number")
{
    card::Card* const card = Here();
    if (!card)
        return;
    const float none = std::numeric_limits<float>::quiet_NaN(), endless = std::numeric_limits<float>::infinity();
    const struct
    {
        float left;
        Four now, was;
        std::array<float, 3> to;
    } tries[] = {{0, {0.2f, 0.3f, 0.4f, 1}, {9, 9, 9, 1}, {0.2f, 0.3f, 0.4f}}, // The first picture.
                 {0.7f, {0.4f, 0, 0.2f, 1}, {0.2f, 0.5f, 0.2f, 1}, {0.26f, 0.35f, 0.2f}},
                 {0, {2, 1, 0.5f, 1}, {0, 0, 0, 1}, {0.873f, 0.436f, 0.218f}},
                 {0, {0.003f, 0, 0, 1}, {0, 0, 0, 1}, {0.01f, 0, 0}},
                 {0, {0, 0, 0, 1}, {0, 0, 0, 1}, {0, 0, 0}},
                 {0.5f, {none, 0.1f, 0.1f, 1}, {0.2f, 0.5f, 0.2f, 1}, {0.2f, 0.5f, 0.2f}},
                 {0.5f, {endless, 0.1f, 0.1f, 1}, {0.2f, 0.5f, 0.2f, 1}, {0.2f, 0.5f, 0.2f}},
                 {0, {none, 0.1f, 0.1f, 1}, {none, none, none, 1}, {0, 0, 0}}};
    for (const auto& t : tries)
    {
        const card::Picture now = Plain(1, 1, t.now), was = Plain(1, 1, t.was);
        AverageNumbers numbers;
        numbers.left = t.left;
        const Seen s = Draw(*card, 1, 1, "average.frag", numbers, {&now, &was});
        REQUIRE(s.good);
        CHECK(Close(s.At(0, 0), t.to, 0.001f));
    }
}

TEST_CASE("How long the average may be is a number of the game, and 1 without it")
{
    card::Card* const card = Here();
    if (!card)
        return;
    CHECK(Close(AverageNumbers().longest, 1, 0));
    const struct
    {
        Three small;
        float longest, sum, factor;
    } tries[] = {
        {{1, 1, 1}, 1, 1.7321f, 0.6928f},    {{1, 1, 1}, 0, 1.7321f, 0.6928f},    {{1, 1, 1}, -3, 1.7321f, 0.6928f},
        {{1, 1, 1}, 1.1f, 1.9053f, 0.6298f}, {{1, 1, 1}, 1.3f, 2.2517f, 0.5329f}, {{1, 1, 1}, 2, 3, 0.4f},
        {{3, 0, 0}, 1.2f, 1.2f, 1},          {{0.2f, 0.2f, 0.2f}, 1.1f, 0.6f, 1}, {{0, 0, 0}, 1.1f, 0, 1},
        {{1, 1, 1}, 0.1f, 0.1732f, 1},       {{9, 9, 9}, 10, 17.3205f, 0.0693f},  {{0.003f, 0, 0}, 1.1f, 0.01f, 1}};
    const card::Picture picture = Plain(4, 4, {1, 0.5f, 0.25f, 1}), was = Plain(1, 1, {9, 9, 9, 1});
    for (const auto& t : tries)
    {
        const card::Picture now = Plain(1, 1, {t.small[0], t.small[1], t.small[2], 1});
        AverageNumbers numbers;
        numbers.longest = t.longest;
        const Seen average = Draw(*card, 1, 1, "average.frag", numbers, {&now, &was});
        REQUIRE(average.good);
        const Four a = average.At(0, 0);
        CHECK(Close(a[0] + a[1] + a[2], t.sum, 0.0002f));
        // The colour stays.
        const float all = t.small[0] + t.small[1] + t.small[2], part = all > 0 ? t.sum / all : 0;
        CHECK(Close(a, {t.small[0] * part, t.small[1] * part, t.small[2] * part}, 0.0002f));

        const card::Picture used = Plain(1, 1, a);
        BrightnessNumbers brightness;
        brightness.where = Where(4, 4);
        brightness.upTo = OUTSIDE.upTo;
        const Seen s = Draw(*card, 4, 4, "brightness.frag", brightness, {&picture, &used});
        REQUIRE(s.good);
        CHECK(Close(s.At(1, 2), {t.factor, 0.5f * t.factor, 0.25f * t.factor}, 0.0002f));
    }
}

TEST_CASE("The average of a picture of more pixels is their mean, and nothing beside its corner is read")
{
    card::Card* const card = Here();
    if (!card)
        return;
    for (const std::uint32_t size : {1u, 3u, 16u})
    {
        // The last pixel of an odd size is read alone, and a card may take what lies beside it times 0.
        const float none = size % 2 == 0 ? std::numeric_limits<float>::quiet_NaN() : 99.0f;
        std::vector<float> four;
        float sum = 0;
        for (std::uint32_t y = 0; y < 40; ++y)
            for (std::uint32_t x = 0; x < 40; ++x)
            {
                const float some = x < size && y < size ? static_cast<float>((y * size + x) * 7919 % 101) / 200 : none;
                sum += x < size && y < size ? some : 0;
                four.insert(four.end(), {some, some, 0.25f, 1});
            }
        const card::Picture now = steps::PictureOf(40, 40, four), was = Plain(1, 1, {9, 9, 9, 1});
        AverageNumbers numbers;
        numbers.size = static_cast<float>(size);
        const Seen s = Draw(*card, 1, 1, "average.frag", numbers, {&now, &was});
        REQUIRE(s.good);
        const float mean = sum / static_cast<float>(size * size);
        CHECK(Close(s.At(0, 0), {mean, mean, 0.25f}));
    }
}

TEST_CASE("Brightness makes a picture darker, never brighter, and the glow comes on top")
{
    card::Card* const card = Here();
    if (!card)
        return;
    const card::Picture picture = Plain(4, 4, {0.5f, 1, 3, 1}), glow = Plain(2, 2, {0.5f, 0, -1, 1});
    const struct
    {
        float grey, upTo, factor;
    } tries[] = {{0.1f, 1.2f, 1}, {0.4f, 1.2f, 1}, {0.5f, 1.2f, 0.8f}, {0.5f, 1, 0.6667f}, {0.57735f, 1, 0.5774f}};
    for (const auto& t : tries)
    {
        const card::Picture average = Plain(1, 1, {t.grey, t.grey, t.grey, 1});
        BrightnessNumbers numbers;
        numbers.where = Where(4, 4);
        numbers.upTo = t.upTo;
        const Seen without = Draw(*card, 4, 4, "brightness.frag", numbers, {&picture, &average}),
                   with = Draw(*card, 4, 4, "brightness_glow.frag", numbers, {&picture, &average, &glow});
        REQUIRE(without.good && with.good);
        CHECK(Close(without.At(1, 2), {0.5f * t.factor, t.factor, 1}));
        CHECK(Close(with.At(1, 2), {0.5f * t.factor + 0.25f / std::max(3 * t.grey, t.upTo), t.factor, 1}));
    }
}

TEST_CASE("The bright parts of both glows")
{
    card::Card* const card = Here();
    if (!card)
        return;
    const card::Picture picture = Plain(2, 2, {0.3f, 0.5f, 4, 1});
    BrightPartNumbers numbers;
    numbers.where = Where(2, 2);
    SetBrightPart(numbers, OUTSIDE);
    const Seen outside = Draw(*card, 2, 2, "bright_part.frag", numbers, {&picture});
    SetBrightPart(numbers, INSIDE);
    const Seen inside = Draw(*card, 2, 2, "bright_part.frag", numbers, {&picture});
    REQUIRE(outside.good && inside.good);
    CHECK(Close(outside.At(1, 1), {0, 0.225f, 5.475f}));
    CHECK(Close(inside.At(1, 1), {0.169f, 0.619f, 8.494f}));

    const struct
    {
        float grey, alpha, more, to;
    } tries[] = {
        {0.25f, 1, 1, 0.0677f}, {0.5f, 1, 1, 0.225f}, {2, 1, 1, 0.9f}, {0.5f, 0, 1, 0.125f}, {0.5f, 1, 2, 0.7f}};
    for (const auto& t : tries)
    {
        const card::Picture grey = Plain(2, 2, {t.grey, t.grey, t.grey, t.alpha});
        OlderBrightPartNumbers older;
        older.where = Where(2, 2);
        older.more = t.more;
        const Seen s = Draw(*card, 2, 2, "older_bright_part.frag", older, {&grey});
        REQUIRE(s.good);
        CHECK(Close(s.At(0, 0), {t.to, t.to, t.to}));
    }
}

TEST_CASE("A blur goes one way at a time, and holds on to the edge")
{
    card::Card* const card = Here();
    if (!card)
        return;
    std::vector<float> dots(4 * 64 * 64, 0.0f);
    dots[4 * (30 * 64 + 20)] = 1;
    const card::Picture dot = steps::PictureOf(64, 64, dots), white = Plain(64, 64, {1, 1, 1, 1});
    Blur blur;
    REQUIRE(SetGlow(blur, OUTSIDE));
    for (std::uint32_t i = 0; i < blur.count; ++i)
        blur.pairs[i][0] *= SMALL / 64.0f; // As far in pixels, in this smaller picture.
    blur.where = Where(64, 64);
    const Seen across = Draw(*card, 64, 64, "blur.frag", blur.Across(), {&dot}),
               down = Draw(*card, 64, 64, "blur.frag", blur.Down(), {&dot});
    REQUIRE(across.good && down.good);
    for (const std::uint32_t far : {0u, 1u, 2u, 5u, 8u})
        for (const bool back : {false, true})
        {
            const std::uint32_t x = back ? 20 - far : 20 + far, y = back ? 30 - far : 30 + far;
            const float bell[] = {1, 0.94f, 0.77f, 0, 0, 0.18f, 0, 0, 0.01f};
            CHECK(Close(across.At(x, 30)[0], blur.middle * bell[far], 0.0015f));
            CHECK(Close(down.At(20, y)[0], blur.middle * bell[far], 0.0015f));
        }
    CHECK_EQ(across.At(20, 31)[0], 0.0f);
    CHECK_EQ(down.At(21, 30)[0], 0.0f);

    SetOlderBlur(blur);
    const Seen edge = Draw(*card, 64, 64, "blur.frag", blur.Across(), {&white});
    REQUIRE(edge.good);
    CHECK(Close(edge.At(0, 0), {0.9f, 0.9f, 0.9f}));
    CHECK(Close(edge.At(63, 63), {0.9f, 0.9f, 0.9f}));
}

TEST_CASE("After a hit the picture is double, and blurred toward the edges")
{
    card::Card* const card = Here();
    if (!card)
        return;
    // Red tells the place across, green the place down.
    constexpr std::uint32_t WIDE = 64, HIGH = 32;
    std::vector<float> places;
    for (std::uint32_t y = 0; y < HIGH; ++y)
        for (std::uint32_t x = 0; x < WIDE; ++x)
            places.insert(places.end(), {x == 40 ? 1.0f : 0.0f, y == 10 ? 1.0f : 0.0f, 0, 1});
    const card::Picture picture = steps::PictureOf(WIDE, HIGH, places), blurred = Plain(8, 8, {0, 0, 1, 1});
    HitNumbers numbers;
    numbers.where = Where(WIDE, HIGH);
    Hit hit;
    hit.shift = 4.0f / WIDE;
    SetHit(numbers, hit, 90);
    const Seen across = Draw(*card, WIDE, HIGH, "hit.frag", numbers, {&picture, &blurred});
    hit.shift = 4.0f / HIGH;
    SetHit(numbers, hit, 0);
    const Seen down = Draw(*card, WIDE, HIGH, "hit.frag", numbers, {&picture, &blurred});
    REQUIRE(across.good && down.good);
    for (const std::uint32_t x : {35u, 36u, 40u, 44u, 45u})
        CHECK(Close(across.At(x, 20)[0], x == 36 || x == 44 ? 0.5f : 0));
    for (const std::uint32_t y : {5u, 6u, 10u, 14u, 15u})
        CHECK(Close(down.At(20, y)[1], y == 6 || y == 14 ? 0.5f : 0));
    CHECK(Close(across.At(0, 0)[2], 0));

    // By the distance to the middle, whatever the shape of the picture.
    hit.shift = 0;
    for (const float blur : {0.3f, 1.0f, 1.5f})
    {
        hit.blur = blur;
        SetHit(numbers, hit, 0);
        const Seen s = Draw(*card, WIDE, HIGH, "hit.frag", numbers, {&picture, &blurred});
        REQUIRE(s.good);
        CHECK(Close(s.At(32, 16)[2], 0, 0.03f));
        CHECK(Close(s.At(63, 16)[2], blur / 2, 0.02f));
        CHECK(Close(s.At(32, 31)[2], blur / 2, 0.03f));
        CHECK(Close(s.At(63, 31)[2], std::min(0.7071f * blur, 1.0f), 0.03f));
    }
}

TEST_CASE("The older glow is added, and the world behind a menu turns brown")
{
    card::Card* const card = Here();
    if (!card)
        return;
    const card::Picture picture = Plain(4, 4, {0.25f, 0.5f, 0.9f, 1}), glow = Plain(2, 2, {0.1f, 0, 0.3f, 1});
    const Seen added = Draw(*card, 4, 4, "older_glow.frag", Where(4, 4), {&picture, &glow});
    REQUIRE(added.good);
    CHECK(Close(added.At(2, 2), {0.35f, 0.5f, 1}));

    const card::Picture black = Plain(4, 4, {0, 0, 0, 1}), white = Plain(4, 4, {1, 1, 1, 1});
    MenuNumbers numbers;
    numbers.where = Where(4, 4);
    const Seen dark = Draw(*card, 4, 4, "menu.frag", numbers, {&black}),
               light = Draw(*card, 4, 4, "menu.frag", numbers, {&white});
    numbers.share = 0.5f;
    const Seen half = Draw(*card, 4, 4, "menu.frag", numbers, {&picture});
    numbers.share = 0;
    const Seen none = Draw(*card, 4, 4, "menu.frag", numbers, {&picture});
    REQUIRE(dark.good && light.good && half.good && none.good);
    CHECK(Close(dark.At(1, 1), {0.22f, 0.136f, 0}));
    CHECK(Close(light.At(1, 1), {1, 1, 0.95f}));
    const float grey = 0.299f * 0.25f + 0.587f * 0.5f + 0.114f * 0.9f;
    CHECK(Close(half.At(1, 1), {(0.25f + grey + 0.22f) / 2, (0.5f + grey + 0.136f) / 2, (0.9f + grey - 0.05f) / 2}));
    CHECK(Close(none.At(1, 1), {0.25f, 0.5f, 0.9f}));
}

TEST_CASE("The local map: ground on paper, with brown lines where the picture jumps")
{
    card::Card* const card = Here();
    if (!card)
        return;
    const card::Picture picture = Plain(8, 8, {0.8f, 0.4f, 0, 1}), paper = Plain(4, 4, {0.9f, 0.83f, 0.72f, 1});
    const std::array<float, 3> ground = {0.875f, 0.7225f, 0.54f}, brown = {0.459f, 0.231f, 0.129f};
    const struct
    {
        float step, alpha, solid;
        bool down;
    } tries[] = {{0.05f, 1, 0.022f, false},
                 {0.1f, 1, 0.088f, false},
                 {0.2f, 1, 0.352f, true},
                 {0.9f, 1, 0.5f, false},
                 {0, 0, 0.1f, false}};
    for (const auto& t : tries)
    {
        std::vector<float> four;
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
            {
                const bool far = (t.down ? y : x) >= 4;
                const float grey = far ? t.step : 0;
                four.insert(four.end(), {grey, grey, grey, far ? t.alpha : 1});
            }
        const card::Picture lines = steps::PictureOf(8, 8, four);
        const Seen s = Draw(*card, 8, 8, "local_map.frag", Where(8, 8), {&picture, &lines, &paper});
        REQUIRE(s.good);
        std::array<float, 3> want;
        for (std::size_t k = 0; k < 3; ++k)
            want[k] = ground[k] * (1 - t.solid) + brown[k] * t.solid;
        for (const std::uint32_t at : {3u, 4u})
            CHECK(Close(t.down ? s.At(6, at) : s.At(at, 6), want));
        for (const std::uint32_t at : {0u, 2u, 5u, 7u}) // The edge of the picture is no line.
            CHECK(Close(t.down ? s.At(0, at) : s.At(at, 0), ground));
    }
}
