#include "Others.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

namespace septim::pictures::detail
{
namespace
{
using Point = std::array<std::uint8_t, 4>; // Blue, green, red, alpha.
constexpr Point BLACK{0, 0, 0, 255};

std::uint32_t Word(const std::uint8_t* b) { return b[0] | std::uint32_t{b[1]} << 8; }
std::uint32_t Number(const std::uint8_t* b) { return Word(b) | Word(b + 2) << 16; }

// One colour as a file has it, in 16, 24 or 32 bits.
Point ColourOf(const std::uint8_t* b, std::uint32_t bits)
{
    if (bits > 16)
        return {b[0], b[1], b[2], bits == 32 ? b[3] : std::uint8_t{255}};
    const auto wide = [v = Word(b)](int from)
    {
        const std::uint32_t five = v >> from & 31;
        return static_cast<std::uint8_t>(five << 3 | five >> 2);
    };
    return {wide(0), wide(5), wide(10), 255};
}

std::string TooLarge(std::uint32_t side) { return "a side of " + std::to_string(side) + " points is too large"; }
constexpr const char* TOO_SHORT = "the file ends inside its first level";
} // namespace

Picture Alone(Format format, std::uint32_t width, std::uint32_t height, std::vector<std::uint8_t> bytes)
{
    Picture p;
    p.format = format;
    p.width = p.fileWidth = width;
    p.height = p.fileHeight = height;
    p.levels = 1;
    p.own.push_back(std::make_shared<const std::vector<std::uint8_t>>(std::move(bytes)));
    p.all.push_back({p.own[0]->data(), p.own[0]->size(), width, height, 1});
    return p;
}

// [doc] Microsoft, "BITMAPFILEHEADER structure" and "BITMAPINFOHEADER structure".
std::optional<Picture> ReadBmp(const std::uint8_t* file, std::size_t size, std::string& error)
{
    constexpr std::size_t FILE_HEADER = 14, LEAST_HEADER = 40;
    if (size < FILE_HEADER + LEAST_HEADER)
    {
        error = "the file ends inside its header";
        return std::nullopt;
    }
    const std::uint32_t begin = Number(file + 10), header = Number(file + 14), bits = Word(file + 28);
    const std::uint32_t packed = Number(file + 30), width = Number(file + 18), tall = Number(file + 22);
    // A height below 0 means that the top row comes first.
    const bool topFirst = tall >> 31 != 0;
    const std::uint32_t height = topFirst ? 0 - tall : tall;
    // With 3 the masks behind the header say where the colours are. They are often the usual ones.
    const bool usualMasks = packed == 3 && bits == 32 && size >= FILE_HEADER + 52 && Number(file + 54) == 0xFF0000 &&
                            Number(file + 58) == 0xFF00 && Number(file + 62) == 0xFF;
    if (header < LEAST_HEADER)
        error = "a header that is not known";
    else if (packed != 0 && !usualMasks)
        error = "a .bmp that is packed, or with other masks than the usual ones";
    else if (bits != 4 && bits != 8 && bits != 24 && bits != 32)
        error = "a .bmp of " + std::to_string(bits) + " bits";
    else if (width == 0 || height == 0)
        error = "a side of 0 points";
    else if (std::max(width, height) > MOST_SIDE)
        error = TooLarge(std::max(width, height));
    const std::size_t stride = (std::size_t{width} * bits + 31) / 32 * 4; // Whole numbers of 4 bytes.
    if (error.empty() && (begin > size || size - begin < stride * height))
    {
        // The last row may lack its filling.
        const std::size_t least = stride * (height - 1) + (std::size_t{width} * bits + 7) / 8;
        if (begin > size || size - begin < least)
            error = TOO_SHORT;
    }
    if (!error.empty())
        return std::nullopt;

    // A point that asks for a colour that is not there is black.
    std::vector<Point> palette;
    if (bits <= 8)
    {
        palette.assign(std::size_t{1} << bits, BLACK);
        const std::size_t first = std::size_t{FILE_HEADER} + header, said = Number(file + 46);
        const std::size_t last = std::min<std::size_t>(begin, size);
        std::size_t there = last > first ? (last - first) / 4 : 0;
        if (said > 0)
            there = std::min(there, said);
        for (std::size_t i = 0; i < std::min(there, palette.size()); ++i)
            palette[i] = ColourOf(file + first + 4 * i, 24);
    }

    std::vector<std::uint8_t> points(std::size_t{width} * height * 4);
    std::uint8_t anyAlpha = 0;
    for (std::uint32_t y = 0; y < height; ++y)
    {
        const std::uint8_t* row = file + begin + stride * (topFirst ? y : height - 1 - y);
        std::uint8_t* to = &points[std::size_t{y} * width * 4];
        for (std::uint32_t x = 0; x < width; ++x, to += 4)
        {
            const Point p = bits == 4   ? palette[row[x / 2] >> (x % 2 ? 0 : 4) & 15]
                            : bits == 8 ? palette[row[x]]
                                        : ColourOf(row + std::size_t{x} * bits / 8, bits);
            std::memcpy(to, p.data(), 4);
            anyAlpha |= p[3];
        }
    }
    // Many programs leave the fourth byte empty, and mean a picture that is solid.
    if (anyAlpha == 0)
        for (std::size_t i = 3; i < points.size(); i += 4)
            points[i] = 255;
    return Alone(Format::Bgra8, width, height, std::move(points));
}

// [doc] Truevision, "TGA File Format Specification, Version 2.0".
std::optional<Picture> ReadTga(const std::uint8_t* file, std::size_t size, std::string& error)
{
    constexpr std::size_t HEADER = 18;
    if (size < HEADER)
    {
        error = "the file ends inside its header";
        return std::nullopt;
    }
    const std::uint32_t kind = file[2] & ~8u, bits = file[16], width = Word(file + 12), height = Word(file + 14);
    const bool packed = (file[2] & 8) != 0, rightFirst = (file[17] & 0x10) != 0, topFirst = (file[17] & 0x20) != 0;
    const bool hasPalette = file[1] == 1;
    const std::uint32_t firstColour = Word(file + 3), colours = Word(file + 5), colourBits = file[7];
    const auto isColour = [](std::uint32_t b) { return b == 15 || b == 16 || b == 24 || b == 32; };
    bool known = false;
    if (kind == 1) // Numbers of colours in a palette. In 4 bits a packed run has no clear meaning.
        known = hasPalette && isColour(colourBits) && (bits == 8 || bits == 16 || (bits == 4 && !packed));
    else if (kind == 2)
        known = isColour(bits);
    else if (kind == 3)
        known = bits == 8;
    if (!known || file[1] > 1)
        error = "a .tga of a kind that is not read: kind " + std::to_string(file[2]) + ", " + std::to_string(bits) +
                " bits, colours of " + std::to_string(colourBits);
    else if (width == 0 || height == 0)
        error = "a side of 0 points";
    else if (std::max(width, height) > MOST_SIDE)
        error = TooLarge(std::max(width, height));
    if (!error.empty())
        return std::nullopt;

    const std::size_t paletteAt = HEADER + file[0], colourBytes = (colourBits + 7) / 8;
    const std::size_t begin = paletteAt + (hasPalette ? colours * colourBytes : 0);
    const std::size_t all = std::size_t{width} * height, unit = (bits + 7) / 8;
    const std::size_t stride = (std::size_t{width} * bits + 7) / 8;
    // The least that so many points can take, so that a small file never asks for much memory. A packet holds at most
    // 128.
    const std::size_t least = packed ? (all + 127) / 128 * (1 + unit) : bits == 4 ? stride * height : all * unit;
    if (begin > size || size - begin < least)
    {
        error = TOO_SHORT;
        return std::nullopt;
    }
    const auto pointOf = [&](std::uint32_t value)
    {
        const std::uint32_t at = value - firstColour; // Below the first one is far beyond the last.
        return at < colours ? ColourOf(file + paletteAt + at * colourBytes, colourBits) : BLACK;
    };
    const auto read = [&](const std::uint8_t* b) -> Point
    {
        if (kind == 1)
            return pointOf(bits == 16 ? Word(b) : b[0]);
        if (kind == 3)
            return {b[0], b[0], b[0], 255};
        return ColourOf(b, bits);
    };

    std::vector<std::uint8_t> points(all * 4);
    std::size_t done = 0;
    const auto put = [&](const Point& p)
    {
        const std::size_t x = done % width, y = done / width;
        const std::size_t to = (topFirst ? y : height - 1 - y) * width + (rightFirst ? width - 1 - x : x);
        std::memcpy(&points[to * 4], p.data(), 4);
        ++done;
    };
    const std::uint8_t *from = file + begin, *const end = file + size;
    if (bits == 4)
        for (std::size_t y = 0; y < height; ++y)
            for (std::size_t x = 0; x < width; ++x)
                put(pointOf(from[y * stride + x / 2] >> (x % 2 ? 0 : 4) & 15u));
    else if (!packed)
        for (std::size_t i = 0; i < all; ++i)
            put(read(from + i * unit));
    // A packet can go on in the next row.
    while (done < all)
    {
        if (from == end)
            break;
        const std::uint8_t head = *from++;
        std::size_t count = std::min<std::size_t>((head & 127u) + 1u, all - done);
        const bool run = (head & 128) != 0;
        if (static_cast<std::size_t>(end - from) < (run ? unit : count * unit))
            break;
        const Point first = read(from);
        for (std::size_t i = 0; i < count; ++i)
            put(run ? first : read(from + i * unit));
        from += run ? unit : count * unit;
    }
    if (done < all)
    {
        error = TOO_SHORT;
        return std::nullopt;
    }
    return Alone(Format::Bgra8, width, height, std::move(points));
}
} // namespace septim::pictures::detail
