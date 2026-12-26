// Making the smaller levels. What is expected follows from pictures/BEHAVIOUR.md.
#include "Check.h"
#include "Dxt.h"
#include "Made.h"

#include "septim/pictures/Points.h"

#include <algorithm>
#include <cmath>
#include <string>

using namespace septim::pictures;
using namespace made;

namespace
{
std::optional<Picture> Read(const Bytes& file, const Setting& setting = {})
{
    std::string error;
    return septim::pictures::Read(file.data(), file.size(), "made.dds", setting, error);
}
Bytes Colours(const Picture& p, std::uint32_t level, std::uint32_t face = 0)
{
    const Level& l = p.At(level, face);
    Bytes to(std::size_t{l.width} * l.height * 4);
    CHECK(ToPoints(p.format, l, Order::RedFirst, to.data(), to.size()));
    return to;
}
// How large a part of a level is solid.
double Solid(const Picture& p, std::uint32_t level)
{
    const Bytes c = Colours(p, level);
    double solid = 0;
    for (std::size_t i = 3; i < c.size(); i += 4)
        solid += c[i] >= 128;
    return solid * 4 / static_cast<double>(c.size());
}
} // namespace

TEST_CASE("levels: made for every format, and only when they are not there")
{
    for (const Kind& k : KINDS)
    {
        const auto first = static_cast<std::size_t>(LevelBytes(k.format, 16, 4));
        const Bytes file = Dds(k, 16, 4, 0, first);
        const auto p = Read(file);
        REQUIRE(p);
        CHECK(p->levels == 5 && p->made == 4 && p->all.size() == 5);
        CHECK(p->At(0).bytes == file.data() + 128); // The first one stays where it is.
        for (std::uint32_t l = 0; l < 5; ++l)
        {
            CHECK_EQ(p->At(l).width, 16u >> l);
            CHECK_EQ(p->At(l).height, std::max(4u >> l, 1u));
            CHECK_EQ(p->At(l).size, LevelBytes(k.format, p->At(l).width, p->At(l).height));
        }
        const auto none = Read(file, {0, 1, false});
        CHECK(none && none->levels == 1 && none->made == 0 && none->own.empty());
        // Two levels in the file: nothing is made.
        const auto two = Read(Dds(k, 16, 4, 2, first * 2));
        CHECK(two && two->levels == 2 && two->made == 0);
        // The setting leaves one of them: the others are made from that one.
        const Bytes both = Dds(k, 16, 4, 2, first * 2);
        const auto left = Read(both, {1, 1});
        REQUIRE(left);
        CHECK(left->leftOut == 1 && left->width == 8 && left->fileWidth == 16 && left->levels == 4 && left->made == 3);
        CHECK(left->At(0).bytes == both.data() + 128 + first);
    }
    const auto point = Read(Dds(KindOf(Format::Bgra8), 1, 1, 0, 4));
    CHECK(point && point->levels == 1 && point->made == 0);
    Bytes volume = Dds(KindOf(Format::Bgra8), 4, 4, 0, 256);
    Put(volume, 24, 4);
    Put(volume, 112, 0x200000);
    CHECK_EQ(Read(volume).value_or(Picture()).levels, 1u);
}

TEST_CASE("levels: the mean of four, rounded to the nearest")
{
    Bytes file = Dds(KindOf(Format::Grey8), 4, 2, 0, 8);
    const Bytes points{0, 1, 10, 20, 0, 1, 30, 41}; // Means 0.5 and 25.25, and of all 12.875.
    std::copy(points.begin(), points.end(), file.begin() + 128);
    const auto p = Read(file);
    REQUIRE(p);
    CHECK((Bytes(p->At(1).bytes, p->At(1).bytes + 2) == Bytes{1, 25}));
    CHECK_EQ(int{p->At(2).bytes[0]}, 13);

    // Three points on a row: each counts as much as the others, also at the edge.
    file = Dds(KindOf(Format::Grey8), 3, 1, 0, 3);
    file[128] = 0;
    file[129] = 30;
    file[130] = 240;
    const auto q = Read(file);
    REQUIRE(q);
    CHECK_EQ(int{q->At(1).bytes[0]}, 90);

    // Five: 0 to 2.5 and 2.5 to 5.
    file = Dds(KindOf(Format::Grey8), 5, 1, 0, 5);
    const Bytes five{100, 100, 100, 200, 200};
    std::copy(five.begin(), five.end(), file.begin() + 128);
    const auto r = Read(file);
    REQUIRE(r);
    CHECK((Bytes(r->At(1).bytes, r->At(1).bytes + 2) == Bytes{100, 180}));

    // Numbers with a point are not cut off.
    file = Dds(KindOf(Format::Float1), 2, 1, 0, 8);
    Put(file, 128, 0x41200000); // 10
    Put(file, 132, 0xC0000000); // -2
    const auto s = Read(file);
    REQUIRE(s);
    CHECK((Bytes(s->At(1).bytes, s->At(1).bytes + 4) == Bytes{0, 0, 0x80, 0x40})); // 4
}

TEST_CASE("levels: straight from the blocks of DXT is the same as by way of its points")
{
    // Loose points always go the general way. Sides that are no whole blocks do so in a file too.
    constexpr std::uint32_t SIDES[][2] = {{4, 4}, {8, 4}, {4, 16}, {32, 32}, {64, 4}, {12, 20}, {2, 2},
                                          {1, 8}, {8, 2}, {6, 8},  {8, 6},   {7, 8},  {5, 9},   {3, 3}};
    enum Blocks
    {
        ANY,
        NO_HOLES,
        ONE_COLOUR,
        CLEAR,
        SOLID,
        CLEAR_AND_SOLID,
        LAST
    };
    for (const Format format : {Format::Dxt1, Format::Dxt2, Format::Dxt3, Format::Dxt4, Format::Dxt5})
        for (const auto& side : SIDES)
            for (int blocks = ANY; blocks < LAST; ++blocks)
            {
                Bytes file = Dds(KindOf(format), side[0], side[1], 0,
                                 static_cast<std::size_t>(LevelBytes(format, side[0], side[1])));
                Chance next;
                for (std::size_t i = 128; i < file.size(); ++i)
                    file[i] = static_cast<std::uint8_t>(next() >> 8);
                for (std::size_t b = 128; b < file.size(); b += UnitBytes(format))
                {
                    std::uint8_t* colours = &file[b + (format == Format::Dxt1 ? 0 : 8)];
                    if (blocks == NO_HOLES)
                        colours[1] |= 0x80, colours[3] &= 0x7F; // The first end above the second.
                    if (blocks == ONE_COLOUR)
                        std::fill(colours + 4, colours + 8, std::uint8_t{0});
                    if (format == Format::Dxt1 || blocks < CLEAR)
                        continue;
                    // Six steps with 0 and 255, where pick 6 is 0 and pick 7 is 255. In DXT3 0 and F.
                    const bool eighths = format == Format::Dxt4 || format == Format::Dxt5;
                    if (eighths)
                        file[b] = 0, file[b + 1] = 255;
                    for (std::size_t i = b + (eighths ? 2 : 0); i < b + 8; ++i)
                        file[i] = blocks == CLEAR ? 0 : blocks == SOLID || i % 2 ? 0xFF : 0;
                }
                const auto p = Read(file);
                REQUIRE(p);
                const Bytes points = Colours(*p, 0);
                std::string error;
                const auto q =
                    FromPoints({Format::Rgba8, points.data(), points.size(), side[0], side[1]}, format, true, error);
                REQUIRE(q);
                CHECK_EQ(p->levels, q->levels);
                for (std::uint32_t l = 1; l < p->levels; ++l)
                    CHECK(std::equal(p->At(l).bytes, p->At(l).bytes + p->At(l).size, q->At(l).bytes));
            }
}

TEST_CASE("levels: each side of a cube from itself")
{
    Bytes file = Dds(KindOf(Format::Grey8), 2, 2, 0, 24);
    Put(file, 112, 0xFE00);
    for (std::size_t i = 0; i < 24; ++i)
        file[128 + i] = static_cast<std::uint8_t>(10 * (i / 4));
    const auto p = Read(file);
    REQUIRE(p);
    CHECK(p->levels == 2 && p->made == 1 && p->all.size() == 12);
    for (std::uint32_t f = 0; f < 6; ++f)
    {
        CHECK_EQ(int{p->At(1, f).bytes[0]}, int(10 * f));
        CHECK(p->At(0, f).bytes == file.data() + 128 + 4 * f);
    }
}

TEST_CASE("levels: holes neither close nor grow, and leave no dark edge")
{
    // Leaves as stripes and spots of one green, from few to many.
    for (const int leaves : {15, 30, 50, 70, 90})
    {
        constexpr std::uint32_t SIDE = 128;
        Bytes points;
        Chance next;
        std::vector<int> spots(32 * 32);
        for (int& s : spots)
            s = static_cast<int>(next() >> 8) % 100;
        for (std::uint32_t y = 0; y < SIDE; ++y)
            for (std::uint32_t x = 0; x < SIDE; ++x)
            {
                const bool leaf = spots[y / 4 * 32 + (x + y % 4) / 4 % 32] < leaves;
                points.insert(points.end(),
                              {static_cast<std::uint8_t>(leaf ? 66 : 0), static_cast<std::uint8_t>(leaf ? 130 : 0),
                               static_cast<std::uint8_t>(leaf ? 33 : 0), static_cast<std::uint8_t>(leaf ? 255 : 0)});
            }
        std::string error;
        const auto packed =
            FromPoints({Format::Rgba8, points.data(), points.size(), SIDE, SIDE}, Format::Dxt1, false, error);
        REQUIRE(packed);
        Bytes file = Dds(KindOf(Format::Dxt1), SIDE, SIDE, 0, packed->At(0).size);
        std::copy(packed->At(0).bytes, packed->At(0).bytes + packed->At(0).size, file.begin() + 128);
        const auto p = Read(file);
        REQUIRE(p);
        const double part = Solid(*p, 0);
        for (std::uint32_t l = 1; l < p->levels; ++l)
        {
            const double size = static_cast<double>(p->At(l).width) * p->At(l).height;
            const double off = std::fabs(Solid(*p, l) - part);
            // Points with the same alpha are solid together or not at all.
            CHECK_EQ(off <= std::max(0.5 / size, 0.05) + 1e-9 ? 0 : off, 0);
            const Bytes c = Colours(*p, l);
            for (std::size_t i = 0; i < c.size(); i += 4)
                if (c[i + 3])
                    CHECK(c[i] >= 62 && c[i + 1] >= 126 && c[i + 2] >= 29);
        }
    }
    // Without holes none come, whatever the colours are.
    const Bytes file = Dds(KindOf(Format::Dxt1), 64, 64, 0, 2048);
    Bytes solid = file;
    for (std::size_t b = 128; b < solid.size(); b += 8)
        solid[b + 1] |= 0x80, solid[b + 3] &= 0x7F; // The first end above the second.
    const auto p = Read(solid);
    REQUIRE(p);
    for (std::uint32_t l = 0; l < p->levels; ++l)
        CHECK_EQ(Solid(*p, l), 1.0);
}

TEST_CASE("levels: from loose points")
{
    // Faces: 32 bits, packed as DXT5 with all levels.
    Bytes points(64 * 32 * 4, 200);
    std::string error;
    const Loose loose{Format::Rgba8, points.data(), points.size(), 64, 32};
    const auto p = FromPoints(loose, Format::Dxt5, true, error);
    REQUIRE(p);
    CHECK(p->levels == 7 && p->made == 6 && p->width == 64 && p->fileHeight == 32);
    for (std::uint32_t l = 0; l < p->levels; ++l)
    {
        CHECK_EQ(p->At(l).size, LevelBytes(Format::Dxt5, p->At(l).width, p->At(l).height));
        for (const std::uint8_t v : Colours(*p, l))
            CHECK(v >= 199 && v <= 201);
    }
    // A saved game: 24 bits to 32, without levels.
    const Bytes small{1, 2, 3, 4, 5, 6};
    const auto q = FromPoints({Format::Rgb8, small.data(), 6, 2, 1}, Format::Bgra8, false, error);
    REQUIRE(q);
    CHECK((Bytes(q->At(0).bytes, q->At(0).bytes + 8) == Bytes{3, 2, 1, 255, 6, 5, 4, 255}));
    CHECK(q->levels == 1 && q->made == 0);
}

TEST_CASE("levels: halving blocks gives the same as unpacking them first")
{
    constexpr std::size_t COUNT = 500;
    for (const Format f : {Format::Dxt1, Format::Dxt2, Format::Dxt3, Format::Dxt4, Format::Dxt5})
    {
        const std::size_t size = f == Format::Dxt1 ? 8 : 16;
        Bytes blocks(COUNT * size);
        std::uint32_t chance = 7;
        for (std::uint8_t& b : blocks)
        {
            chance = chance * 1664525 + 1013904223;
            b = static_cast<std::uint8_t>(chance >> 24);
        }
        constexpr std::size_t STRIDE = COUNT * 8 + 3;
        std::vector<std::uint16_t> to(STRIDE * 2, 4321);
        detail::HalveBlocks(f, blocks.data(), COUNT, to.data(), STRIDE);
        std::size_t wrong = 0;
        for (std::size_t n = 0; n < COUNT; ++n)
        {
            std::uint8_t p[16][4];
            detail::UnpackBlock(f, &blocks[n * size], p);
            for (std::size_t i = 0; i < 16; ++i)
            {
                const std::size_t x = i / 4 % 2, y = i / 8, c = i % 4, at = 8 * y + 2 * x;
                const std::uint32_t sum = std::uint32_t{p[at][c]} + p[at + 1][c] + p[at + 4][c] + p[at + 5][c];
                wrong += to[y * STRIDE + 8 * n + 4 * x + c] != (sum * 257 + 2) / 4;
            }
        }
        CHECK_EQ(wrong, 0u);
        CHECK(to[STRIDE - 1] == 4321 && to[STRIDE * 2 - 1] == 4321); // Nothing beside its own place.
    }
}
