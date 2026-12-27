// Two rooms with one of everything, as small files.
#ifndef SEPTIM_STATE_TESTS_HOUSE_H
#define SEPTIM_STATE_TESTS_HOUSE_H

#include "../../records/tests/Mods.h"
#include "Anybody.h"

namespace house
{
using namespace mods;
using namespace septim::state;
using namespace anybody;
using septim::common::Bytes;

constexpr Id SWORD = 0xA00, LOAF = 0xA01, CUP = 0xA02, ARROW = 0xA03, LETTER = 0xA04, LIST = 0xA05;
constexpr Id CHEST = 0xA10, BARREL = 0xA11, SAFE = 0xA12, DOOR = 0xA20, PLANT = 0xA21, LAMP = 0xA22;
constexpr Id SOMEBODY = 0xA30;
constexpr Id ROOM = 0x900, SHOP = 0x901; // The shop is somebody's.
constexpr Id A_CUP = 0x920, A_LOAF = 0x921, A_CHEST = 0x922, A_BARREL = 0x923, A_SAFE = 0x924, A_PLANT = 0x925,
             A_KEEPSAKE = 0x926, A_DOOR = 0x927, OTHER_DOOR = 0x928, A_HEAP = 0x929, SHOP_CUP = 0x92A,
             SHOP_CHEST = 0x92B;
constexpr Id SWITCHED = 0x930, CHILD = 0x931, AGAINST = 0x932, GRANDCHILD = 0x933; // In a row.

inline Bytes In(std::uint32_t what, std::int32_t count)
{
    return Field("CNTO", Numbers(what, static_cast<std::uint32_t>(count)));
}
inline Bytes LockOf(std::uint32_t level, std::uint32_t flags) { return Field("XLOC", Numbers(level, 0u, flags)); }
inline Bytes Leads(std::uint32_t to) { return Field("XTEL", Numbers(to, 1.0f, 2.0f, 3.0f, 0.0f, 0.0f, 0.5f)); }
inline Bytes ChestOf(std::uint32_t id, std::uint8_t flags, const Bytes& lines)
{
    return Record("CONT", id, Join({lines, Field("DATA", Bytes{flags, 0, 0, 0, 0})}));
}

inline Bytes Main()
{
    const Bytes owned = Field("XOWN", Numbers(SOMEBODY));
    return Join(
        {HeadOf(0), Top("WEAP", {Record("WEAP", SWORD, {})}),
         Top("INGR", {Record("INGR", LOAF, Field("ENIT", Numbers(1u, 3u)))}),
         Top("MISC", {Record("MISC", GOLD, {}), Record("MISC", CUP, {}), Record("MISC", LETTER, {}, 0x400)}),
         Top("AMMO", {Record("AMMO", ARROW, {})}), Top("LVLI", {Record("LVLI", LIST, {})}),
         Top("CONT", {ChestOf(CHEST, 0, In(ARROW, 10)), ChestOf(BARREL, 2, Join({In(LIST, 2), In(LOAF, 3)})),
                      ChestOf(SAFE, 2, Join({In(LIST, 1), In(LETTER, 1), In(CUP, 4)}))}),
         Top("DOOR", {Record("DOOR", DOOR, {})}), Top("FLOR", {Record("FLOR", PLANT, {})}),
         Top("STAT", {Record("STAT", LAMP, {})}), Top("NPC_", {Record("NPC_", 7, {}), Record("NPC_", SOMEBODY, {})}),
         Rooms(
             {Room1(ROOM, "One"),
              Group(ROOM, 6,
                    {Always(ROOM, {Ref(A_KEEPSAKE, CUP, 6, {}, 0x400), Ref(A_DOOR, DOOR, 7, Leads(OTHER_DOOR), 0x400)}),
                     Loose(ROOM, {Ref(A_CUP, CUP, 1), Ref(A_LOAF, LOAF, 2), Ref(A_CHEST, CHEST, 3, LockOf(20, 0)),
                                  Ref(A_BARREL, BARREL, 4, LockOf(30, 4)), Ref(A_SAFE, SAFE, 5, LockOf(40, 0)),
                                  Ref(A_PLANT, PLANT, 8), Ref(A_HEAP, ARROW, 9, Field("XCNT", Numbers(20u))),
                                  Ref(SWITCHED, LAMP, 10), Ref(CHILD, LAMP, 11, Follows(SWITCHED, 0xABCDEF00)),
                                  Ref(AGAINST, LAMP, 12, Follows(CHILD, 1)),
                                  Ref(GRANDCHILD, LAMP, 13, Follows(AGAINST, 0))})}),
              Room1(SHOP, "Two", owned),
              Group(SHOP, 6,
                    {Always(SHOP, {Ref(OTHER_DOOR, DOOR, 1, Join({Leads(A_DOOR), LockOf(60, 0), owned}), 0x400)}),
                     Loose(SHOP, {Ref(SHOP_CUP, CUP, 2), Ref(SHOP_CHEST, CHEST, 3, owned)})})})});
}
inline File MainFile() { return {G, 0, Main()}; }
} // namespace house

#endif
