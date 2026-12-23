// Reading .dds files, on files made here. What is expected follows from pictures/BEHAVIOUR.md.
#include "Check.h"
#include "Made.h"

#include <algorithm>
#include <string>

using namespace septim::pictures;
using namespace made;

namespace
{
std::optional<Picture> Read(const Bytes& file, const Setting& setting = {})
{
    std::string error;
    std::optional<Picture> p = septim::pictures::Read(file.data(), file.size(), "made.dds", setting, error);
    CHECK_EQ(p.has_value(), error.empty()); // Either a picture or a reason.
    return p;
}
std::string ErrorOf(const Bytes& file, std::string_view name = "made.dds")
{
    std::string error;
    return septim::pictures::Read(file.data(), file.size(), name, {}, error) ? "" : error;
}

// Where each level begins, counted from the end of the header.
std::vector<std::size_t> Begins(const Picture& p, const Bytes& file)
{
    std::vector<std::size_t> list;
    for (const Level& l : p.all)
        list.push_back(static_cast<std::size_t>(l.bytes - file.data()) - 128);
    return list;
}
std::vector<std::size_t> Sizes(const Picture& p)
{
    std::vector<std::size_t> list;
    for (const Level& l : p.all)
        list.push_back(l.size);
    return list;
}
using List = std::vector<std::size_t>;
} // namespace

TEST_CASE("dds: every format, with one level and with all of them")
{
    CHECK_EQ(sizeof(KINDS) / sizeof(KINDS[0]), FORMATS);
    // The bytes of 8x8, 4x4, 2x2 and 1x1 points.
    const auto sizes = [](Format f) -> List
    {
        if (f == Format::Dxt1)
            return {32, 8, 8, 8};
        if (IsDxt(f))
            return {64, 16, 16, 16};
        const std::size_t u = UnitBytes(f);
        return {64 * u, 16 * u, 4 * u, u};
    };
    for (const Kind& k : KINDS)
    {
        const List s = sizes(k.format);
        const Bytes one = Dds(k, 8, 8, 0, s[0]), all = Dds(k, 8, 8, 4, s[0] + s[1] + s[2] + s[3]);
        const auto first = Read(one), whole = Read(all);
        REQUIRE(first && whole);
        CHECK_EQ(NameOf(first->format), std::string(NameOf(k.format)));
        CHECK(first->shape == Shape::Flat && first->faces == 1 && first->levels == 1);
        CHECK((Sizes(*first) == List{s[0]}));
        CHECK(first->note.empty() && whole->note.empty());
        CHECK_EQ(whole->levels, 4u);
        CHECK((Sizes(*whole) == s));
        CHECK((Begins(*whole, all) == List{0, s[0], s[0] + s[1], s[0] + s[1] + s[2]}));
        CHECK_EQ(whole->At(2).width, 2u);
        CHECK(whole->width == 8 && whole->height == 8 && whole->depth == 1);
    }
}

TEST_CASE("dds: the bytes of a level")
{
    CHECK_EQ(LevelBytes(Format::Dxt1, 1, 1), 8u);
    CHECK_EQ(LevelBytes(Format::Dxt5, 5, 9), 96u);
    CHECK_EQ(LevelBytes(Format::Bgr8, 5, 3), 45u); // Rows are not padded.
    CHECK_EQ(LevelBytes(Format::Float4, 65536, 65536, 65536), std::uint64_t{1} << 52);
}

TEST_CASE("dds: sides that are no power of two, that are not equal, and of 0")
{
    // 13x5, 6x2, 3x1, 1x1.
    const Bytes odd = Dds(KindOf(Format::Bgra8), 13, 5, 4, 4 * (65 + 12 + 3 + 1));
    const auto p = Read(odd);
    REQUIRE(p);
    CHECK((Sizes(*p) == List{260, 48, 12, 4}));
    CHECK(p->At(1).width == 6 && p->At(1).height == 2 && p->At(3).width == 1 && p->At(3).height == 1);
    const Bytes blocks = Dds(KindOf(Format::Dxt1), 13, 5, 2, 8 * (8 + 2));
    const auto q = Read(blocks);
    REQUIRE(q);
    CHECK((Sizes(*q) == List{64, 16}));
    const Bytes nothing = Dds(KindOf(Format::Dxt5), 0, 0, 0, 16);
    const auto r = Read(nothing);
    REQUIRE(r);
    CHECK(r->width == 1 && r->height == 1 && r->fileWidth == 1 && r->levels == 1);
}

TEST_CASE("dds: what does not count in the header")
{
    // The flags, but for the one of the levels, and the capabilities.
    Bytes b = Dds(KindOf(Format::Dxt5), 4, 4, 3, 48);
    Put(b, 108, 0);
    Put(b, 8, 0x20000);
    CHECK_EQ(Read(b).value_or(Picture()).levels, 3u);
    Put(b, 8, 0xFFFFFFFF & ~0x20000u);
    CHECK_EQ(Read(b).value_or(Picture()).levels, 1u);
    Put(b, 8, 0x20000);
    Put(b, 28, 0); // No levels at all is one.
    CHECK_EQ(Read(b).value_or(Picture()).levels, 1u);

    // A mask that means nothing for the kind of picture, and one for alpha without the flag for it.
    Bytes grey = Dds(KindOf(Format::Grey8), 2, 2, 0, 4);
    Put(grey, 96, 0xFF);
    Put(grey, 100, 0xFF);
    CHECK(Read(grey).value_or(Picture()).format == Format::Grey8);
    Bytes solid = Dds(KindOf(Format::Bgrx8), 2, 2, 0, 16);
    Put(solid, 104, 0xFF000000);
    CHECK(Read(solid).value_or(Picture()).format == Format::Bgrx8);

    // A volume of depth 1 is flat.
    Bytes flat = Dds(KindOf(Format::Bgra8), 2, 2, 0, 16);
    Put(flat, 112, 0x200000);
    Put(flat, 24, 1);
    CHECK(Read(flat).value_or(Picture()).shape == Shape::Flat);
}

TEST_CASE("dds: cubes and volumes")
{
    Bytes cube = Dds(KindOf(Format::Dxt1), 8, 8, 4, 6 * 56);
    Put(cube, 112, 0xFE00);
    const auto p = Read(cube);
    REQUIRE(p);
    CHECK(p->shape == Shape::Cube && p->faces == 6 && p->levels == 4 && p->all.size() == 24);
    CHECK_EQ(p->At(0, 5).bytes - cube.data(), 128 + 5 * 56);
    CHECK_EQ(p->At(3, 2).bytes - cube.data(), 128 + 2 * 56 + 48);

    // What the last side lacks, no side has.
    Bytes shorter = cube;
    shorter.resize(shorter.size() - 9);
    const auto q = Read(shorter);
    REQUIRE(q);
    CHECK(q->levels == 2 && q->all.size() == 12 && !q->note.empty());
    CHECK_EQ(q->At(0, 1).bytes - shorter.data(), 128 + 56); // The sides stay where they are.
    shorter.resize(128 + 5 * 56 + 31);
    CHECK(!ErrorOf(shorter).empty());
    Put(cube, 112, 0x7E00);
    CHECK_EQ(ErrorOf(cube), "a cube that does not have all six sides");
    Bytes notSquare = Dds(KindOf(Format::Dxt1), 8, 4, 1, 6 * 16);
    Put(notSquare, 112, 0xFE00);
    CHECK(!ErrorOf(notSquare).empty());

    // 4x4x6, 2x2x3, 1x1x1.
    Bytes volume = Dds(KindOf(Format::Grey8), 4, 4, 3, 96 + 12 + 1);
    Put(volume, 112, 0x200000);
    Put(volume, 24, 6);
    const auto v = Read(volume, {2, 1}); // The setting is for flat pictures only.
    REQUIRE(v);
    CHECK(v->shape == Shape::Volume && v->depth == 6 && v->fileDepth == 6 && v->levels == 3 && v->leftOut == 0);
    CHECK((Sizes(*v) == List{96, 12, 1}));
    CHECK_EQ(v->At(1).depth, 3u);
}

TEST_CASE("dds: the setting for textures leaves out the largest levels")
{
    // 16x16 with 5 levels.
    const Bytes file = Dds(KindOf(Format::Dxt1), 16, 16, 5, 128 + 32 + 24);
    const auto left = [&](std::uint32_t leaveOut, std::uint32_t keep)
    {
        const auto p = Read(file, {leaveOut, keep});
        if (!p || p->levels + p->leftOut != 5 || p->all.size() != p->levels || p->fileWidth != 16 ||
            p->width != 16u >> p->leftOut || p->width != p->At(0).width)
            return 99u;
        return p->leftOut;
    };
    CHECK_EQ(left(0, 1), 0u);
    CHECK_EQ(left(1, 1), 1u);
    CHECK_EQ(left(2, 1), 2u);
    CHECK_EQ(left(2, 3), 2u);
    CHECK_EQ(left(2, 4), 1u);
    CHECK_EQ(left(2, 5), 0u);
    CHECK_EQ(left(2, 9), 0u);
    CHECK_EQ(left(9, 0), 4u);
    CHECK_EQ(left(0xFFFFFFFF, 0xFFFFFFFF), 0u);
    CHECK_EQ(Read(file, {1, 1}).value_or(Picture()).At(0).bytes - file.data(), 128 + 128);

    // One level, as menus have, stays. So does what is left of a file that is too short.
    CHECK_EQ(Read(Dds(KindOf(Format::Dxt1), 16, 16, 0, 128), {2, 1}).value_or(Picture()).leftOut, 0u);
    CHECK_EQ(Read(Dds(KindOf(Format::Dxt1), 16, 16, 5, 140), {2, 1}).value_or(Picture()).leftOut, 0u);
}

TEST_CASE("dds: files that are too short, too long, or say too much")
{
    const Bytes whole = Dds(KindOf(Format::Dxt5), 8, 8, 4, 64 + 48);
    for (std::size_t size = 0; size <= whole.size(); ++size)
    {
        // In memory of exactly this size, so that a tool that watches memory sees every byte read too many.
        const Bytes cut(whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(size));
        const std::uint32_t levels = size < 192 ? 0 : 1 + static_cast<std::uint32_t>(size - 192) / 16;
        const auto p = Read(cut);
        CHECK_EQ(p ? p->levels : 0, levels);
        if (p)
            CHECK_EQ(p->note.empty(), size == whole.size());
    }
    Bytes more = whole;
    more.resize(more.size() + 16);
    CHECK_EQ(Read(more).value_or(Picture()).levels, 4u);

    // More levels than the size has: those that fit are used, and a cube's next side comes after all of them.
    Bytes many = Dds(KindOf(Format::Dxt5), 4, 4, 5, 16 * 5 * 6);
    CHECK_EQ(Read(many).value_or(Picture()).levels, 3u);
    CHECK(!Read(many).value_or(Picture()).note.empty());
    Put(many, 112, 0xFE00);
    const auto cube = Read(many);
    REQUIRE(cube);
    CHECK_EQ(cube->At(0, 1).bytes - many.data(), 128 + 80);
    Put(many, 28, 0xFFFFFFFF);
    CHECK(!ErrorOf(many).empty());
}

TEST_CASE("dds: what is refused, and why")
{
    const Bytes good = Dds(KindOf(Format::Dxt5), 4, 4, 0, 16);
    CHECK_EQ(ErrorOf(good), "");
    CHECK_EQ(ErrorOf(good, "made.tga"), ""); // The first bytes count, not the name.
    CHECK(!ErrorOf({}).empty());
    Bytes b = good;
    b[0] = 'X';
    CHECK(!ErrorOf(b).empty());
    b = good;
    Put(b, 4, 100);
    CHECK(!ErrorOf(b).empty());
    b = good;
    Put(b, 16, 16385);
    CHECK_EQ(ErrorOf(b), "a side of 16385 points is too large");
    Put(b, 16, 0xFFFFFFFF);
    CHECK(!ErrorOf(b).empty());
    for (const std::uint32_t letters : {Letters("DX10"), Letters("ATI2"), 0u, 36u})
    {
        b = good;
        Put(b, 84, letters);
        CHECK(!ErrorOf(b).empty());
    }
    Put(b, 84, Letters("ATI2"));
    CHECK_EQ(ErrorOf(b), "a format that is not known: ATI2");
    // With a palette, four signed numbers, and grey that says it is a colour.
    for (const Kind& k : {Kind{Format::A8, 0x60, 0, 8, 0, 0, 0, 0},
                          Kind{Format::A8, 0x80000, 0, 32, 0xFF, 0xFF00, 0xFF0000, 0xFF000000},
                          Kind{Format::A8, 0x40, 0, 8, 0xFF, 0, 0, 0}, Kind{Format::A8, 0, 0, 0, 0, 0, 0, 0}})
        CHECK(!ErrorOf(Dds(k, 4, 4, 0, 64)).empty());
    // The largest size that is taken, without its points.
    CHECK(!ErrorOf(Dds(KindOf(Format::Float4), 16384, 16384, 15, 0)).empty());
}

TEST_CASE("damaged: a .dds with any change gives a picture inside the file, or a reason")
{
    std::uint32_t random = 1;
    const auto next = [&random]
    {
        random ^= random << 13;
        random ^= random >> 17;
        random ^= random << 5;
        return random;
    };
    constexpr std::uint32_t WORDS[] = {0,       1,     2,      3,        0x7FFFFFFF, 0x80000000, 0xFFFFFFFF,
                                       0x20000, 0x200, 0xFE00, 0x200000, 16384,      16385,      65536,
                                       4,       0x40,  0x41,   32,       124,        113};
    int pictures = 0;
    for (int i = 0; i < 60000; ++i)
    {
        const Kind& kind = KINDS[next() % FORMATS];
        const std::size_t data = next() % 600;
        Bytes file = Dds(kind, 1 + next() % 20, 1 + next() % 20, next() % 6, data);
        if (next() % 4 == 0)
            Put(file, 112, next() % 2 ? 0xFE00 : 0x200000);
        if (next() % 4 == 0)
            Put(file, 24, next() % 9);
        for (std::uint32_t changes = next() % 4; changes > 0; --changes)
        {
            if (next() % 2)
                Put(file, 4 * (next() % 32), WORDS[next() % (sizeof(WORDS) / sizeof(WORDS[0]))]);
            else
                file[next() % 128] = static_cast<std::uint8_t>(next());
        }
        if (next() % 3 == 0)
            file.resize(next() % (file.size() + 1));
        file.shrink_to_fit();
        const auto p = Read(file, {next() % 4, next() % 4});
        if (!p)
            continue;
        ++pictures;
        bool good = p->levels > 0 && p->all.size() == std::size_t{p->faces} * p->levels && p->all.size() <= 90;
        const std::uint8_t* end = file.data() + 128;
        for (const Level& l : p->all) // In order, whole, and none over another.
        {
            good = good && l.bytes >= end && l.size == LevelBytes(p->format, l.width, l.height, l.depth) && l.size > 0;
            end = l.bytes + l.size;
        }
        good = good && end <= file.data() + file.size();
        CHECK(good);
    }
    CHECK(pictures > 10000);
}
