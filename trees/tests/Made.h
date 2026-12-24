// Makes tree files for the tests: their bytes, tag by tag, and what is in them for a tree that can grow.
#ifndef SEPTIM_TREES_TESTS_MADE_H
#define SEPTIM_TREES_TESTS_MADE_H

#include "septim/trees/TreeFile.h"

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace septim::trees::made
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

inline Bytes Make(const Parts& p = {})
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

// ---- A tree that can grow ----

inline Curve Flat(float value, float variation = 0)
{
    return {value, value, variation, {{0, 1, 1, 0, 0.1f}, {1, 1, 1, 0, 0.1f}}};
}
inline Curve Line(float from, float to, float variation = 0)
{
    return {from, to, variation, {{0, 0, 0.70710678f, 0.70710678f, 0}, {1, 1, 0.70710678f, 0.70710678f, 0}}};
}

inline BranchLevel Level(float length, float radius, float startAngle, std::uint32_t segments, float children)
{
    BranchLevel l;
    l.bend = Line(0, 1, 10);
    l.straightenStrength = Flat(0.3f);
    l.wind = Flat(0.4f);
    l.windAlong = Line(0, 1);
    l.length = Flat(length);
    l.radius = Flat(radius);
    l.radiusAlong = Line(1, 0);
    l.startAngle = Flat(startAngle);
    l.straighten = Flat(0.6f);
    l.sides = 5;
    l.segments = segments;
    l.children = children;
    l.childrenTo = 1;
    l.repeatAcross = l.repeatAlong = 1;
    return l;
}

inline LeafKind Kind(float width, float height)
{
    LeafKind k;
    k.colour = {1, 1, 1};
    k.middle = {0.25f, 0.4f, 0};
    k.relativeSize = {width, height, 0};
    return k;
}

// 1000 units large, with a trunk of 500, 15 branches, and 5 smaller ones with leaves on each of those.
inline TreeFile Made()
{
    TreeFile f;
    f.general.size = 100;
    f.general.levels = {Level(0.5f, 0.02f, -90, 10, 30), Level(0.2f, 0.01f, 60, 4, 25),
                        Level(0.08f, 0.004f, 45, 3, 150), Level(0.03f, 0, 90, 1, 0)};
    f.general.levels[0].childrenFrom = 0.3f;
    f.levels15000.resize(4);
    f.levels16000.resize(4);
    for (Level16000& l : f.levels16000)
        l.ringPower = 1;
    f.leaves.kinds = {Kind(0.1f, 0.05f), Kind(0.06f, 0.08f)};
    f.leaves.spacing = 0.3f;
    f.leaves.spacingWithin = 2;
    f.leaves.darkened = 1;
    f.leaves.dimming = 0.6f;
    f.section9000.branchLevels = 2;
    f.section9000.leafLevels = 3;
    f.section9000.fineBranches = 0.6f;
    f.section9000.coarseBranches = 0.1f;
    f.section9000.leafGrowth = 0.25f;
    f.section9000.fade = 0.05f;
    f.ending = Ending{0.5f, 0.75f, 0};
    return f;
}
} // namespace septim::trees::made

#endif
