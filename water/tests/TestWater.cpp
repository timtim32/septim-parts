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

TEST_CASE("the sheet goes along with who wades, in whole dots")
{
    Wader wader;
    Press line;
    std::int32_t moved[2];
    CHECK(!wader.Go(100, 50, line, moved)); // Somebody new.
    CHECK_EQ(moved[0], 256);
    CHECK(!wader.Go(100, 50, line, moved)); // Stands still.
    CHECK(moved[0] == 0 && moved[1] == 0);

    double x = 100;
    std::int32_t all = 0;
    for (int i = 0; i < 100; ++i)
    {
        const double before = x;
        x += 1.7;
        CHECK(wader.Go(x, 50, line, moved));
        all += moved[0];
        CHECK_EQ(moved[1], 0);
        // The line lies in the world where they went.
        CHECK(std::fabs(wader.Middle(0) + (line.from[0] - 128.0) * 4 - before) < 1e-3);
        CHECK(std::fabs(wader.Middle(0) + (line.to[0] - 128.0) * 4 - x) < 1e-3);
    }
    CHECK_EQ(all, 42); // From 100 to 268.

    CHECK(!wader.Go(1e6, 50, line, moved)); // Through a door: no line across the water.
    CHECK_EQ(moved[0], 256);
}
