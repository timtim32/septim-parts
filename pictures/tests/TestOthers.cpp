// Reading .bmp and .tga files, on files made here. What is expected follows from pictures/BEHAVIOUR.md.
#include "Check.h"
#include "Made.h"

#include <algorithm>
#include <string>

using namespace septim::pictures;
using namespace made;

namespace
{
void PutShort(Bytes& to, std::size_t at, std::uint32_t number)
{
    to[at] = static_cast<std::uint8_t>(number);
    to[at + 1] = static_cast<std::uint8_t>(number >> 8);
}
// Not `insert`: GCC 12 warns there of something that does not happen.
void Append(Bytes& to, const Bytes& more)
{
    for (const std::uint8_t b : more)
        to.push_back(b);
}
Bytes Bmp(std::uint32_t width, std::uint32_t height, std::uint32_t bits, const Bytes& palette, const Bytes& rows)
{
    Bytes b(54);
    b[0] = 'B';
    b[1] = 'M';
    Put(b, 10, static_cast<std::uint32_t>(54 + palette.size()));
    Put(b, 14, 40);
    Put(b, 18, width);
    Put(b, 22, height);
    PutShort(b, 26, 1);
    PutShort(b, 28, bits);
    Append(b, palette);
    Append(b, rows);
    return b;
}
Bytes Tga(std::uint32_t kind, std::uint32_t width, std::uint32_t height, std::uint32_t bits, std::uint32_t order,
          const Bytes& points, const Bytes& palette = {}, std::uint32_t colourBits = 0, std::uint32_t firstColour = 0)
{
    Bytes b(18);
    b[0] = 3; // A name of three letters, which is skipped.
    b[2] = static_cast<std::uint8_t>(kind);
    if (colourBits)
    {
        b[1] = 1;
        PutShort(b, 3, firstColour);
        PutShort(b, 5, static_cast<std::uint32_t>(palette.size()) / ((colourBits + 7) / 8));
        b[7] = static_cast<std::uint8_t>(colourBits);
    }
    PutShort(b, 12, width);
    PutShort(b, 14, height);
    b[16] = static_cast<std::uint8_t>(bits);
    b[17] = static_cast<std::uint8_t>(order);
    Append(b, {'a', 'b', 'c'});
    Append(b, palette);
    Append(b, points);
    return b;
}
// The first level, blue first, or nothing.
Bytes First(const Bytes& file, const char* name = "made.tga")
{
    std::string error;
    const auto p = Read(file.data(), file.size(), name, {}, error);
    CHECK_EQ(p.has_value(), error.empty());
    if (!p)
        return {};
    CHECK(p->format == Format::Bgra8 && p->shape == Shape::Flat && p->width == p->fileWidth);
    CHECK((p->levels > 1) == (std::max(p->width, p->height) > 1) && p->made == p->levels - 1);
    return {p->At(0).bytes, p->At(0).bytes + p->At(0).size};
}
constexpr std::uint32_t TOP = 0x20;
} // namespace

TEST_CASE("bmp: every number of bits, and either row first")
{
    const Bytes palette{1, 2, 3, 0, 4, 5, 6, 0, 7, 8, 9, 0};
    // Three by two. Rows are filled up to four bytes, and the lowest comes first.
    const Bytes upper{1, 2, 3, 255, 4, 5, 6, 255, 7, 8, 9, 255}, lower{7, 8, 9, 255, 7, 8, 9, 255, 1, 2, 3, 255};
    Bytes expected = upper;
    expected.insert(expected.end(), lower.begin(), lower.end());
    CHECK(First(Bmp(3, 2, 4, palette, {0x22, 0x00, 0, 0, 0x01, 0x20, 0, 0})) == expected);
    CHECK(First(Bmp(3, 2, 8, palette, {2, 2, 0, 0, 0, 1, 2, 0})) == expected);
    const Bytes rows{7, 8, 9, 7, 8, 9, 1, 2, 3, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0, 0, 0};
    CHECK(First(Bmp(3, 2, 24, {}, rows)) == expected);
    CHECK(First(Bmp(3, 2, 24, {}, rows), "made.dds") == expected); // The name does not count.
    // A height below 0: the top row first.
    Bytes swapped(rows.begin() + 12, rows.end());
    swapped.insert(swapped.end(), rows.begin(), rows.begin() + 12);
    CHECK(First(Bmp(3, 0xFFFFFFFE, 24, {}, swapped)) == expected);
    // The filling of the last row may lack.
    Bytes cut = Bmp(3, 2, 24, {}, rows);
    cut.resize(cut.size() - 3);
    CHECK(First(cut) == expected);
    cut.pop_back();
    CHECK(First(cut).empty());
    // A colour that is not in the palette is black.
    CHECK((First(Bmp(1, 1, 8, palette, {3, 0, 0, 0})) == Bytes{0, 0, 0, 255}));

    // The fourth byte is the alpha, unless all of them are 0.
    CHECK((First(Bmp(2, 1, 32, {}, {1, 2, 3, 0, 4, 5, 6, 9})) == Bytes{1, 2, 3, 0, 4, 5, 6, 9}));
    CHECK((First(Bmp(2, 1, 32, {}, {1, 2, 3, 0, 4, 5, 6, 0})) == Bytes{1, 2, 3, 255, 4, 5, 6, 255}));
}

TEST_CASE("bmp: what is refused")
{
    const Bytes good = Bmp(1, 1, 24, {}, {1, 2, 3, 0});
    CHECK_EQ(First(good).size(), 4u);
    const auto with = [&good](std::size_t at, std::uint32_t number)
    {
        Bytes b = good;
        Put(b, at, number);
        return First(b);
    };
    CHECK(with(10, 0xFFFFFFFF).empty()); // Where the points begin.
    CHECK(with(14, 12).empty());         // An old header.
    CHECK(with(18, 0).empty());
    CHECK(with(18, 0x80000000).empty());
    CHECK(with(22, 0x80000000).empty());
    CHECK(with(28, 16).empty());
    CHECK(with(30, 1).empty()); // Packed.
    CHECK(with(30, 3).empty()); // Masks.
}

TEST_CASE("tga: every kind, and either row first")
{
    // Two by two. The lowest row comes first, unless the file says otherwise.
    const Bytes colours{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    const Bytes lowFirst{7, 8, 9, 255, 10, 11, 12, 255, 1, 2, 3, 255, 4, 5, 6, 255};
    const Bytes topFirst{1, 2, 3, 255, 4, 5, 6, 255, 7, 8, 9, 255, 10, 11, 12, 255};
    CHECK(First(Tga(2, 2, 2, 24, 0, colours)) == lowFirst);
    CHECK(First(Tga(2, 2, 2, 24, TOP, colours)) == topFirst);
    CHECK(First(Tga(2, 2, 2, 24, TOP, colours), "A\\B.TARGA") == topFirst);
    CHECK(First(Tga(2, 2, 2, 24, TOP, colours), "made.dds").empty());
    CHECK(First(Tga(2, 2, 2, 24, TOP, colours), "tga").empty());
    // The alpha is as it is, also when it is 0 everywhere.
    CHECK((First(Tga(2, 1, 1, 32, 8, {1, 2, 3, 0})) == Bytes{1, 2, 3, 0}));
    // 16 bits: red 31, green 16, blue 1. The extra bit does nothing.
    CHECK((First(Tga(2, 2, 1, 16, 0, {0x01, 0x7E, 0x01, 0xFE})) == Bytes{8, 132, 255, 255, 8, 132, 255, 255}));
    CHECK((First(Tga(3, 2, 1, 8, 0, {5, 6})) == Bytes{5, 5, 5, 255, 6, 6, 6, 255}));
    // With a palette of which the first colour has number 2.
    const Bytes two{1, 2, 3, 4, 5, 6, 7, 8};
    CHECK((First(Tga(1, 2, 1, 8, 0, {3, 2}, two, 32, 2)) == Bytes{5, 6, 7, 8, 1, 2, 3, 4}));
    CHECK((First(Tga(1, 2, 1, 8, 0, {1, 4}, two, 32, 2)) == Bytes{0, 0, 0, 255, 0, 0, 0, 255}));
    CHECK((First(Tga(1, 2, 1, 16, 0, {1, 0, 0, 0}, {1, 2, 3, 4, 5, 6}, 24)) == Bytes{4, 5, 6, 255, 1, 2, 3, 255}));
    CHECK((First(Tga(1, 1, 1, 8, 0, {0}, {0xFF, 0x7F}, 16)) == Bytes{255, 255, 255, 255}));
    CHECK((First(Tga(1, 3, 1, 4, 0, {0x10, 0x10}, {1, 2, 3, 4, 5, 6}, 24)) ==
           Bytes{4, 5, 6, 255, 1, 2, 3, 255, 4, 5, 6, 255}));
}

TEST_CASE("tga: packed, also when a run goes on in the next row")
{
    // Three by two: a run of four, then two as they are.
    const Bytes packed{0x83, 1, 2, 3, 0x01, 4, 5, 6, 7, 8, 9};
    const Bytes expected{1, 2, 3, 255, 1, 2, 3, 255, 1, 2, 3, 255, 1, 2, 3, 255, 4, 5, 6, 255, 7, 8, 9, 255};
    const Bytes file = Tga(10, 3, 2, 24, TOP, packed);
    CHECK(First(file) == expected);
    CHECK((First(Tga(11, 2, 1, 8, 0, {0x81, 9})) == Bytes{9, 9, 9, 255, 9, 9, 9, 255}));
    CHECK((First(Tga(9, 2, 1, 8, 0, {0x81, 0}, {1, 2, 3}, 24)) == Bytes{1, 2, 3, 255, 1, 2, 3, 255}));
    // A run that is longer than the picture stops with it.
    CHECK((First(Tga(10, 1, 1, 24, TOP, {0xFF, 1, 2, 3})) == Bytes{1, 2, 3, 255}));
    for (std::size_t size = 0; size < file.size(); ++size)
        CHECK(First(Bytes(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(size))).empty());
}

TEST_CASE("damaged: a .bmp or .tga with any change gives a picture or a reason")
{
    Chance next;
    int pictures = 0;
    for (int i = 0; i < 40000; ++i)
    {
        Bytes data(next() % 300);
        for (auto& b : data)
            b = static_cast<std::uint8_t>(next() >> 8);
        const std::uint32_t width = 1 + next() % 12, height = 1 + next() % 12;
        constexpr std::uint32_t BITS[] = {4, 8, 16, 24, 32}, TGA_KINDS[] = {1, 2, 3, 9, 10, 11};
        const std::uint32_t bits = BITS[next() % 5];
        const bool bmp = next() % 2 != 0;
        const Bytes palette(next() % 3 ? 48 : 0, 7);
        Bytes file = bmp ? Bmp(width, next() % 4 ? height : 0 - height, bits, palette, data)
                         : Tga(TGA_KINDS[next() % 6], width, height, bits, next() % 64, data, palette,
                               palette.empty() ? 0 : 24, next() % 3);
        for (std::uint32_t changes = next() % 3; changes > 0; --changes)
            file[2 + next() % (bmp ? 52 : 16)] = static_cast<std::uint8_t>(next() % 3 ? next() % 33 : next());
        if (next() % 4 == 0)
            file.resize(next() % (file.size() + 1));
        const Bytes exact(file.begin(), file.end());
        std::string error;
        const auto p = Read(exact.data(), exact.size(), "made.tga", {}, error);
        if (!p)
        {
            CHECK(!error.empty());
            continue;
        }
        ++pictures;
        std::uint32_t sum = 0;
        for (const Level& l : p->all)
        {
            CHECK_EQ(l.size, LevelBytes(p->format, l.width, l.height));
            for (std::size_t k = 0; k < l.size; ++k)
                sum += l.bytes[k];
        }
        CHECK(sum != 1);
    }
    CHECK(pictures > 5000);
}
