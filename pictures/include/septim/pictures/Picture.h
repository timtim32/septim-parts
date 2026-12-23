// Reads a picture from the bytes of a file and says where each of its levels is. Nothing is kept between two calls, so
// any number of threads may read at the same time.
#ifndef SEPTIM_PICTURES_PICTURE_H
#define SEPTIM_PICTURES_PICTURE_H

#include "septim/pictures/Format.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace septim::pictures
{
// A larger side is refused.
inline constexpr std::uint32_t MOST_SIDE = 16384;

enum class Shape : std::uint8_t
{
    Flat,
    Cube, // Six faces, in the order +x, -x, +y, -y, +z, -z.
    Volume,
};

struct Level
{
    // In the bytes of the file.
    const std::uint8_t* bytes = nullptr;
    std::size_t size = 0;
    std::uint32_t width = 0, height = 0, depth = 0;
};

// The player's texture setting. It leaves out the largest levels of a flat picture. A picture with one level in the
// file always stays as it is: those are the menus.
struct Setting
{
    std::uint32_t leaveOut = 0;
    std::uint32_t keepAtLeast = 1; // 0 counts as 1.
};

struct Picture
{
    Shape shape = Shape::Flat;
    Format format = Format::Dxt1;
    std::uint32_t width = 0, height = 0, depth = 1;             // Of the first level that is given.
    std::uint32_t fileWidth = 0, fileHeight = 0, fileDepth = 1; // Of the file itself. Menus are placed by these.
    std::uint32_t faces = 1;
    std::uint32_t levels = 0;  // For each face.
    std::uint32_t leftOut = 0; // How many of the largest levels the setting left out.
    std::vector<Level> all;    // Face after face, and in a face from large to small.
    std::string note;          // What is wrong with a file that could be used all the same. Usually empty.

    const Level& At(std::uint32_t level, std::uint32_t face = 0) const
    {
        return all[std::size_t{face} * levels + level];
    }
};

// What is in the file. The answer points into `file`, which has to stay until the answer is no longer needed. The first
// bytes say what kind of file it is. `name` is only for messages now. Gives nothing for a file that cannot be used, and
// then `error` says why.
std::optional<Picture> Read(const std::uint8_t* file, std::size_t size, std::string_view name, const Setting& setting,
                            std::string& error) noexcept;
} // namespace septim::pictures

#endif
