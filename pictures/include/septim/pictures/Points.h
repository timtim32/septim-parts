// For points that do not come from a file, and for a level as plain points: change how points are stored, make levels,
// pack and unpack DXT. Nothing is kept between two calls.
#ifndef SEPTIM_PICTURES_POINTS_H
#define SEPTIM_PICTURES_POINTS_H

#include "septim/pictures/Picture.h"

namespace septim::pictures
{
enum class Order : std::uint8_t
{
    RedFirst,  // Format::Rgba8
    BlueFirst, // Format::Bgra8
};

// One level as 32 bits a point, whatever its format, rows and slices one after another. `to` has room for `room` bytes,
// and width x height x depth x 4 are needed. False, and nothing written, when that or the level itself is too short.
bool ToPoints(Format format, const Level& level, Order order, std::uint8_t* to, std::size_t room) noexcept;

// The whole picture as 32 bits a point, for a graphics card that does not have its format. The answer has memory of its
// own. Gives nothing only when there is no memory, or when `picture` is not one that this part gave.
std::optional<Picture> ToPoints(const Picture& picture, Order order, std::string& error) noexcept;

// Points of the caller, top row first and without gaps.
struct Loose
{
    Format format = Format::Rgba8;
    const std::uint8_t* bytes = nullptr;
    std::size_t size = 0;
    std::uint32_t width = 0, height = 0;
};

// The same picture in the format `to`, with memory of its own. In DXT1 a point whose alpha is below one half is a hole.
std::optional<Picture> FromPoints(const Loose& points, Format to, bool makeLevels, std::string& error) noexcept;
} // namespace septim::pictures

#endif
