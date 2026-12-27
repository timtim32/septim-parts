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
inline Bytes HeadOf(std::uint32_t promised)
{
    return Record("TES4", 0,
                  Join({Field("HEDR", Numbers(1.0f, promised, 0x800u)), Field("MAST", std::string("First.esm"))}), 1);
}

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
} // namespace maderecords

#endif
