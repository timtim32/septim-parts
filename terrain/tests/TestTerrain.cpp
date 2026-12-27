#include "Check.h"

#include "septim/terrain/Terrain.h"

#include <cmath>
#include <limits>
#include <random>
#include <set>

using namespace septim::terrain;

namespace
{
constexpr std::size_t ALL = std::size_t{CORNERS} * CORNERS, PART = std::size_t{QUARTER} * QUARTER;
bool Like(double a, double b, double off) { return std::fabs(a - b) <= off; }

// Everywhere 0, but for this square with the corners of the page.
Cell WithSquare(std::uint32_t column, std::uint32_t row, float sw = 312, float se = 320, float nw = 352, float ne = 400)
{
    Cell cell;
    cell.heights.assign(ALL, 0);
    cell.heights[row * CORNERS + column] = sw;
    cell.heights[row * CORNERS + column + 1] = se;
    cell.heights[(row + 1) * CORNERS + column] = nw;
    cell.heights[(row + 1) * CORNERS + column + 1] = ne;
    Prepare(cell);
    return cell;
}
Spot In(std::uint32_t column, std::uint32_t row, float x, float y)
{
    return {0, 0, static_cast<float>(column) * SQUARE + x, static_cast<float>(row) * SQUARE + y};
}
Kind Of(std::uint32_t picture, std::uint8_t material, std::uint32_t own) { return {picture, material, own}; }
Layer Share(Kind kind, float share) { return {kind, std::vector<float>(PART, share)}; }

constexpr std::uint8_t STONE = 0, EARTH = 2, GRASS = 4;
} // namespace

TEST_CASE("terrain: which cell, by the examples of the page")
{
    struct Row
    {
        double x, y;
        std::int32_t cellX, cellY;
        float inX, inY;
    };
    const Row page[] = {{9192, 25576, 2, 6, 1000, 1000},
                        {8192, 24576, 2, 6, 0, 0},
                        {8896, 25408, 2, 6, 704, 832},
                        {11200, 28640, 2, 6, 3008, 4064},
                        {34768, 10192, 8, 2, 2000, 2000},
                        {-60000.5, 60000.25, -15, 14, 1439.5f, 2656.25f},
                        {-0.5, -0.5, -1, -1, 4095.5f, 4095.5f},
                        {14336, 10240, 3, 2, 2048, 2048},
                        {30172, 148956, 7, 36, 1500, 1500},
                        {12287, 25700, 2, 6, 4095, 1124},
                        {12288, 25700, 3, 6, 0, 1124},
                        {12289, 25700, 3, 6, 1, 1124},
                        {12288, 28672, 3, 7, 0, 0},
                        {262143.5, -264576, 63, -65, 4095.5f, 1664},
                        {262144, -264576, 64, -65, 0, 1664},
                        {9728, 28480, 2, 6, 1536, 3904}};
    for (const Row& row : page)
    {
        const auto spot = SpotOf(row.x, row.y);
        REQUIRE(spot.has_value());
        CHECK_EQ(spot->cellX, row.cellX);
        CHECK_EQ(spot->cellY, row.cellY);
        CHECK_EQ(spot->x, row.inX);
        CHECK_EQ(spot->y, row.inY);
    }
    const auto before = SpotOf(12287.9, 28671.9);
    REQUIRE(before.has_value());
    CHECK(before->cellX == 2 && before->cellY == 6 && Like(before->x, 4095.9, 0.001) && Like(before->y, 4095.9, 0.001));
}

TEST_CASE("terrain: what is no place gets no answer")
{
    const double none = std::numeric_limits<double>::quiet_NaN(), ever = std::numeric_limits<double>::infinity();
    for (const double bad : {none, ever, -ever, 1e30, -1e12})
        CHECK(!SpotOf(bad, 0) && !SpotOf(0, bad));
    const auto far = SpotOf(-2147000000.0, 2147000000.0);
    CHECK(far && far->x >= 0 && far->x < CELL && far->y >= 0 && far->y < CELL);
    // So little before the border that a float would say it is on it.
    const auto near = SpotOf(4096 - 1e-9, -1e-12);
    CHECK(near && near->cellX == 0 && near->x < CELL && near->cellY == -1 && near->y < CELL);
}

TEST_CASE("terrain: height and slope in a square, by the table of the page")
{
    struct Row
    {
        float x, y, even, evenSlope, odd, oddSlope;
    };
    const Row page[] = {{64, 64, 356, 26, 336, 17.7f},
                        {96, 32, 338, 32.1f, 328, 17.7f},
                        {32, 96, 354, 26, 344, 17.7f},
                        {10, 100, 347, 26, 343.875f, 17.7f},
                        {128, 40, 345, 32.1f, 345, 36.1f}};
    for (const std::uint32_t column : {4u, 5u})
    {
        const Cell cell = WithSquare(column, 6);
        for (const Row& row : page)
        {
            const Spot spot = In(column, 6, row.x, row.y);
            const bool even = column % 2 == 0;
            const Ground turns = At(cell, spot, Cuts::ByTurns), same = At(cell, spot, Cuts::AllSame);
            CHECK_EQ(turns.height, even ? row.even : row.odd);
            CHECK(Like(turns.slope, even ? row.evenSlope : row.oddSlope, 0.05));
            CHECK_EQ(same.height, row.even); // What the collision gives, in both.
            CHECK(Like(same.slope, row.evenSlope, 0.05));
            CHECK_EQ(HeightAt(cell, spot, Cuts::ByTurns), turns.height);
            // The way off the ground says the same as the slope.
            CHECK(Like(std::acos(turns.up[2]) * 57.29577951, turns.slope, 0.02));
        }
    }
}

TEST_CASE("terrain: a point on a line belongs to the square before, and so does what is less than 1 behind it")
{
    // Goes up by 1 for each unit in the square 3 and by 2 in the square 4.
    Cell cell;
    cell.heights.assign(ALL, 0);
    for (std::uint32_t row = 0; row < CORNERS; ++row)
        for (std::uint32_t column = 0; column < CORNERS; ++column)
            cell.heights[row * CORNERS + column] = column <= 3 ? 0.0f : column == 4 ? 128.0f : 384.0f;
    Prepare(cell);
    const auto at = [&](float x) { return HeightAt(cell, {0, 0, x, 300}); };
    CHECK_EQ(at(512), 128);
    CHECK_EQ(at(512.5f), 128.5f); // Still by 1.
    CHECK_EQ(at(512.75f), 128.75f);
    CHECK_EQ(at(513), 130); // By 2.
    CHECK_EQ(at(0), 0);     // There is none before the first.
    CHECK_EQ(at(4095.5f), 384);
}

TEST_CASE("terrain: the corners of all triangles are those that the answers use")
{
    std::mt19937 dice(3);
    Cell cell;
    for (std::size_t i = 0; i < ALL; ++i)
        cell.heights.push_back(static_cast<float>(static_cast<int>(dice() % 4000) - 2000));
    Prepare(cell);
    for (const Cuts cuts : {Cuts::ByTurns, Cuts::AllSame})
    {
        std::vector<std::uint32_t> corners;
        Triangles(cuts, 0, 0, SQUARES, corners);
        REQUIRE(corners.size() == std::size_t{SQUARES} * SQUARES * 6);
        double area = 0;
        for (std::size_t i = 0; i < corners.size(); i += 3)
        {
            float x[3], y[3], z = 0;
            for (std::size_t k = 0; k < 3; ++k)
            {
                x[k] = static_cast<float>(corners[i + k] % CORNERS) * SQUARE;
                y[k] = static_cast<float>(corners[i + k] / CORNERS) * SQUARE;
                z += cell.heights[corners[i + k]] / 3;
            }
            const double twice =
                static_cast<double>(x[1] - x[0]) * (y[2] - y[0]) - static_cast<double>(x[2] - x[0]) * (y[1] - y[0]);
            CHECK(twice > 0); // Against the clock.
            area += twice / 2;
            CHECK(Like(HeightAt(cell, {0, 0, (x[0] + x[1] + x[2]) / 3, (y[0] + y[1] + y[2]) / 3}, cuts), z, 0.01));
        }
        CHECK_EQ(area, 4096.0 * 4096.0);
        // The four quarters by themselves are cut as the whole.
        std::multiset<std::set<std::uint32_t>> whole, parts;
        for (std::size_t i = 0; i < corners.size(); i += 3)
            whole.insert({corners[i], corners[i + 1], corners[i + 2]});
        for (const std::uint32_t column : {0u, 16u})
            for (const std::uint32_t row : {0u, 16u})
            {
                Triangles(cuts, column, row, 16, corners);
                const auto put = [&](std::uint32_t n) { return (n / 17 + row) * CORNERS + n % 17 + column; };
                for (std::size_t i = 0; i < corners.size(); i += 3)
                    parts.insert({put(corners[i]), put(corners[i + 1]), put(corners[i + 2])});
            }
        CHECK(whole == parts);
    }
}

TEST_CASE("terrain: the kind by the shares, by the table of the page")
{
    // Two of the first grass, with one picture: the lowest kind, and a layer that says another material.
    const Kind grass = Of(1, GRASS, 10), again = Of(1, STONE, 11), other = Of(4, GRASS, 40), earth = Of(2, EARTH, 20),
               earth2 = Of(5, EARTH, 50), stone = Of(3, STONE, 30);
    struct Row
    {
        Kind lowest;
        std::vector<Layer> layers;
        std::size_t left; // Layers after putting together,
        float share;      // what is left for the lowest,
        std::uint32_t answer;
    };
    const Row page[] = {
        {grass, {Share(other, 0.1f), Share(earth, 0.59f), Share(earth2, 0.64f)}, 3, -0.33f, 50},
        {grass, {Share(again, 0.16f), Share(other, 0.16f), Share(earth, 0.37f)}, 2, 0.47f, 10},
        {grass, {Share(stone, 0.57f), Share(again, 0.74f)}, 1, 0.43f, 30},
        {grass, {Share(again, 0.05f), Share(other, 0.05f), Share(earth, 1)}, 2, -0.05f, 20},
        {earth, {Share(grass, 1), Share(earth2, 0.18f)}, 2, -0.18f, 10},
        // Not of the page: two layers that look the same count together, as the lower one; as much as is left is not
        // enough; and of two equal ones it is the lower.
        {stone, {Share(grass, 0.3f), Share(earth, 0.35f), Share(again, 0.1f)}, 2, 0.25f, 10},
        {stone, {Share(earth, 0.5f)}, 1, 0.5f, 30},
        {stone, {Share(earth, 0.4f), Share(grass, 0.4f)}, 2, 0.2f, 20},
        {stone, {}, 0, 1, 30},
    };
    for (const Row& row : page)
    {
        Cell cell;
        for (Quarter& quarter : cell.quarters)
            quarter = {row.lowest, row.layers};
        CHECK(Prepare(cell));
        const Quarter& quarter = cell.quarters[2];
        CHECK_EQ(quarter.layers.size(), row.left);
        float left = 1;
        for (const Layer& layer : quarter.layers)
            left -= layer.shares[100];
        CHECK(Like(left, row.share, 0.0001));
        CHECK_EQ(At(cell, {0, 0, 1000, 3000}).kind.own, row.answer);
    }
}

TEST_CASE("terrain: the kind is that of the nearest corner of the triangle, and of its quarter")
{
    // Each corner of the quarters has a kind of its own.
    const auto cellWith = [](std::uint32_t quarter, std::uint32_t column, std::uint32_t row)
    {
        Cell cell;
        cell.heights.assign(ALL, 0);
        for (Quarter& q : cell.quarters)
            q.lowest = Of(1, GRASS, 1);
        Layer one = Share(Of(2, STONE, 2), 0);
        one.shares[row * QUARTER + column] = 1;
        cell.quarters[quarter].layers.push_back(one);
        Prepare(cell);
        return cell;
    };
    // The square 2, 2 is even, and 3, 2 is odd.
    const Cell northWest = cellWith(0, 2, 3), southEast = cellWith(0, 4, 2);
    CHECK_EQ(At(northWest, In(2, 2, 60, 70)).kind.own, 2); // As near as three others: the one that is not on the cut.
    CHECK_EQ(At(northWest, In(2, 2, 70, 60)).kind.own, 1); // Of the other half, so it does not count.
    CHECK_EQ(At(northWest, In(2, 2, 40, 90)).kind.own, 2);
    CHECK_EQ(At(southEast, In(3, 2, 90, 20)).kind.own, 2);
    CHECK_EQ(At(southEast, In(3, 2, 64, 64)).kind.own, 1); // Equal: first the one that is not on the cut.
    // Less than 1 beside a corner it is that corner, also west and south of the middle of the world.
    CHECK_EQ(At(northWest, *SpotOf(2 * 128 - 4096 + 0.5 - 4096, 3 * 128 - 0.5 - 4096)).kind.own, 2);
    // In the middle of the cell the western and the southern quarter.
    const Cell west = cellWith(0, 16, 16), east = cellWith(3, 0, 0);
    CHECK_EQ(At(west, {0, 0, 2048, 2048}).kind.own, 2);
    CHECK_EQ(At(east, {0, 0, 2048, 2048}).kind.own, 1);
    CHECK_EQ(At(east, {0, 0, 2060, 2060}).kind.own, 1); // The nearest corner is still the one in the middle.
    const Cell inside = cellWith(3, 1, 1);
    CHECK_EQ(At(inside, {0, 0, 2048 + 120, 2048 + 120}).kind.own, 2);
}

TEST_CASE("terrain: water, and where nothing is")
{
    Cell none;
    CHECK(Prepare(none));
    CHECK_EQ(none.deepest, -2048);
    CHECK_EQ(WaterOf(none).value_or(-1), 0);
    const Ground bottom = At(none, {0, 0, 2048, 2048});
    CHECK_EQ(bottom.height, -2048);
    CHECK_EQ(bottom.slope, 0);
    CHECK_EQ(static_cast<int>(bottom.kind.material), 2);
    CHECK(bottom.up[2] == 1);

    Cell cell;
    cell.heights.assign(ALL, 0);
    Prepare(cell);
    CHECK(!WaterOf(cell)); // Equal is not enough.
    cell.heights[500] = -0.5f;
    Prepare(cell);
    CHECK_EQ(WaterOf(cell).value_or(-1), 0);
    cell.water = 3500;
    CHECK_EQ(WaterOf(cell).value_or(-1), 3500);
    cell.water = -160;
    CHECK(!WaterOf(cell));
}

TEST_CASE("terrain: strange cells")
{
    const float none = std::numeric_limits<float>::quiet_NaN();
    Cell cell;
    cell.heights.assign(ALL - 1, 5);
    CHECK(!Prepare(cell));
    CHECK_EQ(At(cell, {0, 0, 5, 5}).height, -2048);
    cell.heights.assign(ALL, 5);
    cell.heights[7] = none;
    cell.water = none;
    CHECK(!Prepare(cell));
    CHECK(cell.heights.empty() && cell.water == 0);
    cell.quarters[1].layers = {{Of(5, 1, 1), {1, 2, 3}}, Share(Of(6, 1, 1), none), Share(Of(7, 1, 1), 1)};
    CHECK(!Prepare(cell));
    CHECK_EQ(cell.quarters[1].layers.size(), 1u);
    CHECK(Prepare(cell));
    // A spot that nobody made with SpotOf.
    for (const float bad : {none, -1e30f, 1e30f, -5.0f, 5000.0f, std::numeric_limits<float>::infinity()})
        (void)At(cell, {0, 0, bad, bad});
}
