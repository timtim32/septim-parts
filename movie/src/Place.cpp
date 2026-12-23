#include "septim/movie/Place.h"

#include <algorithm>
#include <cstdint>

namespace septim::movie
{
namespace
{
int Scaled(int size, int to, int from)
{
    const std::int64_t scaled = (std::int64_t{size} * to + from / 2) / from;
    return static_cast<int>(std::clamp<std::int64_t>(scaled, 1, INT32_MAX));
}
} // namespace

Rect Place(int movieWidth, int movieHeight, int windowWidth, int windowHeight, Fit fit)
{
    if (movieWidth <= 0 || movieHeight <= 0 || windowWidth <= 0 || windowHeight <= 0)
        return {};

    const bool windowIsWider =
        std::int64_t{windowWidth} * movieHeight > std::int64_t{windowHeight} * movieWidth;
    Rect r;
    // Inside a wider window the height decides; to fill that window the width does.
    if (windowIsWider == (fit == Fit::Inside))
    {
        r.height = windowHeight;
        r.width = Scaled(movieWidth, windowHeight, movieHeight);
    }
    else
    {
        r.width = windowWidth;
        r.height = Scaled(movieHeight, windowWidth, movieWidth);
    }
    r.x = (windowWidth - r.width) / 2;
    r.y = (windowHeight - r.height) / 2;
    return r;
}
} // namespace septim::movie
