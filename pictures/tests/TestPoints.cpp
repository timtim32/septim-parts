// Points in every format, and packing DXT. What is expected follows from pictures/BEHAVIOUR.md and from the public
// description of the formats.
#include "Check.h"
#include "Made.h"

#include "septim/pictures/Points.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <string>

using namespace septim::pictures;
using namespace made;

namespace
{
// The first level as red, green, blue, alpha.
Bytes Colours(Format format, const Bytes& bytes, std::uint32_t width, std::uint32_t height,
              Order order = Order::RedFirst)
{
    Bytes to(std::size_t{width} * height * 4);
    CHECK(ToPoints(format, {bytes.data(), bytes.size(), width, height, 1}, order, to.data(), to.size()));
    return to;
}
std::optional<Picture> Pack(const Bytes& points, std::uint32_t width, std::uint32_t height, Format to,
                            bool levels = false, Format from = Format::Rgba8)
{
    std::string error;
    auto p = FromPoints({from, points.data(), points.size(), width, height}, to, levels, error);
    CHECK_EQ(p.has_value(), error.empty());
    return p;
}
Bytes Again(const Picture& p, std::uint32_t level = 0)
{
    const Level& l = p.At(level);
    return Colours(p.format, Bytes(l.bytes, l.bytes + l.size), l.width, l.height);
}
int Furthest(const Bytes& a, const Bytes& b, std::size_t first, std::size_t last)
{
    int most = a.size() == b.size() ? 0 : 1000;
    for (std::size_t i = 0; i < a.size() && most < 1000; ++i)
        if (i % 4 >= first && i % 4 <= last)
            most = std::max(most, std::abs(int{a[i]} - int{b[i]}));
    return most;
}

// What a card reads by ForCard is the same as what ToPoints gives, for a format of which every part is one byte.
TEST_CASE("pictures the numbers for a card")
{
    const std::uint8_t stored[4] = {10, 20, 30, 40};
    // By the number of the format: where red, green, blue and alpha stand in the bytes. -1 is nothing there, so 255.
    const auto places = [](std::uint32_t format) -> std::array<int, 4>
    {
        switch (format)
        {
        case 44:
            return {2, 1, 0, 3};
        case 37:
            return {0, 1, 2, 3};
        case 30:
            return {2, 1, 0, -1};
        case 23:
            return {0, 1, 2, -1};
        case 16:
            return {0, 1, -1, -1};
        default:
            return {0, -1, -1, -1};
        }
    };
    int seen = 0;
    for (std::size_t i = 0; i < FORMATS; ++i)
    {
        const auto format = static_cast<Format>(i);
        const CardFormat card = ForCard(format);
        for (const std::uint32_t part : card.parts)
            CHECK(part <= 6);
        if (IsDxt(format) || (card.format != 44 && card.format != 37 && card.format != 30 && card.format != 23 &&
                              card.format != 16 && card.format != 9))
            continue;
        ++seen;
        std::uint8_t points[4] = {};
        REQUIRE(ToPoints(format, {stored, UnitBytes(format), 1, 1, 1}, Order::RedFirst, points, sizeof(points)));
        for (std::size_t k = 0; k < 4; ++k)
        {
            const std::uint32_t part = card.parts[k];
            const int place = part == 0 ? places(card.format)[k] : part >= 3 ? places(card.format)[part - 3] : -1;
            const int value = part == 1 ? 0 : place < 0 ? 255 : stored[place];
            CHECK_EQ(NameOf(format) + std::to_string(points[k]), NameOf(format) + std::to_string(value));
        }
        CHECK_EQ(HasAlpha(format), points[3] != 255);
    }
    CHECK_EQ(seen, 9);
}
} // namespace

TEST_CASE("points: what each format is as red, green, blue and alpha")
{
    struct Row
    {
        Format format;
        Bytes bytes, colour;
    };
    const Row rows[] = {
        {Format::Bgra8, {1, 2, 3, 4}, {3, 2, 1, 4}},
        {Format::Bgrx8, {1, 2, 3, 4}, {3, 2, 1, 255}},
        {Format::Rgba8, {1, 2, 3, 4}, {1, 2, 3, 4}},
        {Format::Rgbx8, {1, 2, 3, 4}, {1, 2, 3, 255}},
        {Format::Bgr8, {1, 2, 3}, {3, 2, 1, 255}},
        {Format::Rgb8, {1, 2, 3}, {1, 2, 3, 255}},
        {Format::R5G6B5, {0x1F, 0x80}, {132, 0, 255, 255}}, // 16 of 31, 0 and 31
        {Format::R5G6B5, {0xE0, 0x07}, {0, 255, 0, 255}},
        {Format::A1Rgb5, {0x00, 0x7C}, {255, 0, 0, 0}},
        {Format::A1Rgb5, {0x1F, 0x80}, {0, 0, 255, 255}},
        {Format::X1Rgb5, {0xE0, 0x03}, {0, 255, 0, 255}},
        {Format::A4Rgb4, {0x21, 0x43}, {51, 34, 17, 68}},
        {Format::X4Rgb4, {0x21, 0x43}, {51, 34, 17, 255}},
        {Format::Grey8, {7}, {7, 7, 7, 255}},
        {Format::Grey8A8, {7, 9}, {7, 7, 7, 9}},
        {Format::A8, {9}, {0, 0, 0, 9}},
        {Format::Grey16, {0xFF, 0x7F}, {127, 127, 127, 255}},
        {Format::Signed8x2, {127, 0x81}, {255, 0, 255, 255}},
        {Format::Signed8x2, {64, 0x80}, {129, 0, 255, 255}},
        {Format::Half1, {0x00, 0x38}, {128, 255, 255, 255}},                        // 0.5
        {Format::Half2, {0x00, 0x40, 0x00, 0xBC}, {255, 0, 255, 255}},              // 2 and -1
        {Format::Half4, {0, 0x3C, 0, 0x34, 0, 0x7C, 0, 0x7E}, {255, 64, 255, 0}},   // 1, 0.25, endless, none
        {Format::Float1, {0, 0, 0, 0x3F}, {128, 255, 255, 255}},                    // 0.5
        {Format::Float2, {0, 0, 0x80, 0x3F, 0, 0, 0x80, 0xBF}, {255, 0, 255, 255}}, // 1 and -1
        {Format::Float4, {0, 0, 0x80, 0x3E, 0, 0, 0, 0, 0, 0, 0x80, 0x7F, 0, 0, 0xC0, 0x7F}, {64, 0, 255, 0}},
    };
    for (const Row& r : rows)
    {
        const Bytes c = Colours(r.format, r.bytes, 1, 1), swapped = Colours(r.format, r.bytes, 1, 1, Order::BlueFirst);
        CHECK_EQ(NameOf(r.format) + std::to_string(Furthest(c, r.colour, 0, 3)), NameOf(r.format) + std::string("0"));
        CHECK((swapped == Bytes{c[2], c[1], c[0], c[3]}));
    }
}

TEST_CASE("points: there and back gives the same bytes")
{
    // Every number of 16 bits, in the formats that have such numbers. Two bytes for one number of 32 bits.
    Bytes all(2 * 65536);
    for (std::size_t i = 0; i < 65536; ++i)
    {
        all[2 * i] = static_cast<std::uint8_t>(i);
        all[2 * i + 1] = static_cast<std::uint8_t>(i >> 8);
    }
    for (const Format f : {Format::R5G6B5, Format::A1Rgb5, Format::A4Rgb4, Format::Grey8A8})
    {
        const auto back = Pack(Colours(f, all, 256, 256), 256, 256, f);
        REQUIRE(back);
        CHECK(std::equal(all.begin(), all.end(), back->At(0).bytes));
    }
    // Through floats and back nothing is lost either.
    for (const Format f : {Format::Half1, Format::Grey16})
    {
        const auto wide = Pack(all, 256, 256, Format::Float4, false, f);
        REQUIRE(wide);
        const Bytes floats(wide->At(0).bytes, wide->At(0).bytes + wide->At(0).size);
        const auto back = Pack(floats, 256, 256, f, false, Format::Float4);
        REQUIRE(back);
        int wrong = 0;
        for (std::size_t i = 0; i < 65536; ++i)
        {
            const bool noNumber = f == Format::Half1 && (i & 0x7C00) == 0x7C00 && (i & 0x3FF) != 0;
            wrong += !noNumber && !std::equal(&all[2 * i], &all[2 * i] + 2, back->At(0).bytes + 2 * i);
        }
        CHECK_EQ(wrong, 0);
    }
}

TEST_CASE("points: DXT blocks as they are described")
{
    // Red 31 and blue 31 as ends, and the picks 0, 1, 2, 3 in each row.
    const Bytes four{0x00, 0xF8, 0x1F, 0x00, 0xE4, 0xE4, 0xE4, 0xE4};
    Bytes c = Colours(Format::Dxt1, four, 4, 4);
    CHECK(
        (Bytes(c.begin(), c.begin() + 16) == Bytes{255, 0, 0, 255, 0, 0, 255, 255, 170, 0, 85, 255, 85, 0, 170, 255}));
    // With the ends the other way round there are three colours and a hole.
    const Bytes three{0x1F, 0x00, 0x00, 0xF8, 0xE4, 0xE4, 0xE4, 0xE4};
    c = Colours(Format::Dxt1, three, 4, 4);
    CHECK((Bytes(c.begin(), c.begin() + 16) == Bytes{0, 0, 255, 255, 255, 0, 0, 255, 127, 0, 127, 255, 0, 0, 0, 0}));
    // The other kinds never have holes. Alpha in steps of 17.
    Bytes b{0x10, 0x32, 0x54, 0x76, 0x98, 0xBA, 0xDC, 0xFE};
    b.insert(b.end(), three.begin(), three.end());
    for (const Format f : {Format::Dxt2, Format::Dxt3})
    {
        c = Colours(f, b, 4, 4);
        CHECK((Bytes(c.begin(), c.begin() + 16) == Bytes{0, 0, 255, 0, 255, 0, 0, 17, 85, 0, 170, 34, 170, 0, 85, 51}));
        CHECK_EQ(int{c[63]}, 255);
    }
    // Eight steps of alpha, and six with 0 and 255. The picks are 0 to 7, twice.
    for (const Format f : {Format::Dxt4, Format::Dxt5})
        for (const bool eight : {true, false})
        {
            b = {static_cast<std::uint8_t>(eight ? 210 : 100),
                 static_cast<std::uint8_t>(eight ? 0 : 200),
                 0x88,
                 0xC6,
                 0xFA,
                 0x88,
                 0xC6,
                 0xFA};
            b.insert(b.end(), three.begin(), three.end());
            c = Colours(f, b, 4, 4);
            Bytes alpha;
            for (std::size_t i = 3; i < 32; i += 4)
                alpha.push_back(c[i]);
            CHECK((alpha ==
                   (eight ? Bytes{210, 0, 180, 150, 120, 90, 60, 30} : Bytes{100, 200, 120, 140, 160, 180, 0, 255})));
        }
    // A size that is no whole number of blocks leaves the rest of the last ones out.
    c = Colours(Format::Dxt1, four, 3, 1);
    CHECK((c == Bytes{255, 0, 0, 255, 0, 0, 255, 255, 170, 0, 85, 255}));
}

TEST_CASE("points: packing DXT stays near, and holes stay where they are")
{
    // One colour in a whole block comes back within what two ends of 5 and 6 bits can give.
    int furthest = 0;
    for (std::uint32_t v = 0; v < 256; ++v)
    {
        Bytes one;
        for (int i = 0; i < 16; ++i)
            one.insert(one.end(), {static_cast<std::uint8_t>(v), static_cast<std::uint8_t>(255 - v),
                                   static_cast<std::uint8_t>(v / 2), static_cast<std::uint8_t>(v)});
        const auto p = Pack(one, 4, 4, Format::Dxt5);
        REQUIRE(p);
        furthest = std::max(furthest, Furthest(Again(*p), one, 0, 2));
        CHECK_EQ(Furthest(Again(*p), one, 3, 3), 0);
    }
    CHECK(furthest <= 2);

    // What was packed once comes back almost the same: the ends are there to be found.
    Chance next;
    double off = 0;
    for (int i = 0; i < 500; ++i)
    {
        Bytes block(8);
        for (auto& b : block)
            b = static_cast<std::uint8_t>(next() >> 8);
        const Bytes c = Colours(Format::Dxt1, block, 4, 4);
        const auto p = Pack(c, 4, 4, Format::Dxt1);
        REQUIRE(p);
        const Bytes again = Again(*p);
        CHECK_EQ(Furthest(again, c, 3, 3), 0); // Every hole, and no other.
        for (std::size_t k = 0; k < c.size(); ++k)
            off += c[k | 3] ? std::pow(int{c[k]} - int{again[k]}, 2) : 0;
    }
    off = std::sqrt(off / (500 * 48));
    CHECK(off < 8);

    // A smooth change of colour and alpha.
    Bytes smooth;
    for (int y = 0; y < 32; ++y)
        for (int x = 0; x < 32; ++x)
            smooth.insert(smooth.end(), {static_cast<std::uint8_t>(8 * x), static_cast<std::uint8_t>(4 * x + 4 * y),
                                         static_cast<std::uint8_t>(255 - 8 * x), static_cast<std::uint8_t>(8 * y)});
    for (const Format f : {Format::Dxt3, Format::Dxt5})
    {
        const auto p = Pack(smooth, 32, 32, f);
        REQUIRE(p);
        CHECK(Furthest(Again(*p), smooth, 0, 2) <= 14);
        CHECK(Furthest(Again(*p), smooth, 3, 3) <= (f == Format::Dxt3 ? 8 : 2));
    }

    // Alpha that is only 0 and 255, with a step between.
    Bytes edge(64, 100);
    for (std::size_t i = 0; i < 16; ++i)
        edge[4 * i + 3] = i < 6 ? 0 : i < 8 ? 100 : 255;
    const auto p = Pack(edge, 4, 4, Format::Dxt5);
    REQUIRE(p);
    CHECK_EQ(Furthest(Again(*p), edge, 3, 3), 0);
}

TEST_CASE("points: the ends of a block of DXT fit its colours, with holes and without")
{
    // Blocks around a line between two colours, with more and more grain.
    Chance next;
    const auto chance = [&](int below) { return static_cast<int>(next() >> 8) % below; };
    for (const bool holes : {false, true})
    {
        double off = 0, count = 0;
        for (int i = 0; i < 4000; ++i)
        {
            int one[3], other[3];
            for (int c = 0; c < 3; ++c)
            {
                one[c] = chance(256);
                other[c] = chance(256);
            }
            const int grain = 1 + i % 40;
            Bytes points(64, 255);
            for (std::size_t k = 0; k < 16; ++k)
            {
                const int along = chance(101);
                for (std::size_t c = 0; c < 3; ++c)
                    points[4 * k + c] = static_cast<std::uint8_t>(std::clamp(
                        (one[c] * along + other[c] * (100 - along)) / 100 + chance(2 * grain + 1) - grain, 0, 255));
                if (holes && chance(4) == 0)
                    points[4 * k + 3] = 0;
            }
            const auto p = Pack(points, 4, 4, Format::Dxt1);
            REQUIRE(p);
            const Bytes again = Again(*p);
            std::size_t moved = 0;
            for (std::size_t k = 0; k < 16; ++k)
            {
                moved += again[4 * k + 3] != points[4 * k + 3];
                for (std::size_t c = 0; c < 3 && points[4 * k + 3]; ++c)
                {
                    const double d = int{again[4 * k + c]} - int{points[4 * k + c]};
                    off += d * d;
                    count += 1;
                }
            }
            CHECK_EQ(moved, 0u);
        }
        // What the packer gave before 26 December 2026. [measured]
        CHECK(std::sqrt(off / count) < (holes ? 13.959 : 12.813));
    }
}

TEST_CASE("points: a whole picture, and what is refused")
{
    // A volume, a cube and levels: everything is turned, and stands in memory of its own.
    std::string error;
    Bytes file = Dds(KindOf(Format::Dxt5), 8, 8, 4, (64 + 48) * 6);
    Put(file, 112, 0xFE00);
    const auto cube = Read(file.data(), file.size(), "", {}, error);
    REQUIRE(cube);
    auto points = ToPoints(*cube, Order::BlueFirst, error);
    REQUIRE(points);
    CHECK(points->format == Format::Bgra8 && points->faces == 6 && points->levels == 4 && points->all.size() == 24);
    CHECK_EQ(points->At(1, 3).size, 64u);
    const Level& l = cube->At(1, 3);
    const Bytes c = Colours(Format::Dxt5, Bytes(l.bytes, l.bytes + l.size), 4, 4, Order::BlueFirst);
    CHECK(std::equal(c.begin(), c.end(), points->At(1, 3).bytes));

    file = Dds(KindOf(Format::Grey8), 2, 2, 0, 8);
    Put(file, 24, 2);
    Put(file, 112, 0x200000);
    const auto volume = Read(file.data(), file.size(), "", {}, error);
    REQUIRE(volume);
    points = ToPoints(*volume, Order::RedFirst, error);
    REQUIRE(points);
    CHECK(points->depth == 2 && points->At(0).size == 32);
    CHECK_EQ(int{points->At(0).bytes[4 * 5]}, int{file[128 + 5]});

    // A picture that was not given by this part.
    CHECK(!ToPoints(Picture(), Order::RedFirst, error));
    CHECK(!error.empty());
    Picture wrong = *volume;
    wrong.all[0].size = 7;
    CHECK(!ToPoints(wrong, Order::RedFirst, error));

    Bytes to(64);
    const Bytes few(15);
    CHECK(!ToPoints(Format::Dxt5, {few.data(), 15, 4, 4, 1}, Order::RedFirst, to.data(), 64));
    CHECK(!ToPoints(Format::Dxt1, {few.data(), 15, 4, 4, 1}, Order::RedFirst, to.data(), 63));
    CHECK(!ToPoints(Format::Dxt1, {nullptr, 15, 4, 4, 1}, Order::RedFirst, to.data(), 64));
    CHECK(!ToPoints(Format::Dxt1, {few.data(), 15, 0, 4, 1}, Order::RedFirst, to.data(), 64));
    CHECK(!ToPoints(static_cast<Format>(99), {few.data(), 15, 1, 1, 1}, Order::RedFirst, to.data(), 64));
    CHECK(!Pack(few, 2, 2, Format::Dxt1));
    CHECK(!Pack(few, 0, 1, Format::Dxt1));
    CHECK(!Pack(few, 0xFFFFFFFF, 0xFFFFFFFF, Format::Dxt1));
}
