// What the program gives to the shaders, without a graphics card.
#include "Check.h"
#include "septim/water/Water.h"

#include <cmath>
#include <cstring>
#include <vector>

using namespace septim::water;

namespace
{
std::vector<float> RowsOf(const Wind& wind)
{
    std::vector<float> rows(4 * WAVE_ROWS);
    WaveRows(wind, reinterpret_cast<float(*)[4]>(rows.data()));
    return rows;
}

// How strong all waves together are that run this way.
double Strong(const std::vector<float>& rows, float x, float y)
{
    double sum = 0;
    for (std::uint32_t i = 0; i < 2 * WAVE_ROWS; ++i)
    {
        const float across = static_cast<float>(i / 2 % (MOST_WAVES + 1)) * (i % 2 ? -1.0f : 1.0f);
        const float up = static_cast<float>(i / 2 / (MOST_WAVES + 1)) - static_cast<float>(MOST_WAVES);
        if (across * x + up * y > 0)
            sum += std::hypot(rows[2 * i], rows[2 * i + 1]);
    }
    return sum;
}
} // namespace

TEST_CASE("waves run with the wind and never against it")
{
    const std::vector<float> east = RowsOf({5, 90, 0.15f}), north = RowsOf({5, 0, 0.15f});
    CHECK(Strong(east, 1, 0) > 0);
    CHECK_EQ(Strong(east, -1, 0), 0.0);
    CHECK(Strong(north, 0, 1) > 0);
    CHECK_EQ(Strong(north, 0, -1), 0.0);
}

TEST_CASE("no wind makes no waves, and more height higher ones")
{
    for (const float value : RowsOf({0, 100, 1}))
        CHECK_EQ(value, 0.0f);
    const std::vector<float> low = RowsOf({9, 35, 1}), high = RowsOf({9, 35, 4});
    float most = 0;
    for (std::size_t i = 0; i < low.size(); ++i)
    {
        most = std::fmax(most, std::fabs(low[i]));
        CHECK(std::fabs(high[i] - 2 * low[i]) <= 1e-5f * std::fabs(high[i]));
    }
    CHECK(most > 0);
    CHECK(std::memcmp(low.data(), RowsOf({9, 35, 1}).data(), low.size() * sizeof(float)) == 0);
}

TEST_CASE("waves go by time, and with half the pace half as fast")
{
    WaveTime fine, coarse, slow;
    for (int i = 0; i < 2000; ++i)
        fine.Go(0.005, 0.7f);
    for (int i = 0; i < 300; ++i)
        coarse.Go(1.0 / 30, 0.7f);
    slow.Go(20, 0.35f);
    CHECK(std::fabs(fine.Now() - 10 / 32300.0f) < 1e-8f);
    CHECK(std::fabs(coarse.Now() - fine.Now()) < 1e-8f);
    CHECK(std::fabs(slow.Now() - fine.Now()) < 1e-8f);
    for (int i = 0; i < 100; ++i)
    {
        fine.Go(1234.5, 0.7f);
        CHECK(fine.Now() >= 0 && fine.Now() < 1);
    }
}

TEST_CASE("rings take as many steps at 30 as at 200 pictures a second")
{
    for (const int rate : {30, 60, 200})
    {
        StepTime time(RAIN_STEPS);
        std::uint32_t steps = 0;
        for (int i = 0; i < 10 * rate; ++i)
            steps += time.Go(1.0 / rate);
        CHECK(steps >= 399 && steps <= 400);
    }
    StepTime late(RAIN_STEPS);
    CHECK_EQ(late.Go(60), MOST_STEPS); // The game stood still.
    CHECK(late.Go(0) <= 1);
    CHECK_EQ(late.Go(-1), 0u);
}

TEST_CASE("so many drops fall as it rains")
{
    Rain rain;
    Press drops[MOST_DROPS_IN_STEP];
    std::uint32_t count = 0, left = 0;
    for (int i = 0; i < 400; ++i)
    {
        const std::uint32_t now = rain.Step(150, drops);
        for (std::uint32_t k = 0; k < now; ++k)
        {
            CHECK(drops[k].from[0] >= 0 && drops[k].from[0] < 256 && drops[k].from[1] >= 0 && drops[k].from[1] < 256);
            CHECK(drops[k].from[0] == drops[k].to[0] && drops[k].from[1] == drops[k].to[1]);
            left += drops[k].from[0] < 128;
        }
        count += now;
    }
    CHECK_EQ(count, 1500u);
    CHECK(left > 650 && left < 850);
    CHECK_EQ(rain.Step(1e9f, drops), MOST_DROPS_IN_STEP);
}

TEST_CASE("who wades is always in the middle of the sheet, and presses over the last half of the way")
{
    Wader wader;
    Press line;
    float moved[2];
    CHECK(!wader.Go(100, 50, line, moved)); // Somebody new.
    CHECK_EQ(moved[0], 256.0f);
    CHECK(!wader.Go(100, 50, line, moved)); // Stands still.
    CHECK(moved[0] == 0 && moved[1] == 0);

    double x = 100, y = 50, all = 0;
    for (int i = 0; i < 100; ++i)
    {
        x += 6.8; // 1.7 dots, and 1 down.
        y -= 4;
        CHECK(wader.Go(x, y, line, moved));
        CHECK(wader.Middle(0) == x && wader.Middle(1) == y);
        CHECK(std::fabs(moved[0] - 1.7f) < 1e-5f && std::fabs(moved[1] + 1) < 1e-5f);
        CHECK(line.to[0] == 128 && line.to[1] == 128);
        CHECK(std::fabs(line.from[0] - 127.15f) < 1e-4f && std::fabs(line.from[1] - 128.5f) < 1e-4f);
        all += static_cast<double>(moved[0]);
    }
    CHECK(std::fabs(all - 170) < 1e-3);

    CHECK(wader.Go(x + 0.4, y, line, moved)); // A tenth of a dot: still long enough to press.
    CHECK(std::fabs(line.from[0] - (128 - SHORTEST_LINE)) < 1e-4f && line.from[1] == 128);
    x += 0.4;
    const double root = std::sqrt(0.5); // At a slant each of the two parts is long enough, so the strip is longer.
    CHECK(wader.Go(x - 0.4 * root, y + 0.4 * root, line, moved));
    CHECK(std::fabs(line.from[0] - (128 + SHORTEST_LINE)) < 1e-4f);
    CHECK(std::fabs(line.from[1] - (128 - SHORTEST_LINE)) < 1e-4f);
    x -= 0.4 * root;
    y += 0.4 * root;
    CHECK(wader.Go(x + 0.2, y - 0.4, line, moved)); // The larger part counts, the other goes along.
    CHECK(std::fabs(line.from[0] - (128 - SHORTEST_LINE / 2)) < 1e-4f);
    CHECK(std::fabs(line.from[1] - (128 + SHORTEST_LINE)) < 1e-4f);

    CHECK(!wader.Go(1e6, 50, line, moved)); // Through a door: no line across the water.
    CHECK_EQ(moved[0], 256.0f);
}

TEST_CASE("the steps of a slow picture each take their part of the way")
{
    Wader wader;
    Press line;
    float moved[2];
    wader.Go(1000, 0, line, moved);
    for (std::uint32_t left = 3; left > 0; --left)
    {
        CHECK(wader.Go(1024, -12, line, moved, left)); // 6 dots and 3.
        CHECK(std::fabs(moved[0] - 2) < 1e-5f && std::fabs(moved[1] + 1) < 1e-5f);
        CHECK(std::fabs(line.from[0] - 127) < 1e-4f && std::fabs(line.from[1] - 128.5f) < 1e-4f);
    }
    CHECK(wader.Middle(0) == 1024 && wader.Middle(1) == -12);
    // Far away at once they are there with the first step, however many there are.
    CHECK(!wader.Go(2000, -12, line, moved, 8));
    CHECK(wader.Middle(0) == 2000 && moved[0] == 256);
    CHECK(!wader.Go(2000, -12, line, moved, 7));
    CHECK(moved[0] == 0 && moved[1] == 0);
    CHECK(wader.Go(2004, -12, line, moved, 0)); // As with 1.
    CHECK_EQ(wader.Middle(0), 2004.0);
}
