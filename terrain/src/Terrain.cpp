#include "septim/terrain/Terrain.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace septim::terrain
{
namespace
{
constexpr std::size_t ALL = std::size_t{CORNERS} * CORNERS, PART = std::size_t{QUARTER} * QUARTER;

bool AllNumbers(const std::vector<float>& list)
{
    return std::all_of(list.begin(), list.end(), [](float f) { return std::isfinite(f); });
}

// Which square a place in the cell belongs to. On a line it is the one before. The game looks at the whole number only,
// so what lies less than 1 behind the line is still on it. [code]
std::uint32_t SquareOf(float place)
{
    if (!(place >= 1)) // Nor is it a number then.
        return 0;
    const auto whole = static_cast<std::uint32_t>(std::min(place, CELL));
    return std::min((whole - 1) / 128, SQUARES - 1);
}

struct Corner
{
    std::uint32_t column = 0, row = 0;
};
// The flat triangle that a point lies in.
struct Triangle
{
    // First the corner that is not on the cut, then the two that are, the southern one first: the order in which the
    // game takes them when they are equally near. [code]
    Corner corners[3];
    float start = 0;           // The height of the south-west corner of the square, as this triangle has it,
    float east = 0, north = 0; // and how much it goes up from there for each unit.
    float x = 0, y = 0;        // The point in the square.
};

Triangle TriangleAt(const Cell& cell, const Spot& spot, Cuts cuts)
{
    const std::uint32_t column = SquareOf(spot.x), row = SquareOf(spot.y);
    const auto height = [&](std::uint32_t x, std::uint32_t y)
    { return cell.heights.empty() ? NOTHING_THERE : cell.heights[std::size_t{row + y} * CORNERS + column + x]; };
    const float southWest = height(0, 0), southEast = height(1, 0), northWest = height(0, 1), northEast = height(1, 1);
    const Corner sw{column, row}, se{column + 1, row}, nw{column, row + 1}, ne{column + 1, row + 1};
    Triangle t;
    t.x = spot.x - static_cast<float>(column) * SQUARE;
    t.y = spot.y - static_cast<float>(row) * SQUARE;
    t.start = southWest;
    if (FromSouthWest(cuts, column, row))
    {
        const bool below = t.x > t.y;
        t.corners[0] = below ? se : nw;
        t.corners[1] = sw;
        t.corners[2] = ne;
        t.east = (below ? southEast - southWest : northEast - northWest) / SQUARE;
        t.north = (below ? northEast - southEast : northWest - southWest) / SQUARE;
        return t;
    }
    const bool above = t.x + t.y > SQUARE;
    t.corners[0] = above ? ne : sw;
    t.corners[1] = se;
    t.corners[2] = nw;
    t.east = (above ? northEast - northWest : southEast - southWest) / SQUARE;
    t.north = (above ? northEast - southEast : northWest - southWest) / SQUARE;
    if (above)
        t.start = southEast + northWest - northEast;
    return t;
}

// The nearest corner of the triangle, and there the layer with the most. Not a mixture.
Kind KindAt(const Cell& cell, const Triangle& t, const Spot& spot)
{
    Corner nearest = t.corners[0];
    float best = -1;
    for (const Corner& corner : t.corners)
    {
        const float x = spot.x - static_cast<float>(corner.column) * SQUARE,
                    y = spot.y - static_cast<float>(corner.row) * SQUARE, far = x * x + y * y;
        if (best < 0 || far < best)
        {
            best = far;
            nearest = corner;
        }
    }
    // On the lines in the middle of a cell it is the western and the southern quarter.
    constexpr std::uint32_t MIDDLE = QUARTER - 1;
    const bool east = nearest.column > MIDDLE, north = nearest.row > MIDDLE;
    const Quarter& quarter = cell.quarters[(east ? 1u : 0u) + (north ? 2u : 0u)];
    const std::size_t at =
        std::size_t{nearest.row - (north ? MIDDLE : 0)} * QUARTER + nearest.column - (east ? MIDDLE : 0);
    float left = 1, most = 0;
    const Layer* its = nullptr;
    for (const Layer& layer : quarter.layers)
    {
        const float share = layer.shares[at];
        left -= share;
        if (share > most)
        {
            most = share;
            its = &layer;
        }
    }
    return its && most > left ? its->kind : quarter.lowest;
}

// Sums and not differences of what was rounded: on a corner the height is that of the corner.
float HeightOf(const Triangle& t) { return t.start + t.east * t.x + t.north * t.y; }
} // namespace

void Triangles(Cuts cuts, std::uint32_t column, std::uint32_t row, std::uint32_t side,
               std::vector<std::uint32_t>& corners)
{
    corners.clear();
    corners.reserve(std::size_t{side} * side * 6);
    for (std::uint32_t y = 0; y < side; ++y)
        for (std::uint32_t x = 0; x < side; ++x)
        {
            const std::uint32_t sw = y * (side + 1) + x, se = sw + 1, nw = sw + side + 1, ne = nw + 1;
            if (FromSouthWest(cuts, column + x, row + y))
                corners.insert(corners.end(), {sw, se, ne, sw, ne, nw});
            else
                corners.insert(corners.end(), {sw, se, nw, se, ne, nw});
        }
}

bool Prepare(Cell& cell)
{
    bool good = true;
    if (!cell.heights.empty() && (cell.heights.size() != ALL || !AllNumbers(cell.heights)))
    {
        cell.heights.clear();
        good = false;
    }
    if (!std::isfinite(cell.water))
    {
        cell.water = 0;
        good = false;
    }
    for (Quarter& quarter : cell.quarters)
    {
        std::vector<Layer> together;
        for (Layer& layer : quarter.layers)
        {
            if (layer.shares.size() != PART || !AllNumbers(layer.shares))
            {
                good = false;
                continue;
            }
            if (layer.kind.picture == quarter.lowest.picture)
                continue; // Its share falls to the lowest kind by itself, as that has what is left.
            const auto same = std::find_if(together.begin(), together.end(),
                                           [&](const Layer& l) { return l.kind.picture == layer.kind.picture; });
            if (same == together.end())
                together.push_back(std::move(layer));
            else
                for (std::size_t i = 0; i < PART; ++i)
                    same->shares[i] += layer.shares[i];
        }
        quarter.layers = std::move(together);
    }
    cell.deepest = cell.heights.empty() ? NOTHING_THERE : *std::min_element(cell.heights.begin(), cell.heights.end());
    return good;
}

std::optional<float> WaterOf(const Cell& cell)
{
    if (cell.deepest < cell.water)
        return cell.water;
    return std::nullopt;
}

std::optional<Spot> SpotOf(double x, double y)
{
    constexpr double MOST = 2147480000.0; // Then the number of the cell and its corner are still exact.
    if (!(std::fabs(x) < MOST) || !(std::fabs(y) < MOST))
        return std::nullopt;
    const double cellX = std::floor(x / static_cast<double>(CELL)), cellY = std::floor(y / static_cast<double>(CELL));
    Spot spot;
    spot.cellX = static_cast<std::int32_t>(cellX);
    spot.cellY = static_cast<std::int32_t>(cellY);
    // What is so near to the next cell that a float cannot say it stays in this one.
    const float last = std::nextafter(CELL, 0.0f);
    spot.x = std::min(static_cast<float>(x - cellX * static_cast<double>(CELL)), last);
    spot.y = std::min(static_cast<float>(y - cellY * static_cast<double>(CELL)), last);
    return spot;
}

Ground At(const Cell& cell, const Spot& spot, Cuts cuts)
{
    const Triangle t = TriangleAt(cell, spot, cuts);
    Ground ground;
    ground.height = HeightOf(t);
    const float length = std::sqrt(t.east * t.east + t.north * t.north + 1);
    ground.up = {-t.east / length, -t.north / length, 1 / length};
    ground.slope = std::atan(std::hypot(t.east, t.north)) * 57.29577951f;
    ground.kind = KindAt(cell, t, spot);
    return ground;
}

float HeightAt(const Cell& cell, const Spot& spot, Cuts cuts) { return HeightOf(TriangleAt(cell, spot, cuts)); }
} // namespace septim::terrain
