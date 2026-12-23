// Reads .bmp and .tga files. The points come out as Format::Bgra8, top row first, in memory of the picture.
#ifndef SEPTIM_PICTURES_OTHERS_H
#define SEPTIM_PICTURES_OTHERS_H

#include "septim/pictures/Picture.h"

namespace septim::pictures::detail
{
// Both may throw when there is no memory.
std::optional<Picture> ReadBmp(const std::uint8_t* file, std::size_t size, std::string& error); // Begins with "BM".
std::optional<Picture> ReadTga(const std::uint8_t* file, std::size_t size, std::string& error);

// A flat picture of one level in this memory, which holds exactly that.
Picture Alone(Format format, std::uint32_t width, std::uint32_t height, std::vector<std::uint8_t> bytes);
} // namespace septim::pictures::detail

#endif
