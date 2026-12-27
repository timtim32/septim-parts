#include "septim/terrain/Around.h"

#include "septim/terrain/Terrain.h"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace septim::terrain
{
namespace
{
constexpr double WIDE = static_cast<double>(CELL);
// So far from the middle point the next cells are asked for. In the game it is half a cell, 2,048. [code] That is the
// border itself, and he can go over that at the corner of a cell in the same moment in which the middle moves. So here
// it is a little sooner. [own]
constexpr double EARLY = 1536;

double MiddleOf(std::int32_t cell) { return (cell + 0.5) * WIDE; }

void NearestFirst(std::vector<CellPlace>& cells, double x, double y)
{
    const auto far = [&](const CellPlace& c)
    {
        const double east = MiddleOf(c.x) - x, north = MiddleOf(c.y) - y;
        return std::make_tuple(east * east + north * north, c.y, c.x);
    };
    std::sort(cells.begin(), cells.end(), [&](const CellPlace& a, const CellPlace& b) { return far(a) < far(b); });
}
} // namespace

CellPlace MiddleAt(CellPlace middle, double x, double y)
{
    const auto spot = SpotOf(x, y);
    const bool stays = std::fabs(x - MiddleOf(middle.x)) < WIDE && std::fabs(y - MiddleOf(middle.y)) < WIDE;
    return stays || !spot ? middle : CellPlace{spot->cellX, spot->cellY};
}

bool Lives(CellPlace middle, CellPlace cell, std::int32_t each)
{
    const auto near = [each](std::int64_t a, std::int64_t b) { return a - b <= each && b - a <= each; };
    return near(cell.x, middle.x) && near(cell.y, middle.y);
}

std::vector<CellPlace> Living(CellPlace middle, double x, double y, std::int32_t each)
{
    std::vector<CellPlace> cells;
    for (std::int32_t row = middle.y - each; row <= middle.y + each; ++row)
        for (std::int32_t column = middle.x - each; column <= middle.x + each; ++column)
            cells.push_back({column, row});
    NearestFirst(cells, x, y);
    return cells;
}

std::vector<CellPlace> Coming(CellPlace middle, double x, double y, std::int32_t each)
{
    const auto way = [](double away) { return away > EARLY ? 1 : away < -EARLY ? -1 : 0; };
    const std::int32_t east = way(x - MiddleOf(middle.x)), north = way(y - MiddleOf(middle.y));
    std::vector<CellPlace> cells;
    // With both it is any of three middles that comes next.
    for (const CellPlace next : {CellPlace{middle.x + east, middle.y}, CellPlace{middle.x, middle.y + north},
                                 CellPlace{middle.x + east, middle.y + north}})
        for (const CellPlace cell : Living(next, x, y, each))
            if (!Lives(middle, cell, each) && std::find(cells.begin(), cells.end(), cell) == cells.end())
                cells.push_back(cell);
    NearestFirst(cells, x, y);
    return cells;
}
} // namespace septim::terrain
