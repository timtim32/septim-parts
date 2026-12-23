// The blocks of 4 by 4 points of the DXT formats.
#ifndef SEPTIM_PICTURES_DXT_H
#define SEPTIM_PICTURES_DXT_H

#include "septim/pictures/Format.h"

namespace septim::pictures::detail
{
// Red, green, blue and alpha of 16 points, row after row.
void UnpackBlock(Format format, const std::uint8_t* block, std::uint8_t (&points)[16][4]) noexcept;

// The same the other way, from numbers of 0 to 255. In DXT1 a point with an alpha below 128 is a hole, and a block
// without such points gets none.
void PackBlock(Format format, const float (&points)[16][4], std::uint8_t* block) noexcept;

// Whether a block of DXT1 has a hole in it.
bool HasHole(const std::uint8_t* block) noexcept;
} // namespace septim::pictures::detail

#endif
