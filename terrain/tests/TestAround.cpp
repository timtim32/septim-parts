#include "Check.h"

#include "septim/terrain/Around.h"

#include <algorithm>
#include <cmath>
#include <random>

using namespace septim::terrain;

TEST_CASE("terrain: the middle moves half a cell inside the next one, by the table of the page")
{
    struct Row
    {
        double x;
        std::int32_t middle;
    };
    std::int32_t middle = 2;
    for (const Row& row :
         {Row{10240, 2}, Row{12288, 2}, Row{14335, 2}, Row{14336, 3}, Row{12287, 3}, Row{10241, 3}, Row{10240, 2}})
    {
        middle = MiddleAt({middle, 5}, row.x, 5.5 * 4096).x;
        CHECK_EQ(middle, row.middle);
    }
    CHECK(MiddleAt({2, 5}, 1e30, 0) == (CellPlace{2, 5})); // No place.
    CHECK(MiddleAt({2, 5}, -100000, 100000) == (CellPlace{-25, 24}));
}

TEST_CASE("terrain: 25 cells live, and 5 or 9 of them change")
{
    CHECK_EQ(Living({0, 0}, 2048, 2048).size(), 25u);
    CHECK(Living({0, 0}, 2048, 2048).front() == (CellPlace{0, 0}));
    const auto stay = [](CellPlace from, CellPlace to)
    {
        int many = 0;
        for (const CellPlace& cell : Living(from, 0, 0))
            many += Lives(to, cell);
        return many;
    };
    CHECK_EQ(stay({0, 0}, {1, 0}), 20);
    CHECK_EQ(stay({0, 0}, {1, 1}), 16);
    CHECK_EQ(stay({0, 0}, {3, 0}), 10);
    CHECK_EQ(stay({0, 0}, {5, 0}), 0);
}

TEST_CASE("terrain: what comes next is asked for before it is needed")
{
    CHECK(Coming({0, 0}, 2048, 2048).empty());
    CHECK(Coming({0, 0}, 2048 + 1536, 2048).empty());
    CHECK_EQ(Coming({0, 0}, 4096, 2048).size(), 5u); // At the latest at the border.
    CHECK(Coming({0, 0}, 4096, 2048).front() == (CellPlace{3, 0}));
    // To the east, to the south, and over the corner: a column and a row of five, and the corner.
    CHECK_EQ(Coming({0, 0}, 4096, 0).size(), 11u);
    // Somebody who goes any way in small steps never needs one that was not asked for.
    std::mt19937 dice(5);
    std::uniform_real_distribution<double> turn(0, 6.283);
    CellPlace middle{0, 0};
    double x = 2048, y = 2048;
    std::vector<CellPlace> asked;
    for (int i = 0; i < 200; ++i)
    {
        const double way = turn(dice);
        for (int k = 0; k < 100; ++k)
        {
            x += std::sin(way) * 60;
            y += std::cos(way) * 60;
            const CellPlace now = MiddleAt(middle, x, y);
            if (now != middle)
                for (const CellPlace& cell : Living(now, x, y))
                    CHECK(Lives(middle, cell) || std::find(asked.begin(), asked.end(), cell) != asked.end());
            middle = now;
            asked = Coming(middle, x, y);
            const auto near = [](double at, std::int32_t m) { return std::fabs(at - (m + 0.5) * 4096) < 4096; };
            CHECK(near(x, middle.x) && near(y, middle.y));
        }
    }
}
