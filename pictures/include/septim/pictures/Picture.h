// Reads a picture from the bytes of a file and says where each of its levels is. Nothing is kept between two calls, so
// any number of threads may read at the same time.
#ifndef SEPTIM_PICTURES_PICTURE_H
#define SEPTIM_PICTURES_PICTURE_H

#include "septim/pictures/Format.h"

#include <cstddef>
#include <cstdint>
#include <memory>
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
    // In the bytes of the file, or in Picture::own.
    const std::uint8_t* bytes = nullptr;
    std::size_t size = 0;
    std::uint32_t width = 0, height = 0, depth = 0;
};

struct Setting
{
    // The player's texture setting. It leaves out the largest levels of a flat picture. A picture with one level in the
    // file always keeps that one: those are the menus.
    std::uint32_t leaveOut = 0;
    std::uint32_t keepAtLeast = 1; // 0 counts as 1.
    // A flat picture or a cube with one level gets the smaller ones made, as the game asks for a surface. Not for
    // reflections, which must stay as sharp as they are.
    bool makeLevels = true;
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
    std::uint32_t made = 0;    // How many of the levels, the smallest ones, are not in the file but made here.
    std::vector<Level> all;    // Face after face, and in a face from large to small.
    std::string note;          // What is wrong with a file that could be used all the same. Usually empty.
    // The memory of what does not stand in the file as it is given here. A copy of a picture shares it.
    std::vector<std::shared_ptr<const std::vector<std::uint8_t>>> own;

    const Level& At(std::uint32_t level, std::uint32_t face = 0) const
    {
        return all[std::size_t{face} * levels + level];
    }
};

// What is in the file: a .dds, .bmp or .tga. The answer points into `file`, which has to stay until the answer is no
// longer needed. The first bytes say what kind of file it is; only a .tga is known by the ending of `name`. A .bmp or
// .tga comes out as Format::Bgra8 in memory of the answer. Gives nothing for a file that cannot be used, and then
// `error` says why.
std::optional<Picture> Read(const std::uint8_t* file, std::size_t size, std::string_view name, const Setting& setting,
                            std::string& error) noexcept;
} // namespace septim::pictures

#endif
