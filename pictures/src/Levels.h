// Makes the smaller levels of a picture.
#ifndef SEPTIM_PICTURES_LEVELS_H
#define SEPTIM_PICTURES_LEVELS_H

#include "septim/pictures/Picture.h"

namespace septim::pictures::detail
{
inline std::uint32_t Smaller(std::uint32_t side, std::uint32_t level)
{
    side >>= level;
    return side > 0 ? side : 1;
}

// How many levels a picture of this size has, down to 1 by 1.
inline std::uint32_t LevelsOf(std::uint32_t largestSide)
{
    std::uint32_t levels = 1;
    while (largestSide >> levels)
        ++levels;
    return levels;
}

// The bytes of all levels below the first.
std::uint64_t BytesOfMade(Format format, std::uint32_t width, std::uint32_t height);

// Makes them all from one flat level in the format `from`, and puts them behind each other in `to`. May throw when
// there is no memory.
void MakeLevels(Format from, const std::uint8_t* bytes, std::uint32_t width, std::uint32_t height, Format format,
                std::uint8_t* to);

// Gives a picture with one level all others, in memory of its own. Not for a volume, and not for one of 1 by 1.
void AddLevels(Picture& picture);
} // namespace septim::pictures::detail

#endif
