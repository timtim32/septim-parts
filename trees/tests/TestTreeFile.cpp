// Tests of the reader, with files made here: no game is needed. The tags stand here once more as numbers, apart from
// the reader's own table, so that a mistake in that table shows.
#include "Check.h"
#include "WriteBack.h"
#include "septim/trees/TreeFile.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <limits>
#include <memory>
#include <random>

using namespace septim::trees;

namespace
{
using Bytes = std::vector<std::uint8_t>;

class Maker
{
public:
    Bytes bytes;

    Maker& Tag(std::uint32_t v)
    {
        for (int shift = 0; shift < 32; shift += 8)
            bytes.push_back(static_cast<std::uint8_t>(v >> shift));
        return *this;
    }
    Maker& Byte(std::uint32_t tag, std::uint8_t v)
    {
        Tag(tag);
        bytes.push_back(v);
        return *this;
    }
    Maker& Int(std::uint32_t tag, std::uint32_t v) { return Tag(tag).Tag(v); }
    Maker& Float(float v)
    {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &v, 4);
        return Tag(bits);
    }
    // So many floats: v, v + 1, v + 2 and so on.
    Maker& Floats(std::uint32_t tag, float v, int count = 1)
    {
        Tag(tag);
        for (int i = 0; i < count; ++i)
            Float(v + static_cast<float>(i));
        return *this;
    }
    Maker& Text(std::uint32_t tag, const std::string& v)
    {
        Int(tag, static_cast<std::uint32_t>(v.size()));
        bytes.insert(bytes.end(), v.begin(), v.end());
        return *this;
    }
    Maker& Line(std::uint32_t tag, int low)
    {
        return Text(tag, "BezierSpline " + std::to_string(low) +
                             "\t0.5\t-1e-005\n{\n\n\t2\n\t0 1 0.6 0.8 0.25\n"
                             "\t1 0 1 0 0.75\n\n}\n");
    }
};

struct Parts
{
    std::uint32_t levels = 2, levelCount = 2, perLevel = 2;
    std::uint32_t leafKinds = 2, leafCount = 2;
    std::uint32_t frondKinds = 1, frondCount = 1;
    int balls = 1;
    bool collision = true, ending = true;
    std::string curve; // In the place of the first curve.
};

Bytes Make(const Parts& p = {})
{
    Maker m;
    m.Text(1000, "__IdvSpt_02_");
    m.Tag(1002).Text(2000, "C:\\Trees\\Bark.tga").Floats(2001, 2001).Byte(2002, 1).Floats(2003, 2003);
    m.Int(2005, 4000000000u).Floats(2006, 120).Floats(2007, 10).Int(1014, p.levelCount);
    for (std::uint32_t i = 0; i < p.levels; ++i)
    {
        m.Tag(1016);
        for (std::uint32_t tag = 6000; tag <= 6007; ++tag)
        {
            if (tag == 6000 && i == 0 && !p.curve.empty())
                m.Text(tag, p.curve);
            else
                m.Line(tag, static_cast<int>(tag + i));
        }
        m.Int(6008, 8 + i).Int(6009, 9 + i).Floats(6010, 6010).Floats(6011, 6011).Floats(6012, 6012);
        m.Floats(6013, 6013).Floats(6014, 6014).Byte(6015, 1).Byte(6016, 0).Line(6017, 6017).Tag(1017);
    }
    m.Tag(1015).Tag(1003);
    m.Tag(1004).Floats(3000, 3000).Int(3001, 3001).Floats(3002, 3002).Byte(3003, 3).Floats(3004, 3004).Byte(3009, 9);
    m.Floats(3010, 3010).Floats(3005, 3005).Byte(3006, 6).Floats(3007, 3007).Int(3008, 3008).Tag(1009);
    m.Int(1006, p.leafCount);
    for (std::uint32_t i = 0; i < p.leafKinds; ++i)
    {
        m.Tag(1007).Byte(4000, static_cast<std::uint8_t>(i)).Floats(4001, 41, 3).Floats(4002, 4002);
        m.Text(4003, "Leaf" + std::to_string(i)).Floats(4004, 44, 3).Floats(4005, 45, 3).Floats(4006, 46, 3);
        m.Floats(4007, 4007).Tag(1008);
    }
    m.Tag(1010).Tag(1005);
    m.Tag(1011).Floats(5000, 5000, 3).Floats(5001, 5001, 3).Floats(5002, 5002, 3).Floats(5003, 5003, 3);
    m.Floats(5004, 5004, 3).Floats(5005, 5005).Byte(5006, 56).Tag(1012).Tag(1001);
    m.Tag(8000).Int(8002, 8002).Floats(8003, 100, 13).Int(8004, 8004).Floats(8005, 200, 13).Floats(8006, 8006);
    m.Int(8007, 8007).Int(8008, 8008).Floats(8009, 300, 13).Tag(8001);
    m.Tag(9000).Int(9002, 9002).Floats(9003, 9003).Floats(9004, 9004).Floats(9009, 9009).Tag(9005).Int(9007, 9007);
    m.Floats(9008, 9008).Floats(9010, 9010).Int(9011, 9011).Floats(9012, 9012).Floats(9013, 9013);
    m.Floats(9014, 9014).Tag(9006).Tag(9001);
    m.Tag(11000).Int(11002, 11002).Tag(11001);
    m.Tag(10000).Int(10002, 2);
    for (int i = 0; i < 16; ++i)
        m.Float(static_cast<float>(i));
    m.Int(10003, 0).Int(10004, 0).Tag(10001);
    if (p.collision)
    {
        m.Tag(12000).Floats(12003, 70, 5);
        for (int i = 0; i < p.balls; ++i)
            m.Floats(12002, 80, 4);
        m.Tag(12001);
    }
    m.Tag(13000).Int(13002, 13002).Int(13003, 13003).Int(13004, 13004).Line(13005, 13005).Int(13006, 13006);
    m.Byte(13007, 137).Int(13009, 13009).Floats(13010, 13010).Int(13011, 13011).Int(13012, 13012);
    m.Floats(13013, 13013).Int(14007, 14007).Int(14008, 14008).Int(13008, p.frondCount);
    for (std::uint32_t i = 0; i < p.frondKinds; ++i)
    {
        m.Tag(14000).Text(14002, "Frond").Floats(14003, 14003).Floats(14004, 14004).Floats(14005, 14005);
        m.Floats(14006, 14006).Tag(14001);
    }
    m.Tag(13001).Tag(15000);
    for (std::uint32_t i = 0; i < p.perLevel; ++i)
        m.Byte(15002, static_cast<std::uint8_t>(i)).Floats(15003, 15003);
    m.Tag(15001).Tag(16000);
    for (std::uint32_t i = 0; i < p.levels; ++i)
    {
        m.Floats(16002, 16002).Int(16003, i);
        for (std::uint32_t tag = 16004; tag <= 16012; ++tag)
            m.Floats(tag, static_cast<float>(tag));
    }
    m.Tag(16001).Int(16013, 16013).Floats(16014, 16014);
    m.Tag(18000).Floats(18002, 82, 3).Floats(18003, 83, 3).Floats(18004, 84, 3).Text(18005, "Shadow").Tag(18001);
    m.Tag(19000).Text(19002, "~CF5").Tag(19001);
    m.Tag(20000).Text(20002, "Leaves").Byte(20003, 203).Byte(20004, 204).Floats(20005, 60, 8).Tag(20001);
    if (p.ending)
        m.Floats(21000, 21000).Floats(21001, 21001).Byte(22000, 220);
    return m.bytes;
}

// Reads from a block of exactly the right size, so that the address check of the compiler sees every step outside it.
std::optional<TreeFile> ReadExact(const Bytes& bytes, std::size_t size, ReadError& error)
{
    const std::unique_ptr<std::uint8_t[]> block(new std::uint8_t[size]);
    std::copy_n(bytes.begin(), size, block.get());
    return ReadTreeFile(block.get(), size, error);
}

std::optional<TreeFile> Read(const Bytes& bytes)
{
    ReadError error;
    return ReadExact(bytes, bytes.size(), error);
}

// The error for bytes that must not be read as a tree.
ReadError Refused(const Bytes& bytes)
{
    ReadError error;
    CHECK(!ReadExact(bytes, bytes.size(), error));
    CHECK(!error.message.empty());
    CHECK(error.offset <= bytes.size());
    return error;
}

std::size_t Find(const Bytes& bytes, std::uint32_t tag)
{
    const Bytes wanted = Maker().Tag(tag).bytes;
    return static_cast<std::size_t>(std::search(bytes.begin(), bytes.end(), wanted.begin(), wanted.end()) -
                                    bytes.begin());
}

bool Has(const ReadError& error, const char* text) { return error.message.find(text) != std::string::npos; }

// The points of the first curve when its text is replaced.
std::optional<Curve> ReadCurve(const std::string& text)
{
    Parts p;
    p.curve = text;
    const std::optional<TreeFile> file = Read(Make(p));
    return file ? std::optional<Curve>(file->general.levels[0].bend) : std::nullopt;
}
} // namespace

TEST_CASE("trees file: general section and branch levels")
{
    const std::optional<TreeFile> f = Read(Make());
    REQUIRE(f);
    CHECK_EQ(f->version, std::string("__IdvSpt_02_"));
    const General& g = f->general;
    CHECK_EQ(g.barkPicture, std::string("C:\\Trees\\Bark.tga"));
    CHECK_EQ(g.raw2001, 2001.f);
    CHECK_EQ(static_cast<int>(g.raw2002), 1);
    CHECK_EQ(g.raw2003, 2003.f);
    CHECK_EQ(g.seed, 4000000000u);
    CHECK_EQ(g.size, 120.f);
    CHECK_EQ(g.sizeVariation, 10.f);
    REQUIRE(g.levels.size() == 2);
    const BranchLevel& b = g.levels[1];
    const Curve* curves[] = {&b.bend,   &b.straightenStrength, &b.wind,      &b.windAlong, &b.length,
                             &b.radius, &b.radiusAlong,        &b.startAngle};
    for (int i = 0; i < 8; ++i)
        CHECK_EQ(curves[i]->low, static_cast<float>(6001 + i));
    CHECK_EQ(b.straighten.low, 6017.f);
    CHECK_EQ(b.length.high, 0.5f);
    CHECK_EQ(b.length.variation, -0.00001f);
    REQUIRE(b.length.points.size() == 2);
    CHECK_EQ(b.length.points[0].y, 1.f);
    CHECK_EQ(b.length.points[0].directionX, 0.6f);
    CHECK_EQ(b.length.points[0].directionY, 0.8f);
    CHECK_EQ(b.length.points[1].x, 1.f);
    CHECK_EQ(b.length.points[1].weight, 0.75f);
    CHECK_EQ(b.sides, 9u);
    CHECK_EQ(b.segments, 10u);
    CHECK_EQ(b.childrenFrom, 6010.f);
    CHECK_EQ(b.childrenTo, 6011.f);
    CHECK_EQ(b.children, 6012.f);
    CHECK_EQ(b.repeatAcross, 6013.f);
    CHECK_EQ(b.repeatAlong, 6014.f);
    CHECK_EQ(static_cast<int>(b.raw6015), 1);
    CHECK_EQ(static_cast<int>(b.repeatAlongWhole), 0);
}

TEST_CASE("trees file: leaves")
{
    const std::optional<TreeFile> f = Read(Make());
    REQUIRE(f);
    const Leaves& l = f->leaves;
    CHECK_EQ(l.blossomsFrom, 3000.f);
    CHECK_EQ(l.lightFrom, 3001u);
    CHECK_EQ(l.blossomChance, 3002.f);
    CHECK_EQ(static_cast<int>(l.raw3003), 3);
    CHECK_EQ(l.raw3004, 3004.f);
    CHECK_EQ(l.raw3005, 3005.f);
    CHECK_EQ(static_cast<int>(l.raw3006), 6);
    CHECK_EQ(l.spacing, 3007.f);
    CHECK_EQ(l.spacingWithin, 3008u);
    CHECK_EQ(static_cast<int>(l.darkened), 9);
    CHECK_EQ(l.dimming, 3010.f);
    REQUIRE(l.kinds.size() == 2);
    const LeafKind& k = l.kinds[1];
    CHECK_EQ(static_cast<int>(k.blossom), 1);
    CHECK_EQ(k.colour.x, 41.f);
    CHECK_EQ(k.lightVariation, 4002.f);
    CHECK_EQ(k.picture, std::string("Leaf1"));
    CHECK_EQ(k.middle.x, 44.f);
    CHECK_EQ(k.relativeSize.x, 45.f);
    CHECK_EQ(k.size.y, 47.f);
    CHECK_EQ(k.size.z, 48.f);
    CHECK_EQ(k.raw4007, 4007.f);
}

TEST_CASE("trees file: the sections in the middle")
{
    const std::optional<TreeFile> f = Read(Make());
    REQUIRE(f);
    CHECK_EQ(f->section1011.raw5000.x, 5000.f);
    CHECK_EQ(f->section1011.raw5001.x, 5001.f);
    CHECK_EQ(f->section1011.raw5002.x, 5002.f);
    CHECK_EQ(f->section1011.raw5003.x, 5003.f);
    CHECK_EQ(f->section1011.raw5004.z, 5006.f);
    CHECK_EQ(f->section1011.raw5005, 5005.f);
    CHECK_EQ(static_cast<int>(f->section1011.raw5006), 56);
    CHECK_EQ(f->section8000.raw8002, 8002u);
    CHECK_EQ(f->section8000.raw8003.values[12], 112.f);
    CHECK_EQ(f->section8000.raw8004, 8004u);
    CHECK_EQ(f->section8000.raw8005.values[0], 200.f);
    CHECK_EQ(f->section8000.raw8006, 8006.f);
    CHECK_EQ(f->section8000.raw8007, 8007u);
    CHECK_EQ(f->section8000.raw8008, 8008u);
    CHECK_EQ(f->section8000.raw8009.values[1], 301.f);
    const Section9000& n = f->section9000;
    CHECK_EQ(n.raw9002, 9002u);
    CHECK_EQ(n.branchLevels, 9007u);
    CHECK_EQ(n.leafLevels, 9011u);
    const float floats[] = {n.fade,        n.raw9004,      n.coarseBranches, n.leafGrowth,
                            n.fewerLeaves, n.fineBranches, n.raw9013,        n.raw9014};
    const float wanted[] = {9003, 9004, 9008, 9009, 9010, 9012, 9013, 9014};
    for (int i = 0; i < 8; ++i)
        CHECK_EQ(floats[i], wanted[i]);
    CHECK_EQ(f->section11000.windLevel, 11002u);
    REQUIRE(f->texturePlaces.leaves.size() == 2);
    CHECK_EQ(f->texturePlaces.leaves[1].uv[7], 15.f);
    CHECK(f->texturePlaces.fronds.empty());
    CHECK(f->texturePlaces.raw10004.empty() && !f->texturePlaces.raw10005 && !f->texturePlaces.raw10006);
}

TEST_CASE("trees file: collision shapes may be missing, and there may be several balls")
{
    Parts p;
    p.balls = 3;
    std::optional<TreeFile> f = Read(Make(p));
    REQUIRE(f && f->collision);
    REQUIRE(f->collision->cylinders.size() == 1 && f->collision->balls.size() == 3);
    CHECK_EQ(f->collision->cylinders[0].position.x, 70.f);
    CHECK_EQ(f->collision->cylinders[0].radius, 73.f);
    CHECK_EQ(f->collision->cylinders[0].height, 74.f);
    CHECK_EQ(f->collision->balls[2].centre.z, 82.f);
    CHECK_EQ(f->collision->balls[2].radius, 83.f);
    p.collision = false;
    f = Read(Make(p));
    REQUIRE(f);
    CHECK(!f->collision);
}

TEST_CASE("trees file: fronds and the last sections")
{
    const std::optional<TreeFile> f = Read(Make());
    REQUIRE(f);
    const Fronds& r = f->fronds;
    const std::uint32_t ints[] = {r.raw13002, r.raw13003, r.raw13004, r.raw13006, r.raw13009,
                                  r.raw13011, r.raw13012, r.raw14007, r.raw14008};
    const std::uint32_t wanted[] = {13002, 13003, 13004, 13006, 13009, 13011, 13012, 14007, 14008};
    for (int i = 0; i < 9; ++i)
        CHECK_EQ(ints[i], wanted[i]);
    CHECK_EQ(r.raw13005.low, 13005.f);
    CHECK_EQ(static_cast<int>(r.raw13007), 137);
    CHECK_EQ(r.raw13010, 13010.f);
    CHECK_EQ(r.raw13013, 13013.f);
    REQUIRE(r.kinds.size() == 1);
    CHECK_EQ(r.kinds[0].picture, std::string("Frond"));
    CHECK_EQ(r.kinds[0].raw14003, 14003.f);
    CHECK_EQ(r.kinds[0].raw14004, 14004.f);
    CHECK_EQ(r.kinds[0].raw14005, 14005.f);
    CHECK_EQ(r.kinds[0].raw14006, 14006.f);
    REQUIRE(f->levels15000.size() == 2 && f->levels16000.size() == 2);
    CHECK_EQ(static_cast<int>(f->levels15000[1].shiftAlong), 1);
    CHECK_EQ(f->levels15000[1].twist, 15003.f);
    const Level16000& s = f->levels16000[1];
    CHECK_EQ(s.bulges, 1u);
    const float floats[] = {
        s.ringPower,   s.bulgeSpread,          s.bulgeWidth,  s.bulgeWidthVariation,  s.bulgeRoundness,
        s.bulgeHeight, s.bulgeHeightVariation, s.bulgeLength, s.bulgeLengthVariation, s.bulgeSlope};
    const float tags[] = {16002, 16004, 16005, 16006, 16007, 16008, 16009, 16010, 16011, 16012};
    for (int i = 0; i < 10; ++i)
        CHECK_EQ(floats[i], tags[i]);
    CHECK_EQ(f->bulgeSeed, 16013u);
    CHECK_EQ(f->raw16014, 16014.f);
    CHECK_EQ(f->section18000.raw18002.x, 82.f);
    CHECK_EQ(f->section18000.raw18003.y, 84.f);
    CHECK_EQ(f->section18000.raw18004.z, 86.f);
    CHECK_EQ(f->section18000.raw18005, "Shadow");
    CHECK_EQ(f->section19000.crownText, "~CF5");
    CHECK_EQ(f->section20000.leafTexture, std::string("Leaves"));
    CHECK_EQ(static_cast<int>(f->section20000.raw20003), 203);
    CHECK_EQ(static_cast<int>(f->section20000.raw20004), 204);
    CHECK_EQ(f->section20000.raw20005.uv[7], 67.f);
    REQUIRE(f->ending);
    CHECK_EQ(f->ending->rock, 21000.f);
    CHECK_EQ(f->ending->rustle, 21001.f);
    CHECK_EQ(static_cast<int>(f->ending->branchesMove), 220);
}

TEST_CASE("trees file: written back it is the same, so nothing is lost")
{
    Parts p;
    for (int i = 0; i < 4; ++i)
    {
        p.collision = i & 1;
        p.ending = i & 2;
        p.leafKinds = p.leafCount = static_cast<std::uint32_t>(i);
        const Bytes bytes = Make(p);
        const std::optional<TreeFile> f = Read(bytes);
        REQUIRE(f);
        CHECK(detail::WriteBack(*f) == bytes);
    }
}

TEST_CASE("trees curve: numbers in every form")
{
    const std::string points = "\n{\n1\n0 0 1 0 0\n}";
    std::optional<Curve> c = ReadCurve("BezierSpline -1.5 +2 .25" + points);
    REQUIRE(c);
    CHECK_EQ(c->low, -1.5f);
    CHECK_EQ(c->high, 2.f);
    CHECK_EQ(c->variation, 0.25f);
    c = ReadCurve("BezierSpline 1e-008 3.40282e+38 0.1000000000000000000000000000001" + points);
    REQUIRE(c);
    CHECK_EQ(c->low, 1e-8f);
    CHECK_EQ(c->high, 3.40282e+38f);
    CHECK_EQ(c->variation, 0.1f);
    c = ReadCurve("BezierSpline 1e-999999999999 100000000000000000000000000 0e99999" + points);
    REQUIRE(c);
    CHECK_EQ(c->low, 0.f);
    CHECK_EQ(c->high, 1e26f);
    CHECK_EQ(c->variation, 0.f);

    // Six digits, as in the game's files: the same as what the compiler makes of them.
    std::mt19937 random(1);
    for (int i = 0; i < 2000; ++i)
    {
        const float value = static_cast<float>(static_cast<double>(random()) / 4294967296.0 - 0.5);
        char text[32];
        std::snprintf(text, sizeof text, "%.6g", static_cast<double>(value));
        c = ReadCurve("BezierSpline " + std::string(text) + " 0 0" + points);
        REQUIRE(c);
        CHECK_EQ(c->low, std::strtof(text, nullptr));
    }
}

TEST_CASE("trees curve: a wrong text is refused, with its place")
{
    const char* const wrong[] = {
        "Spline 0 1 0\n{\n1\n0 0 1 0 0\n}",
        "BezierSpline 0 1\n{\n1\n0 0 1 0 0\n}",
        "BezierSpline 0 1 0\n{\n0\n}",
        "BezierSpline 0 1 0\n{\n2\n0 0 1 0 0\n}",
        "BezierSpline 0 1 0\n{\n1\n0 0 1 0\n}",
        "BezierSpline 0,5 1 0\n{\n1\n0 0 1 0 0\n}",
        "BezierSpline 0 1 0\n{\n-1\n0 0 1 0 0\n}",
        "BezierSpline 0 1 0\n{\n1e30\n0 0 1 0 0\n}",
        "BezierSpline 0 1 0\n{\n1.5\n0 0 1 0 0\n}",
        "BezierSpline nan 1 0\n{\n1\n0 0 1 0 0\n}",
        "BezierSpline 1e39 1 0\n{\n1\n0 0 1 0 0\n}",
        "BezierSpline 1e 1 0\n{\n1\n0 0 1 0 0\n}",
        "BezierSpline 1.2.3 1 0\n{\n1\n0 0 1 0 0\n}",
        "BezierSpline - 1 0\n{\n1\n0 0 1 0 0\n}",
    };
    for (const char* text : wrong)
    {
        Parts p;
        p.curve = text;
        const Bytes bytes = Make(p);
        const ReadError e = Refused(bytes);
        CHECK(Has(e, "bend"));
        const std::size_t start = Find(bytes, 6000) + 8;
        CHECK(e.offset >= start && e.offset <= start + p.curve.size());
    }
}

TEST_CASE("trees damage: no tree file at all")
{
    ReadError e;
    CHECK(!ReadTreeFile(nullptr, 0, e));
    CHECK_EQ(e.offset, std::size_t{0});
    CHECK(Has(e, "the file ends"));
    CHECK(Has(Refused({'B', 'I', 'K', 'i', 0, 0, 0, 0}), "tag 1000"));
    CHECK(Has(Refused(Bytes(10000, 0)), "tag 1000"));
}

TEST_CASE("trees damage: counts that are not true")
{
    Parts p;
    p.levelCount = 3;
    Bytes bytes = Make(p);
    ReadError e = Refused(bytes);
    CHECK(Has(e, "only 2 found"));
    CHECK_EQ(e.offset, Find(bytes, 1015));
    p.levelCount = 1;
    CHECK(Has(Refused(Make(p)), "not known here: 1016"));
    p = {};
    p.leafCount = 0xffffffff;
    CHECK(Has(Refused(Make(p)), "4294967295 expected"));
    p = {};
    p.frondCount = 0;
    CHECK(Has(Refused(Make(p)), "not known here: 14000"));
    p = {};
    p.perLevel = 1;
    CHECK(Has(Refused(Make(p)), "2 branch levels"));
    p.perLevel = 3; // The third begins the levels anew, and then one is missing.
    CHECK(Has(Refused(Make(p)), "2 branch levels"));

    // Lengths and numbers of corners far past the end of the file.
    for (std::uint32_t tag : {2000u, 6004u, 10002u})
    {
        bytes = Make();
        const std::size_t at = Find(bytes, tag) + 4;
        std::fill_n(bytes.begin() + static_cast<std::ptrdiff_t>(at), 4, std::uint8_t{0xff});
        e = Refused(bytes);
        CHECK_EQ(e.offset, at);
        CHECK(Has(e, "fit in the file"));
    }
}

TEST_CASE("trees damage: wrong tags, values and ends")
{
    Bytes bytes = Make();
    const std::size_t at = Find(bytes, 9004);
    bytes[at + 1] ^= 1; // The next tag, 9005, would be known.
    CHECK_EQ(Refused(bytes).offset, at);

    for (float bad : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()})
    {
        bytes = Make();
        const Bytes value = Maker().Float(bad).bytes;
        const std::size_t size = Find(bytes, 2006) + 4;
        std::copy(value.begin(), value.end(), bytes.begin() + static_cast<std::ptrdiff_t>(size));
        const ReadError e = Refused(bytes);
        CHECK_EQ(e.offset, size);
        CHECK(Has(e, "size is not a number"));
    }

    // Another text at the beginning.
    bytes = Make();
    bytes[Find(bytes, 1000) + 8 + 10] = '3';
    CHECK(Has(Refused(bytes), "another version"));
}

TEST_CASE("trees mods: sections and values in any order, and the last of two counts")
{
    const Bytes made = Make();
    const auto part = [&made](std::uint32_t begin, std::uint32_t end)
    {
        const std::size_t from = Find(made, begin), to = Find(made, end) + 4;
        return Bytes(made.begin() + static_cast<std::ptrdiff_t>(from), made.begin() + static_cast<std::ptrdiff_t>(to));
    };
    Bytes other = Maker().Text(1000, "__IdvSpt_02_").bytes;
    const auto add = [&other](const Bytes& b) { other.insert(other.end(), b.begin(), b.end()); };
    // A section 1002 and 9000 with their values the other way round, before the true ones: those count.
    add(part(1011, 1012));
    add(part(1004, 1005));
    add(part(1002, 1003));
    add(Maker().Tag(1001).bytes);
    add(Maker()
            .Tag(9000)
            .Tag(9005)
            .Int(9011, 1)
            .Floats(9014, 1)
            .Tag(9006)
            .Floats(9009, 1)
            .Int(9002, 1)
            .Tag(9001)
            .bytes);
    add(part(19000, 19001));
    add(Maker().Floats(21001, 21001).Byte(22000, 220).bytes);
    add(part(16000, 16001));
    add(part(15000, 15001));
    add(part(20000, 20001));
    add(part(9000, 9001));
    for (const std::uint32_t begin : {8000u, 10000u, 11000u, 12000u, 13000u, 18000u})
        add(part(begin, begin + 1));
    add(Maker().Int(16013, 1).Int(16013, 16013).Floats(21000, 21000).Floats(16014, 16014).bytes);
    ReadError error;
    const std::optional<TreeFile> f = ReadExact(other, other.size(), error);
    CHECK_EQ(error.message, std::string());
    REQUIRE(f);
    detail::BackWriter writer;
    detail::Fields(writer, *f);
    CHECK(writer.bytes == made);
}

TEST_CASE("trees mods: what is missing after the first part has the values of the game")
{
    const Bytes made = Make();
    const std::size_t first = Find(made, 1001) + 4;
    const std::optional<TreeFile> f = Read(Bytes(made.begin(), made.begin() + static_cast<std::ptrdiff_t>(first)));
    REQUIRE(f);
    CHECK(f->section9000.branchLevels == 6 && f->section9000.leafLevels == 4);
    CHECK(f->section9000.fade == 0.07f && f->section9000.leafGrowth == 0.5f && f->section9000.fineBranches == 1);
    CHECK(f->section9000.coarseBranches == 0.5f && f->section9000.fewerLeaves == 0.3f);
    CHECK_EQ(f->section11000.windLevel, 1u);
    CHECK(f->texturePlaces.leaves.empty() && !f->collision && !f->ending);
    REQUIRE(f->levels15000.size() == 2 && f->levels16000.size() == 2);
    const Level16000& l = f->levels16000[1];
    CHECK(l.ringPower == 1 && l.bulges == 0 && l.bulgeSpread == 1 && l.bulgeWidth == 30 && l.bulgeSlope == 1);
    CHECK_EQ(f->bulgeSeed, 444u);

    // After any section, and before one that nobody knows.
    for (const std::uint32_t end :
         {8001u, 9001u, 11001u, 10001u, 12001u, 13001u, 15001u, 16001u, 18001u, 19001u, 20001u})
    {
        Bytes bytes(made.begin(), made.begin() + static_cast<std::ptrdiff_t>(Find(made, end) + 4));
        CHECK(Read(bytes));
        const Bytes more = Maker().Int(17000, 5).Tag(9000).bytes;
        bytes.insert(bytes.end(), more.begin(), more.end());
        const std::optional<TreeFile> g = Read(bytes);
        REQUIRE(g);
        CHECK_EQ(g->section9000.leafLevels, end == 8001 ? 4u : 9011u);
    }
    Bytes bytes = made;
    bytes.insert(bytes.end(), 7, std::uint8_t{0});
    CHECK(Read(bytes));

    // In the first part everything must be there.
    for (const std::uint32_t tag : {2006u, 3007u, 4005u, 6004u, 6012u})
    {
        bytes = made;
        const std::size_t at = Find(bytes, tag);
        const std::size_t size = tag == 4005 ? 16 : tag == 6004 ? 8 + bytes[at + 4] : 8;
        bytes.erase(bytes.begin() + static_cast<std::ptrdiff_t>(at),
                    bytes.begin() + static_cast<std::ptrdiff_t>(at + size));
        CHECK(Has(Refused(bytes), "is missing"));
    }
}

TEST_CASE("trees mods: tags that the game's files do not have")
{
    const Bytes made = Make();
    const auto with = [&made](std::uint32_t before, const Bytes& more)
    {
        Bytes bytes = made;
        bytes.insert(bytes.begin() + static_cast<std::ptrdiff_t>(Find(made, before)), more.begin(), more.end());
        return Read(bytes);
    };
    const std::optional<TreeFile> box = with(12003, Maker().Floats(12004, 1, 6).bytes);
    REQUIRE(box && box->collision && box->collision->boxes.size() == 1);
    CHECK(box->collision->boxes[0].position.y == 2 && box->collision->boxes[0].size.z == 6);
    CHECK((box->collision->order ==
           std::vector<CollisionShapes::Kind>{CollisionShapes::BOX, CollisionShapes::CYLINDER, CollisionShapes::BALL}));

    const std::optional<TreeFile> other = with(2005, Maker().Int(2004, 7).bytes);
    REQUIRE(other);
    CHECK(other->general.raw2004 && *other->general.raw2004 == 7);
    const std::optional<TreeFile> places = with(10003, Maker().Text(10005, "a").Byte(10006, 6).Byte(10007, 7).bytes);
    REQUIRE(places);
    CHECK(places->texturePlaces.raw10005 == std::string("a") && places->texturePlaces.raw10007 == std::uint8_t{7});

    // In 19000 a tag that nobody knows is passed over, and of two texts the last one counts.
    const std::optional<TreeFile> text = with(19002, Maker().Text(19002, "one").Tag(19003).bytes);
    REQUIRE(text);
    CHECK_EQ(text->section19000.crownText, "~CF5");
    CHECK(!with(9009, Maker().Int(9015, 0).bytes)); // Not elsewhere.
}

TEST_CASE("trees mods: curves with other spaces, and with anything after their points")
{
    for (const char* text :
         {"BezierSpline 1 2 3\r\n{\r\n\r\n\t1\r\n\t0 5 1 0 0\r\n\r\n}\r\n", "BezierSpline 1 2 3 { 1 0 5 1 0 0 }",
          "BezierSpline 1 2 3 {1 0 5 1 0 0", "BezierSpline 1 2 3\n{\n1\n0 5 1 0 0\n} made by hand, 7 8 9"})
    {
        const std::optional<Curve> c = ReadCurve(text);
        REQUIRE(c && c->points.size() == 1);
        CHECK(c->low == 1 && c->high == 2 && c->variation == 3 && c->points[0].y == 5);
    }
}

TEST_CASE("trees damage: cut off at every byte")
{
    const Bytes bytes = Make();
    // Between the sections after the first part a file may end, also in the tag of the next one.
    std::vector<std::size_t> good;
    for (const std::uint32_t end :
         {1001u, 8001u, 9001u, 11001u, 10001u, 12001u, 13001u, 15001u, 16001u, 18001u, 19001u, 20001u})
        good.push_back(Find(bytes, end) + 4);
    for (const std::uint32_t value : {16014u, 21001u, 22000u})
        good.push_back(Find(bytes, value));
    good.push_back(Find(bytes, 18000));
    for (std::size_t size = 0; size < bytes.size(); ++size)
    {
        ReadError error;
        const std::optional<TreeFile> f = ReadExact(bytes, size, error);
        const auto near = [size](std::size_t end) { return size >= end && size < end + 4; };
        CHECK_EQ(f.has_value(), std::any_of(good.begin(), good.end(), near));
        if (!f)
            CHECK(!error.message.empty() && error.offset <= size);
    }
}

// Changes good files at random for a while. The address and undefined behaviour checks of the compiler look on.
TEST_CASE("random: a changed file is refused or read, never more")
{
    std::mt19937 random(20261223);
    const auto below = [&random](std::size_t n) { return static_cast<std::size_t>(random()) % n; };
    const std::uint32_t numbers[] = {0,          1,          2,          31,    0x7f,  0xff,  0x7fffffff, 0x80000000,
                                     0xffffffff, 0x7f800000, 0x7fc00000, 1000,  1014,  1016,  1017,       6000,
                                     10002,      12002,      12003,      15002, 16002, 20001, 21000};
    const char letters[] = "0123456789.-+eE {}\n\t";
    Parts p;
    p.balls = 2;
    const Bytes whole = Make(p);
    std::size_t tried = 0, good = 0;
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (tried % 256 != 0 || std::chrono::steady_clock::now() < end)
    {
        Bytes bytes = whole;
        for (std::size_t changes = 1 + below(4); changes > 0 && !bytes.empty(); --changes)
        {
            const std::size_t at = below(bytes.size());
            const auto place = bytes.begin() + static_cast<std::ptrdiff_t>(at);
            const auto length = static_cast<std::ptrdiff_t>(below(std::min<std::size_t>(bytes.size() - at, 200)));
            switch (below(6))
            {
            case 0:
                *place = static_cast<std::uint8_t>(random());
                break;
            case 1:
                *place = static_cast<std::uint8_t>(letters[below(sizeof letters - 1)]);
                break;
            case 2:
            {
                const Bytes number = Maker().Tag(numbers[below(std::size(numbers))]).bytes;
                std::copy_n(number.begin(), std::min<std::size_t>(4, bytes.size() - at), place);
                break;
            }
            case 3:
                bytes.erase(place, place + length);
                break;
            case 4:
            {
                const Bytes piece(place, place + length);
                const std::size_t to = below(bytes.size());
                bytes.insert(bytes.begin() + static_cast<std::ptrdiff_t>(to), piece.begin(), piece.end());
                break;
            }
            default:
                bytes.resize(at);
            }
        }
        ReadError error;
        const std::optional<TreeFile> f = ReadExact(bytes, bytes.size(), error);
        ++tried;
        if (f)
        {
            ++good;
            // What was read can be written and read again.
            const Bytes again = detail::WriteBack(*f);
            const std::optional<TreeFile> second = Read(again);
            if (!second || detail::WriteBack(*second) != again)
                check::Report(false, "the same the second time", __FILE__, __LINE__, "");
        }
        else if (error.message.empty() || error.offset > bytes.size())
            check::Report(false, "an error has a reason and a place", __FILE__, __LINE__, "");
    }
    std::printf("  %zu changed files, %zu of them still good\n", tried, good);
    CHECK(tried > 1000);
    CHECK(good > 0 && good < tried);
}
