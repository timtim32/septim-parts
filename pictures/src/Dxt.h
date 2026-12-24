// The blocks of 4 by 4 points of the DXT formats.
#ifndef SEPTIM_PICTURES_DXT_H
#define SEPTIM_PICTURES_DXT_H

#include "septim/pictures/Format.h"

#include <cstddef>
#include <cstdint>

namespace septim::pictures::detail
{
// Red, green, blue and alpha of 16 points, row after row.
void UnpackBlock(Format format, const std::uint8_t* block, std::uint8_t (&points)[16][4]) noexcept;

// A row of blocks at once, half as wide and high: the mean of each four points, as red, green, blue and alpha of 16
// bits. It gives the same as unpacking first. `to` gets two rows of 8 numbers for each block, `stride` numbers apart. A
// hole counts as black.
void HalveBlocks(Format format, const std::uint8_t* blocks, std::size_t count, std::uint16_t* to,
                 std::size_t stride) noexcept;

// The same the other way, from numbers of 0 to 255: first the red of all points, then the green, the blue and the
// alpha. In DXT1 a point with an alpha below 128 is a hole, and a block without such points gets none.
void PackBlock(Format format, const float (&points)[4][16], std::uint8_t* block) noexcept;

// Whether a block of DXT1 has a hole in it.
bool HasHole(const std::uint8_t* block) noexcept;
} // namespace septim::pictures::detail

#endif
