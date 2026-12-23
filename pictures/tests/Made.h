// Makes the bytes of picture files for the tests.
#ifndef SEPTIM_PICTURES_TESTS_MADE_H
#define SEPTIM_PICTURES_TESTS_MADE_H

#include "septim/pictures/Picture.h"

#include <cstdint>
#include <vector>

namespace made
{
using Bytes = std::vector<std::uint8_t>;

inline void Put(Bytes& to, std::size_t at, std::uint32_t number)
{
    for (std::size_t i = 0; i < 4; ++i)
        to[at + i] = static_cast<std::uint8_t>(number >> 8 * i);
}

// The part of a .dds header that says how the points are stored.
struct Kind
{
    septim::pictures::Format format;
    std::uint32_t flags, letters, bits, red, green, blue, alpha;
};

constexpr std::uint32_t Letters(const char (&l)[5])
{
    return static_cast<std::uint32_t>(l[0]) | static_cast<std::uint32_t>(l[1]) << 8 |
           static_cast<std::uint32_t>(l[2]) << 16 | static_cast<std::uint32_t>(l[3]) << 24;
}

using septim::pictures::Format;
inline constexpr Kind KINDS[] = {
    {Format::Dxt1, 4, Letters("DXT1"), 0, 0, 0, 0, 0},
    {Format::Dxt2, 4, Letters("DXT2"), 0, 0, 0, 0, 0},
    {Format::Dxt3, 4, Letters("DXT3"), 0, 0, 0, 0, 0},
    {Format::Dxt4, 4, Letters("DXT4"), 0, 0, 0, 0, 0},
    {Format::Dxt5, 4, Letters("DXT5"), 0, 0, 0, 0, 0},
    {Format::Bgra8, 0x41, 0, 32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000},
    {Format::Bgrx8, 0x40, 0, 32, 0xFF0000, 0xFF00, 0xFF, 0},
    {Format::Rgba8, 0x41, 0, 32, 0xFF, 0xFF00, 0xFF0000, 0xFF000000},
    {Format::Rgbx8, 0x40, 0, 32, 0xFF, 0xFF00, 0xFF0000, 0},
    {Format::Bgr8, 0x40, 0, 24, 0xFF0000, 0xFF00, 0xFF, 0},
    {Format::Rgb8, 0x40, 0, 24, 0xFF, 0xFF00, 0xFF0000, 0},
    {Format::R5G6B5, 0x40, 0, 16, 0xF800, 0x7E0, 0x1F, 0},
    {Format::A1Rgb5, 0x41, 0, 16, 0x7C00, 0x3E0, 0x1F, 0x8000},
    {Format::X1Rgb5, 0x40, 0, 16, 0x7C00, 0x3E0, 0x1F, 0},
    {Format::A4Rgb4, 0x41, 0, 16, 0xF00, 0xF0, 0xF, 0xF000},
    {Format::X4Rgb4, 0x40, 0, 16, 0xF00, 0xF0, 0xF, 0},
    {Format::Grey8, 0x20000, 0, 8, 0xFF, 0, 0, 0},
    {Format::Grey8A8, 0x20001, 0, 16, 0xFF, 0, 0, 0xFF00},
    {Format::A8, 0x2, 0, 8, 0, 0, 0, 0xFF},
    {Format::Grey16, 0x20000, 0, 16, 0xFFFF, 0, 0, 0},
    {Format::Signed8x2, 0x80000, 0, 16, 0xFF, 0xFF00, 0, 0},
    {Format::Half1, 4, 111, 0, 0, 0, 0, 0},
    {Format::Half2, 4, 112, 0, 0, 0, 0, 0},
    {Format::Half4, 4, 113, 0, 0, 0, 0, 0},
    {Format::Float1, 4, 114, 0, 0, 0, 0, 0},
    {Format::Float2, 4, 115, 0, 0, 0, 0, 0},
    {Format::Float4, 4, 116, 0, 0, 0, 0, 0},
};

inline const Kind& KindOf(Format format)
{
    for (const Kind& k : KINDS)
        if (k.format == format)
            return k;
    return KINDS[0];
}

// A .dds with `data` bytes after its header, each with another value than the ones beside it. `levels` 0 leaves out the
// flag that says how many there are.
inline Bytes Dds(const Kind& kind, std::uint32_t width, std::uint32_t height, std::uint32_t levels, std::size_t data)
{
    Bytes b(128 + data);
    Put(b, 0, Letters("DDS "));
    Put(b, 4, 124);
    Put(b, 8, levels ? 0x21007 : 0x1007);
    Put(b, 12, height);
    Put(b, 16, width);
    Put(b, 28, levels);
    Put(b, 76, 32);
    Put(b, 80, kind.flags);
    Put(b, 84, kind.letters);
    Put(b, 88, kind.bits);
    Put(b, 92, kind.red);
    Put(b, 96, kind.green);
    Put(b, 100, kind.blue);
    Put(b, 104, kind.alpha);
    Put(b, 108, 0x1000);
    for (std::size_t i = 0; i < data; ++i)
        b[128 + i] = static_cast<std::uint8_t>(11 + 37 * i + i / 256);
    return b;
}

// Numbers that look like chance and are the same on every machine.
struct Chance
{
    std::uint32_t state = 1;
    std::uint32_t operator()()
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
};
} // namespace made

#endif
