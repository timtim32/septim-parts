// Reads .dds files.
#ifndef SEPTIM_PICTURES_DDS_H
#define SEPTIM_PICTURES_DDS_H

#include "septim/pictures/Picture.h"

namespace septim::pictures::detail
{
// For a file that begins with "DDS ". May throw when there is no memory.
std::optional<Picture> ReadDds(const std::uint8_t* file, std::size_t size, const Setting& setting, std::string& error);
} // namespace septim::pictures::detail

#endif
