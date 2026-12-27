// Which cells live around somebody who walks, and which should be fetched before he needs them.
#ifndef SEPTIM_TERRAIN_AROUND_H
#define SEPTIM_TERRAIN_AROUND_H

#include <cstdint>
#include <vector>

namespace septim::terrain
{
struct CellPlace
{
    std::int32_t x = 0, y = 0;
};
inline bool operator==(const CellPlace& a, const CellPlace& b) { return a.x == b.x && a.y == b.y; }
inline bool operator!=(const CellPlace& a, const CellPlace& b) { return !(a == b); }

// 5 by 5 cells live: two to each side of the one in the middle.
constexpr std::int32_t LIVES = 2;

// The middle for somebody at this point, when it was `middle` until now. It moves only when he is a whole cell or more
// away from the middle point of that one, which is half a cell inside the next. So going to and fro over a border
// changes nothing, and there are always 6,144 units of ground around him.
CellPlace MiddleAt(CellPlace middle, double x, double y);

bool Lives(CellPlace middle, CellPlace cell, std::int32_t each = LIVES);

// The cells that live around this middle, the nearest to him first.
std::vector<CellPlace> Living(CellPlace middle, double x, double y, std::int32_t each = LIVES);

// Those that would come next: a row, a column, or both with the corner, when he is well on the way there. The nearest
// first.
std::vector<CellPlace> Coming(CellPlace middle, double x, double y, std::int32_t each = LIVES);
} // namespace septim::terrain

#endif
