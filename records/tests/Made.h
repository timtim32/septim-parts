// Makes small data files. The layout is in records/FORMAT.md.
#ifndef SEPTIM_RECORDS_TESTS_MADE_H
#define SEPTIM_RECORDS_TESTS_MADE_H

#include "../../common/files/tests/Made.h"

#include <cstring>

namespace maderecords
{
using madebytes::Bytes;
using madebytes::Put;

inline void Put(Bytes& to, float value)
{
    std::uint32_t bits;
    std::memcpy(&bits, &value, 4);
    madebytes::Put(to, bits);
}
inline Bytes Join(const std::vector<Bytes>& parts)
{
    Bytes all;
    for (const Bytes& part : parts)
        all.insert(all.end(), part.begin(), part.end());
    return all;
}

inline Bytes Field(const std::string& kind, const Bytes& bytes)
{
    Bytes all;
    if (bytes.size() > 0xFFFF)
    {
        Put(all, std::string("XXXX\4\0", 6));
        Put(all, static_cast<std::uint32_t>(bytes.size()));
    }
    Put(all, kind);
    const std::size_t size = bytes.size() > 0xFFFF ? 0 : bytes.size();
    all.push_back(static_cast<std::uint8_t>(size));
    all.push_back(static_cast<std::uint8_t>(size >> 8));
    all.insert(all.end(), bytes.begin(), bytes.end());
    return all;
}
inline Bytes Field(const std::string& kind, const std::string& text)
{
    Bytes bytes;
    Put(bytes, text + '\0');
    return Field(kind, bytes);
}
template <class... Values> Bytes Numbers(Values... values)
{
    Bytes bytes;
    (Put(bytes, values), ...);
    return bytes;
}

inline Bytes Record(const std::string& kind, std::uint32_t id, const Bytes& fields, std::uint32_t flags = 0)
{
    Bytes all;
    Put(all, kind);
    for (const std::uint32_t value : {static_cast<std::uint32_t>(fields.size()), flags, id, 0u})
        Put(all, value);
    all.insert(all.end(), fields.begin(), fields.end());
    return all;
}
inline Bytes PackedRecord(const std::string& kind, std::uint32_t id, const Bytes& fields)
{
    Bytes all;
    Put(all, static_cast<std::uint32_t>(fields.size()));
    const Bytes packed = madebytes::Packed(std::string(fields.begin(), fields.end()));
    all.insert(all.end(), packed.begin(), packed.end());
    return Record(kind, id, all, 0x40000);
}
inline Bytes Group(std::uint32_t label, std::uint32_t type, const std::vector<Bytes>& in)
{
    const Bytes inside = Join(in);
    Bytes all;
    Put(all, std::string("GRUP"));
    for (const std::uint32_t value : {static_cast<std::uint32_t>(inside.size()) + 20, label, type, 0u})
        Put(all, value);
    all.insert(all.end(), inside.begin(), inside.end());
    return all;
}
// `flags` 1: a master.
inline Bytes HeadOf(std::uint32_t promised, const std::vector<std::string>& buildsOn = {}, std::uint32_t flags = 1,
                    float version = 1)
{
    std::vector<Bytes> fields{Field("HEDR", Numbers(version, promised, 0x800u))};
    for (const std::string& name : buildsOn)
    {
        fields.push_back(Field("MAST", name));
        fields.push_back(Field("DATA", Bytes(8)));
    }
    return Record("TES4", 0, Join(fields), flags);
}
inline std::uint32_t LabelOf(const std::string& kind)
{
    return static_cast<std::uint32_t>(kind[0]) | static_cast<std::uint32_t>(kind[1]) << 8 |
           static_cast<std::uint32_t>(kind[2]) << 16 | static_cast<std::uint32_t>(kind[3]) << 24;
}
// Records of one kind.
inline Bytes Top(const std::string& kind, const std::vector<Bytes>& records)
{
    return Group(LabelOf(kind), 0, records);
}
// Rooms inside: each with its group.
inline Bytes Rooms(const std::vector<Bytes>& in) { return Top("CELL", {Group(0, 2, {Group(0, 3, in)})}); }

inline Bytes Always(std::uint32_t room, const std::vector<Bytes>& in) { return Group(room, 8, in); }
inline Bytes Loose(std::uint32_t room, const std::vector<Bytes>& in) { return Group(room, 9, in); }

inline Bytes At(float x, float y, float z, float turn = 0) { return Field("DATA", Numbers(x, y, z, 0.0f, 0.0f, turn)); }

// A room with a table, a lamp, a bowl that hangs on the lamp, a door to the field outside, a person, a creature, a
// thing without a place, and paths; an empty room; and the field with the other side of the door.
inline Bytes Small()
{
    const Bytes lamp32 = Numbers(0xFFFFFFFFu, 300u, 0x00102030u, 0x8u, 1.5f, 80.0f, 0u, 0.0f);
    const Bytes lamp24 = Numbers(60u, 100u, 0x00FFFFFFu, 0x2u, 5u, 1.0f);
    const Bytes light = Numbers(0x00030201u, 0x00060504u, 0x00090807u, 10.0f, 2000.0f, 45u, 0xFFFFFFF6u, 0.5f, 3000.0f);
    return Join(
        {HeadOf(38),
         Group(0x54415453, 0,
               {Record("STAT", 0x10,
                       Join({Field("EDID", std::string("Table")), Field("MODL", std::string("a\\table.nif"))}))}),
         Group(0x4843494C, 0,
               {Record(
                    "LIGH", 0x11,
                    Join({Field("EDID", std::string("Candle")), Field("DATA", lamp32), Field("FNAM", Numbers(0.75f))})),
                Record("LIGH", 0x12, Join({Field("MODL", std::string("a\\torch.nif")), Field("DATA", lamp24)}))}),
         Group(0x4353494D, 0,
               {Record("MISC", 0x13,
                       Join({Field("EDID", std::string("Bowl")), Field("FULL", std::string("A Bowl")),
                             Field("MODL", std::string("a\\bowl.nif")), Field("DATA", Numbers(1u, 0.5f))}))}),
         Group(0x524F4F44, 0,
               {Record("DOOR", 0x14, Join({Field("MODL", std::string("a\\door.nif")), Field("FNAM", Bytes{8})}))}),
         Group(0x4F4D5241, 0,
               {Record("ARMO", 0x15,
                       Join({Field("MOD2", std::string("a\\helmet_gnd.nif")),
                             Field("MODL", std::string("a\\helmet.nif"))}))}),
         Group(0x5F43504E, 0,
               {PackedRecord(
                   "NPC_", 0x16,
                   Join({Field("EDID", std::string("Somebody")), Field("MODL", std::string("a\\bones.nif"))}))}),
         Group(0x41455243, 0, {Record("CREA", 0x17, Field("XYZW", Bytes(70000, 1)))}),
         Group(0x4C4C4543, 0,
               {Group(
                   0, 2,
                   {Group(
                       0, 3,
                       {Record(
                            "CELL", 0x20,
                            Join({Field("EDID", std::string("SmallHouse")), Field("FULL", std::string("A Small House")),
                                  Field("DATA", Bytes{0x21}), Field("XCLL", light), Field("XCMT", Bytes{1})})),
                        Group(0x20, 6,
                              {Group(0x20, 8,
                                     {Record("REFR", 0x21,
                                             Join({Field("NAME", Numbers(0x14u)),
                                                   Field("XTEL", Numbers(0x31u, 1.0f, 2.0f, 3.0f, 0.0f, 0.0f, 0.5f)),
                                                   Field("XLOC", Numbers(40u, 0x13u, 0xAA04u)), At(5, 6, 7, 1.5f)}),
                                             0x400),
                                      Record("ACHR", 0x22, Join({Field("NAME", Numbers(0x16u)), At(1, 1, 1)}), 0xC00)}),
                               Group(0x20, 9,
                                     {Record("PGRD", 0x23, Field("DATA", Bytes(2))),
                                      Record("REFR", 0x24,
                                             Join({Field("NAME", Numbers(0x10u)), Field("XSCL", Numbers(1.25f)),
                                                   At(10, 20, 30)})),
                                      Record("REFR", 0x25, Join({Field("NAME", Numbers(0x11u)), At(11, 21, 31)})),
                                      Record("REFR", 0x26,
                                             Join({Field("NAME", Numbers(0x13u)),
                                                   Field("XESP", Numbers(0x25u, 0xABCDEF01u)),
                                                   Field("XOWN", Numbers(0x16u)), At(12, 22, 32)})),
                                      Record("ACRE", 0x27, Join({Field("NAME", Numbers(0x17u)), At(13, 23, 33)})),
                                      Record("REFR", 0x28, Field("NAME", Numbers(0x10u)))})}),
                        Record("CELL", 0x29,
                               Join({Field("EDID", std::string("EmptyHouse")), Field("DATA", Bytes{1})}))})})}),
         Group(0x444C5257, 0,
               {Record("WRLD", 0x2F, Field("EDID", std::string("World"))),
                Group(0x2F, 1,
                      {Record("CELL", 0x30, Field("DATA", Bytes{2})),
                       Group(0x30, 6,
                             {Group(0x30, 8,
                                    {Record("REFR", 0x31,
                                            Join({Field("NAME", Numbers(0x14u)),
                                                  Field("XTEL", Numbers(0x21u, 4.0f, 5.0f, 6.0f, 0.0f, 0.0f, 0.0f)),
                                                  At(100, 200, 300)}))})})})})});
}

constexpr std::uint32_t WORLD = 0x900, TOWN = 0x901, KEEPER = 0x902, LAND_HERE = 0x903, GROUND = 0x904,
                        LAND_BARE = 0x905, TOWN_LAND = 0x906, FENCE = 0x910, LANTERN = 0x911, GRASS = 0x912,
                        WATER = 0x913;

inline Bytes Place(std::int32_t x, std::int32_t y)
{
    return Field("XCLC", Numbers(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y)));
}

// Heights: where they begin, and the first steps of the first two rows.
inline Bytes Heights(float begin, const std::vector<int>& first, const std::vector<int>& second)
{
    Bytes bytes = Numbers(begin);
    bytes.resize(1096);
    for (std::size_t i = 0; i < first.size(); ++i)
        bytes[4 + i] = static_cast<std::uint8_t>(first[i]);
    for (std::size_t i = 0; i < second.size(); ++i)
        bytes[4 + 33 + i] = static_cast<std::uint8_t>(second[i]);
    return Field("VHGT", bytes);
}

inline Bytes Layer(std::uint32_t ground, std::uint8_t part, std::uint16_t number,
                   const std::vector<std::pair<int, float>>& in)
{
    Bytes shares;
    for (const auto& [point, share] : in)
    {
        const Bytes one = Numbers(static_cast<std::uint32_t>(point), share);
        shares.insert(shares.end(), one.begin(), one.end());
    }
    return Join(
        {Field("ATXT", Numbers(ground, std::uint32_t{part} | std::uint32_t{number} << 16)), Field("VTXT", shares)});
}

// A world with one land that has ground and one that has none, and a town in it.
inline Bytes Outside()
{
    const Bytes ground =
        Join({Field("DATA", Numbers(1u)), Heights(10, {1, 2, 0}, {5, 0}), Field("VCLR", Bytes(3267, 0x80)),
              Field("BTXT", Numbers(GRASS, 1u)), Layer(GRASS, 1, 1, {{0, 0.5f}, {288, 70.0f}, {289, 1.0f}}),
              Layer(0, 1, 0, {{3, 1.0f}})});
    const auto corners = [](float low, float high) {
        return Join({Field("NAM0", Numbers(low, low)), Field("NAM9", Numbers(high, high))});
    };
    return Join(
        {HeadOf(0), Top("STAT", {Record("STAT", FENCE, {}), Record("STAT", LANTERN, {})}),
         Top("LTEX", {Record("LTEX", GRASS, Field("ICON", std::string("grass.dds")))}),
         Top("WRLD",
             {
                 Record(
                     "WRLD", WORLD,
                     Join({Field("EDID", std::string("Outside")), Field("NAM2", Numbers(WATER)), corners(-100, 100)})),
                 Group(WORLD, 1,
                       {Record("CELL", KEEPER, Join({Field("DATA", Bytes{2}), Place(0, 0)}), 0x400),
                        Group(KEEPER, 6,
                              {Always(KEEPER,
                                      {Record("REFR", 0x920, Join({Field("NAME", Numbers(LANTERN)), At(-1, 4100, 5)}),
                                              0x400),
                                       Record("REFR", 0x921, Join({Field("NAME", Numbers(LANTERN)), At(90000, 0, 5)}),
                                              0x400)})}),
                        Group(0, 4,
                              {Group(0, 5,
                                     {Record("CELL", LAND_HERE,
                                             Join({Field("EDID", std::string("Here")), Field("DATA", Bytes{0}),
                                                   Place(-1, 1), Field("XCLW", Numbers(12.0f))})),
                                      Group(LAND_HERE, 6,
                                            {Loose(LAND_HERE,
                                                   {PackedRecord("LAND", GROUND, ground),
                                                    Record("REFR", 0x922,
                                                           Join({Field("NAME", Numbers(FENCE)), At(-10, 4200, 5)}))})}),
                                      Record("CELL", LAND_BARE,
                                             Join({Field("DATA", Bytes{2}), Place(0, 0),
                                                   Field("XCWT", Numbers(0x999u))}))})})}),
                 Record("WRLD", TOWN,
                        Join({Field("EDID", std::string("Town")), Field("WNAM", Numbers(WORLD)),
                              Field("NAM2", Numbers(0x777u))})),
                 Group(TOWN, 1,
                       {Group(0, 4,
                              {Group(0, 5,
                                     {Record("CELL", TOWN_LAND, Join({Field("DATA", Bytes{2}), Place(-1, 1)}))})})}),
             })});
}

// One of each of the other kinds, with fields of the right size.
inline Bytes Kinds()
{
    const auto one = [](const std::string& kind, std::uint32_t id, const std::vector<Bytes>& fields)
    { return Top(kind, {Record(kind, id, Join(fields))}); };
    return Join(
        {HeadOf(0), one("GLOB", 0x900, {Field("EDID", std::string("Days")), Field("FLTV", Numbers(2.0f))}),
         one("GMST", 0x901, {Field("EDID", std::string("fSpeed")), Field("DATA", Numbers(2.0f))}),
         one("CLAS", 0x902, {Field("DATA", Bytes(52, 1))}), one("SKIL", 0x3D, {Field("DATA", Bytes(20, 1))}),
         one("BSGN", 0x903, {Field("SPLO", Numbers(0x900u))}),
         one("CONT", 0x907, {Field("CNTO", Numbers(0x908u, 10u)), Field("DATA", Bytes{2, 0, 0, 0, 0})}),
         one("LTEX", 0x904, {Field("HNAM", Bytes(3))}),
         one("WATR", 0x905, {Field("DATA", Bytes(102, 0x40)), Field("GNAM", Bytes(12))}),
         one("RACE", 0x906,
             {Field("DATA", Bytes(36, 1)), Field("ATTR", Bytes(16)), Field("VNAM", Bytes(8)), Field("NAM0", Bytes{}),
              Field("INDX", Numbers(8u)), Field("MODL", std::string("a")), Field("NAM1", Bytes{}),
              Field("FNAM", Bytes{}), Field("INDX", Numbers(4u)), Field("ICON", std::string("b")),
              Field("HNAM", Numbers(0x900u, 0x901u)), Field("FGGS", Bytes(200))})});
}

// A plug-in over Small(): a room without its light, a thing that is moved, one that is deleted, and a part of a lamp.
inline Bytes Change()
{
    return Join({HeadOf(0, {"Small.esm"}, 0), Top("LIGH", {Record("LIGH", 0x11, Field("FNAM", Numbers(0.5f)), 0x4000)}),
                 Rooms({Record("CELL", 0x20, Join({Field("EDID", std::string("SmallHouse")), Field("DATA", Bytes{1})})),
                        Group(0x20, 6,
                              {Group(0x20, 9,
                                     {Record("REFR", 0x24,
                                             Join({Field("NAME", Numbers(0x10u)), Field("XESP", Numbers(0x25u, 1u)),
                                                   At(9, 9, 9)})),
                                      Record("REFR", 0x26, {}, 0x20)})})})});
}
} // namespace maderecords

#endif
