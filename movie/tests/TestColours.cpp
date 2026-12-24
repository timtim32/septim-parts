#include "Check.h"
#include "Colours.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace septim::movie;

namespace
{

struct Picture
{
    int width, height, wide, high; // The last two of the colours.
    std::vector<std::uint8_t> brightness, blue, red;

    Picture(int w, int h)
        : width(w), height(h), wide((w + 1) / 2), high((h + 1) / 2), brightness(static_cast<std::size_t>(w * h), 126),
          blue(static_cast<std::size_t>(wide * high), 128), red(blue)
    {
    }
    Planes Get() const { return {width, height, brightness.data(), blue.data(), red.data(), width, wide, wide}; }
};

std::vector<std::uint8_t> Converted(const Picture& picture, const ColourMatrix& matrix = {})
{
    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(picture.width * picture.height * 4));
    Colours colours;
    colours.Convert(picture.Get(), matrix, pixels.data(), picture.width * 4);
    return pixels;
}
} // namespace

TEST_CASE("colours: known ones")
{
    struct Known
    {
        std::uint8_t brightness, blue, red;
        int r, g, b;
    };
    // The bars of BT.601: black, white, red, green, blue, and values outside the range.
    const Known all[] = {{16, 128, 128, 0, 0, 0},  {235, 128, 128, 255, 255, 255}, {81, 90, 240, 254, 0, 0},
                         {145, 54, 34, 0, 255, 1}, {41, 240, 110, 0, 0, 255},      {126, 128, 128, 128, 128, 128},
                         {0, 128, 128, 0, 0, 0},   {255, 128, 128, 255, 255, 255}, {255, 255, 255, 255, 125, 255}};
    for (const Known& k : all)
    {
        Picture p(5, 3);
        std::fill(p.brightness.begin(), p.brightness.end(), k.brightness);
        std::fill(p.blue.begin(), p.blue.end(), k.blue);
        std::fill(p.red.begin(), p.red.end(), k.red);
        const std::vector<std::uint8_t> pixels = Converted(p);
        for (std::size_t i = 0; i < pixels.size(); i += 4)
        {
            CHECK(std::abs(pixels[i] - k.b) <= 1 && std::abs(pixels[i + 1] - k.g) <= 1);
            CHECK(std::abs(pixels[i + 2] - k.r) <= 1 && pixels[i + 3] == 255);
        }
    }
}

TEST_CASE("colours: random pictures against the plainest way, of any size")
{
    std::uint64_t state = 3;
    const auto roll = [&state]
    {
        state = state * 6364136223846793005u + 1442695040888963407u;
        return static_cast<std::uint8_t>(state >> 40);
    };
    const ColourMatrix full{0, 1, 1.402, 1.772, -0.344, -0.714};
    int most = 0;
    for (int turn = 0; turn < 62; ++turn)
    {
        // The last two are wider than what is done at a time.
        Picture p(turn < 60 ? 1 + turn % 9 * (turn % 4 + 1) : 100 + turn, 1 + turn % 7);
        for (auto* list : {&p.brightness, &p.blue, &p.red})
            std::generate(list->begin(), list->end(), roll);
        const ColourMatrix m = turn % 2 ? full : ColourMatrix();
        // Rows that are further apart than they are long: nothing may be written in between.
        const int rowBytes = p.width * 4 + 12;
        std::vector<std::uint8_t> pixels(static_cast<std::size_t>(rowBytes * p.height), 0xCD);
        Colours colours;
        colours.Convert(p.Get(), m, pixels.data(), rowBytes);
        const auto between = [&p](const std::vector<std::uint8_t>& samples, int x, int y)
        {
            double sum = 0;
            for (int i = 0; i < 4; ++i)
            {
                const int far = x % 2 ? 1 : -1, low = y % 2 ? 1 : -1;
                const int sx = std::clamp(x / 2 + (i & 1 ? far : 0), 0, p.wide - 1);
                const int sy = std::clamp(y / 2 + (i & 2 ? low : 0), 0, p.high - 1);
                sum +=
                    samples[static_cast<std::size_t>(sy * p.wide + sx)] * (i & 1 ? 0.25 : 0.75) * (i & 2 ? 0.25 : 0.75);
            }
            return sum - 128;
        };
        for (int y = 0; y < p.height; ++y)
        {
            for (int x = 0; x < p.width; ++x)
            {
                const double light = m.scale * (p.brightness[static_cast<std::size_t>(y * p.width + x)] - m.black);
                const double b = between(p.blue, x, y), r = between(p.red, x, y);
                const double expected[3] = {light + m.blueFromBlue * b,
                                            light + m.greenFromBlue * b + m.greenFromRed * r, light + m.redFromRed * r};
                const std::uint8_t* got = &pixels[static_cast<std::size_t>(y * rowBytes + x * 4)];
                for (int i = 0; i < 3; ++i)
                {
                    const int e = static_cast<int>(std::lround(std::clamp(expected[i], 0.0, 255.0)));
                    most = std::max(most, std::abs(e - got[i]));
                }
                CHECK_EQ(static_cast<int>(got[3]), 255);
            }
            for (int i = p.width * 4; i < rowBytes; ++i)
                CHECK_EQ(static_cast<int>(pixels[static_cast<std::size_t>(y * rowBytes + i)]), 0xCD);
        }
    }
    CHECK(most <= 1);
}

TEST_CASE("colours: an edge has no steps of two pixels")
{
    // The same brightness everywhere and red that begins halfway: it rises over four pixels, each a step further.
    Picture p(16, 8);
    for (int i = 0; i < p.wide * p.high; ++i)
        p.red[static_cast<std::size_t>(i)] = i % p.wide < 4 ? 128 : 200;
    const std::vector<std::uint8_t> pixels = Converted(p);
    const auto redAt = [&](int x) { return static_cast<int>(pixels[static_cast<std::size_t>(4 * 16 + x) * 4 + 2]); };
    CHECK_EQ(redAt(6), redAt(0));
    CHECK(redAt(6) < redAt(7) && redAt(7) < redAt(8) && redAt(8) < redAt(9));
    CHECK_EQ(redAt(9), redAt(15));
}

TEST_CASE("colours: how long a picture takes")
{
    Picture p(1280, 720);
    std::vector<std::uint8_t> pixels(1280 * 720 * 4);
    Colours colours;
    double best = 1e9;
    for (int i = 0; i < 30; ++i)
    {
        const auto start = std::chrono::steady_clock::now();
        colours.Convert(p.Get(), {}, pixels.data(), 1280 * 4);
        const std::chrono::duration<double, std::milli> time = std::chrono::steady_clock::now() - start;
        best = std::min(best, time.count());
    }
    std::printf("  1280x720: %.2f ms\n", best); // Only told: a busy computer says nothing about the code.
    CHECK_EQ(static_cast<int>(pixels[0]), 128);
}
