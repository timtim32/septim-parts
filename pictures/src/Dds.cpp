#include "Dds.h"

#include <algorithm>

namespace septim::pictures::detail
{
namespace
{
// Where things are in the file, and what the bits mean. [doc] Microsoft, "DDS_HEADER structure" and "DDS_PIXELFORMAT
// structure".
constexpr std::size_t HEADER = 128; // With the four letters before it.
constexpr std::size_t HEADER_SIZE = 4, FLAGS = 8, HEIGHT = 12, WIDTH = 16, DEPTH = 24, LEVELS = 28;
constexpr std::size_t FORMAT_FLAGS = 80, LETTERS = 84, BITS = 88, RED = 92, GREEN = 96, BLUE = 100, ALPHA = 104;
constexpr std::size_t MORE_CAPABILITIES = 112;
constexpr std::uint32_t HAS_LEVELS = 0x20000;
constexpr std::uint32_t WITH_ALPHA = 0x1, ONLY_ALPHA = 0x2, BY_LETTERS = 0x4, COLOURS = 0x40, GREY = 0x20000,
                        SIGNED = 0x80000;
constexpr std::uint32_t CUBE = 0x200, ALL_FACES = 0xFC00, VOLUME = 0x200000;

std::uint32_t Number(const std::uint8_t* file, std::size_t at)
{
    return file[at] | std::uint32_t{file[at + 1]} << 8 | std::uint32_t{file[at + 2]} << 16 |
           std::uint32_t{file[at + 3]} << 24;
}

constexpr std::uint32_t Letters(char a, char b, char c, char d)
{
    return static_cast<std::uint32_t>(a) | static_cast<std::uint32_t>(b) << 8 | static_cast<std::uint32_t>(c) << 16 |
           static_cast<std::uint32_t>(d) << 24;
}

struct ByLetters
{
    std::uint32_t letters;
    Format format;
};
// The numbers are those of Direct3D 9, which stand there instead of letters. [doc] Microsoft, "D3DFORMAT enumeration".
constexpr ByLetters LETTERED[] = {
    {Letters('D', 'X', 'T', '1'), Format::Dxt1},
    {Letters('D', 'X', 'T', '2'), Format::Dxt2},
    {Letters('D', 'X', 'T', '3'), Format::Dxt3},
    {Letters('D', 'X', 'T', '4'), Format::Dxt4},
    {Letters('D', 'X', 'T', '5'), Format::Dxt5},
    {111, Format::Half1},
    {112, Format::Half2},
    {113, Format::Half4},
    {114, Format::Float1},
    {115, Format::Float2},
    {116, Format::Float4},
};

struct ByBits
{
    std::uint32_t kind, bits, red, green, blue, alpha;
    Format format;
};
constexpr ByBits MASKED[] = {
    {COLOURS, 32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000, Format::Bgra8},
    {COLOURS, 32, 0xFF0000, 0xFF00, 0xFF, 0, Format::Bgrx8},
    {COLOURS, 32, 0xFF, 0xFF00, 0xFF0000, 0xFF000000, Format::Rgba8},
    {COLOURS, 32, 0xFF, 0xFF00, 0xFF0000, 0, Format::Rgbx8},
    {COLOURS, 24, 0xFF0000, 0xFF00, 0xFF, 0, Format::Bgr8},
    {COLOURS, 24, 0xFF, 0xFF00, 0xFF0000, 0, Format::Rgb8},
    {COLOURS, 16, 0xF800, 0x7E0, 0x1F, 0, Format::R5G6B5},
    {COLOURS, 16, 0x7C00, 0x3E0, 0x1F, 0x8000, Format::A1Rgb5},
    {COLOURS, 16, 0x7C00, 0x3E0, 0x1F, 0, Format::X1Rgb5},
    {COLOURS, 16, 0xF00, 0xF0, 0xF, 0xF000, Format::A4Rgb4},
    {COLOURS, 16, 0xF00, 0xF0, 0xF, 0, Format::X4Rgb4},
    {GREY, 8, 0xFF, 0, 0, 0, Format::Grey8},
    {GREY, 16, 0xFFFF, 0, 0, 0, Format::Grey16},
    {GREY, 16, 0xFF, 0, 0, 0xFF00, Format::Grey8A8},
    {ONLY_ALPHA, 8, 0, 0, 0, 0xFF, Format::A8},
    {SIGNED, 16, 0xFF, 0xFF00, 0, 0, Format::Signed8x2},
};

std::optional<Format> FormatOf(const std::uint8_t* file, std::string& error)
{
    const std::uint32_t flags = Number(file, FORMAT_FLAGS);
    if (flags & BY_LETTERS)
    {
        const std::uint32_t letters = Number(file, LETTERS);
        for (const ByLetters& l : LETTERED)
            if (l.letters == letters)
                return l.format;
        error = "a format that is not known: ";
        const bool readable =
            std::all_of(file + LETTERS, file + LETTERS + 4, [](std::uint8_t c) { return c >= ' ' && c <= '~'; });
        error += readable ? std::string(file + LETTERS, file + LETTERS + 4) : "number " + std::to_string(letters);
        return std::nullopt;
    }
    const std::uint32_t kind = flags & (COLOURS | GREY | ONLY_ALPHA | SIGNED), bits = Number(file, BITS);
    // Some programs leave numbers in masks that do not count for their kind of picture.
    const std::uint32_t red = kind == ONLY_ALPHA ? 0 : Number(file, RED);
    const std::uint32_t green = kind == GREY || kind == ONLY_ALPHA ? 0 : Number(file, GREEN);
    const std::uint32_t blue = kind == COLOURS ? Number(file, BLUE) : 0;
    const std::uint32_t alpha = (flags & (WITH_ALPHA | ONLY_ALPHA)) && kind != SIGNED ? Number(file, ALPHA) : 0;
    for (const ByBits& m : MASKED)
        if (m.kind == kind && m.bits == bits && m.red == red && m.green == green && m.blue == blue && m.alpha == alpha)
            return m.format;
    error = "a format that is not known: " + std::to_string(bits) + " bits, of a kind that is not read";
    return std::nullopt;
}

std::uint32_t Smaller(std::uint32_t side, std::uint32_t level) { return std::max(side >> level, 1u); }
} // namespace

std::optional<Picture> ReadDds(const std::uint8_t* file, std::size_t size, const Setting& setting, std::string& error)
{
    if (size < HEADER)
        error = "the file ends inside its header";
    else if (Number(file, HEADER_SIZE) != HEADER - 4)
        error = "the header has another length than it should";
    if (!error.empty())
        return std::nullopt;

    Picture p;
    p.fileWidth = std::max(Number(file, WIDTH), 1u);
    p.fileHeight = std::max(Number(file, HEIGHT), 1u);
    const std::uint32_t more = Number(file, MORE_CAPABILITIES), depth = Number(file, DEPTH);
    if (more & CUBE)
    {
        p.shape = Shape::Cube;
        p.faces = 6;
        if ((more & ALL_FACES) != ALL_FACES)
            error = "a cube that does not have all six sides";
        else if (p.fileWidth != p.fileHeight)
            error = "a cube with sides that are not square";
    }
    else if ((more & VOLUME) && depth > 1)
    {
        p.shape = Shape::Volume;
        p.fileDepth = depth;
    }
    const std::uint32_t largest = std::max({p.fileWidth, p.fileHeight, p.fileDepth});
    if (error.empty() && largest > MOST_SIDE)
        error = "a side of " + std::to_string(largest) + " points is too large";
    if (!error.empty())
        return std::nullopt;
    const std::optional<Format> format = FormatOf(file, error);
    if (!format)
        return std::nullopt;
    p.format = *format;

    const std::uint32_t said = Number(file, FLAGS) & HAS_LEVELS ? std::max(Number(file, LEVELS), 1u) : 1;
    std::uint32_t fit = 1;
    while (largest >> fit)
        ++fit;
    const std::uint32_t levels = std::min(said, fit);

    // From here on every side is at most MOST_SIDE, so that a sum of bytes stays far below what 64 bits can hold. The
    // levels that do not fit the size count as 1 by 1 for where the next face begins.
    std::uint64_t begins[15] = {}, bytes[15] = {}, face = 0;
    for (std::uint32_t l = 0; l < levels; ++l)
    {
        begins[l] = face;
        bytes[l] = LevelBytes(p.format, Smaller(p.fileWidth, l), Smaller(p.fileHeight, l), Smaller(p.fileDepth, l));
        face += bytes[l];
    }
    face += std::uint64_t{said - levels} * UnitBytes(p.format);

    // Only the levels that are whole on every face. The last face ends last.
    const std::uint64_t there = size - HEADER, last = face * (p.faces - 1);
    std::uint32_t whole = 0;
    while (whole < levels && last + begins[whole] + bytes[whole] <= there)
        ++whole;
    if (whole == 0)
    {
        error = p.faces > 1 ? "the file ends inside the first level of a side" : "the file ends inside its first level";
        return std::nullopt;
    }
    if (whole < levels)
        p.note = "the file is too short: " + std::to_string(whole) + " of its " + std::to_string(levels) +
                 " levels are there";
    else if (said > levels)
        p.note = "the file says that it has " + std::to_string(said) + " levels, and its size has only " +
                 std::to_string(levels);

    const std::uint32_t keep = std::max(setting.keepAtLeast, 1u);
    if (p.shape == Shape::Flat && whole > keep)
        p.leftOut = std::min(setting.leaveOut, whole - keep);
    p.levels = whole - p.leftOut;
    p.width = Smaller(p.fileWidth, p.leftOut);
    p.height = Smaller(p.fileHeight, p.leftOut);
    p.depth = p.fileDepth;
    p.all.reserve(std::size_t{p.faces} * p.levels);
    for (std::uint32_t f = 0; f < p.faces; ++f)
        for (std::uint32_t l = p.leftOut; l < whole; ++l)
            p.all.push_back({file + HEADER + static_cast<std::size_t>(face * f + begins[l]),
                             static_cast<std::size_t>(bytes[l]), Smaller(p.fileWidth, l), Smaller(p.fileHeight, l),
                             Smaller(p.fileDepth, l)});
    return p;
}
} // namespace septim::pictures::detail
