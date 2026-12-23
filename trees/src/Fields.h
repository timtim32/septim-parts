// The one table of the tree file format: which tag holds which member, in the order of the file (trees/FORMAT.md).
//
// Fields(visitor, object) goes over the members of an object. The reader, the writer and the printer are such visitors.
// A visitor has these functions:
//   Value(tag, name, member)                      a tag and one value
//   Marker(tag)                                   a tag without a value
//   Section(begin, end, name, member)             always there
//   Optional(begin, end, name, member)            a section that may be missing
//   OptionalTail(name, member)                    values at the end of the file that may be missing
//   List(count, begin, end, name, member)         a number, then so many sections
//   PerLevel(first, name, member, levels)         one group for each branch level; `first` is the tag it starts with
//   Values(tag, name, member, order, kind)        a tag and one value, none or more times; `order` says of each one
//   which
//                                                 kind it is, for all kinds of a section together
//   Maybe(tag, name, member)                      a tag and one value that may be missing
#ifndef SEPTIM_TREES_FIELDS_H
#define SEPTIM_TREES_FIELDS_H

#include "septim/trees/TreeFile.h"

#include <type_traits>

namespace septim::trees::detail
{
// The object is const for the writer and the printer. `Is` lets one table serve both.
template <class T, class Wanted> constexpr bool Is = std::is_same_v<std::remove_const_t<T>, Wanted>;

template <class V, class T> std::enable_if_t<Is<T, BranchLevel>> Fields(V& v, T& s)
{
    v.Value(6000, "bend", s.bend);
    v.Value(6001, "straightenStrength", s.straightenStrength);
    v.Value(6002, "wind", s.wind);
    v.Value(6003, "windAlong", s.windAlong);
    v.Value(6004, "length", s.length);
    v.Value(6005, "radius", s.radius);
    v.Value(6006, "radiusAlong", s.radiusAlong);
    v.Value(6007, "startAngle", s.startAngle);
    v.Value(6008, "sides", s.sides);
    v.Value(6009, "segments", s.segments);
    v.Value(6010, "childrenFrom", s.childrenFrom);
    v.Value(6011, "childrenTo", s.childrenTo);
    v.Value(6012, "children", s.children);
    v.Value(6013, "repeatAcross", s.repeatAcross);
    v.Value(6014, "repeatAlong", s.repeatAlong);
    v.Value(6015, "raw6015", s.raw6015);
    v.Value(6016, "repeatAlongWhole", s.repeatAlongWhole);
    v.Value(6017, "straighten", s.straighten);
}

template <class V, class T> std::enable_if_t<Is<T, General>> Fields(V& v, T& s)
{
    v.Value(2000, "barkPicture", s.barkPicture);
    v.Value(2001, "raw2001", s.raw2001);
    v.Value(2002, "raw2002", s.raw2002);
    v.Value(2003, "raw2003", s.raw2003);
    v.Maybe(2004, "raw2004", s.raw2004);
    v.Value(2005, "seed", s.seed);
    v.Value(2006, "size", s.size);
    v.Value(2007, "sizeVariation", s.sizeVariation);
    v.List(1014, 1016, 1017, "levels", s.levels);
    v.Marker(1015);
}

template <class V, class T> std::enable_if_t<Is<T, LeafKind>> Fields(V& v, T& s)
{
    v.Value(4000, "blossom", s.blossom);
    v.Value(4001, "colour", s.colour);
    v.Value(4002, "lightVariation", s.lightVariation);
    v.Value(4003, "picture", s.picture);
    v.Value(4004, "middle", s.middle);
    v.Value(4005, "relativeSize", s.relativeSize);
    v.Value(4006, "size", s.size);
    v.Value(4007, "raw4007", s.raw4007);
}

template <class V, class T> std::enable_if_t<Is<T, Leaves>> Fields(V& v, T& s)
{
    v.Value(3000, "blossomsFrom", s.blossomsFrom);
    v.Value(3001, "lightFrom", s.lightFrom);
    v.Value(3002, "blossomChance", s.blossomChance);
    v.Value(3003, "raw3003", s.raw3003);
    v.Value(3004, "raw3004", s.raw3004);
    v.Value(3009, "darkened", s.darkened);
    v.Value(3010, "dimming", s.dimming);
    v.Value(3005, "raw3005", s.raw3005);
    v.Value(3006, "raw3006", s.raw3006);
    v.Value(3007, "spacing", s.spacing);
    v.Value(3008, "spacingWithin", s.spacingWithin);
    v.Marker(1009);
    v.List(1006, 1007, 1008, "kinds", s.kinds);
    v.Marker(1010);
}

template <class V, class T> std::enable_if_t<Is<T, Section1011>> Fields(V& v, T& s)
{
    v.Value(5000, "raw5000", s.raw5000);
    v.Value(5001, "raw5001", s.raw5001);
    v.Value(5002, "raw5002", s.raw5002);
    v.Value(5003, "raw5003", s.raw5003);
    v.Value(5004, "raw5004", s.raw5004);
    v.Value(5005, "raw5005", s.raw5005);
    v.Value(5006, "raw5006", s.raw5006);
}

template <class V, class T> std::enable_if_t<Is<T, Section8000>> Fields(V& v, T& s)
{
    v.Value(8002, "raw8002", s.raw8002);
    v.Value(8003, "raw8003", s.raw8003);
    v.Value(8004, "raw8004", s.raw8004);
    v.Value(8005, "raw8005", s.raw8005);
    v.Value(8006, "raw8006", s.raw8006);
    v.Value(8007, "raw8007", s.raw8007);
    v.Value(8008, "raw8008", s.raw8008);
    v.Value(8009, "raw8009", s.raw8009);
}

template <class V, class T> std::enable_if_t<Is<T, Section9000>> Fields(V& v, T& s)
{
    v.Value(9002, "raw9002", s.raw9002);
    v.Value(9003, "fade", s.fade);
    v.Value(9004, "raw9004", s.raw9004);
    v.Value(9009, "leafGrowth", s.leafGrowth);
    v.Marker(9005);
    v.Value(9007, "branchLevels", s.branchLevels);
    v.Value(9008, "coarseBranches", s.coarseBranches);
    v.Value(9010, "fewerLeaves", s.fewerLeaves);
    v.Value(9011, "leafLevels", s.leafLevels);
    v.Value(9012, "fineBranches", s.fineBranches);
    v.Value(9013, "raw9013", s.raw9013);
    v.Value(9014, "raw9014", s.raw9014);
    v.Marker(9006);
}

template <class V, class T> std::enable_if_t<Is<T, Section11000>> Fields(V& v, T& s)
{
    v.Value(11002, "windLevel", s.windLevel);
}

template <class V, class T> std::enable_if_t<Is<T, TexturePlaces>> Fields(V& v, T& s)
{
    v.Value(10002, "leaves", s.leaves);
    v.Value(10003, "fronds", s.fronds);
    v.Value(10004, "raw10004", s.raw10004);
    v.Maybe(10005, "raw10005", s.raw10005);
    v.Maybe(10006, "raw10006", s.raw10006);
    v.Maybe(10007, "raw10007", s.raw10007);
}

template <class V, class T> std::enable_if_t<Is<T, CollisionShapes>> Fields(V& v, T& s)
{
    v.Values(12003, "cylinders", s.cylinders, s.order, CollisionShapes::CYLINDER);
    v.Values(12002, "balls", s.balls, s.order, CollisionShapes::BALL);
    v.Values(12004, "boxes", s.boxes, s.order, CollisionShapes::BOX);
}

template <class V, class T> std::enable_if_t<Is<T, FrondKind>> Fields(V& v, T& s)
{
    v.Value(14002, "picture", s.picture);
    v.Value(14003, "raw14003", s.raw14003);
    v.Value(14004, "raw14004", s.raw14004);
    v.Value(14005, "raw14005", s.raw14005);
    v.Value(14006, "raw14006", s.raw14006);
}

template <class V, class T> std::enable_if_t<Is<T, Fronds>> Fields(V& v, T& s)
{
    v.Value(13002, "raw13002", s.raw13002);
    v.Value(13003, "raw13003", s.raw13003);
    v.Value(13004, "raw13004", s.raw13004);
    v.Value(13005, "raw13005", s.raw13005);
    v.Value(13006, "raw13006", s.raw13006);
    v.Value(13007, "raw13007", s.raw13007);
    v.Value(13009, "raw13009", s.raw13009);
    v.Value(13010, "raw13010", s.raw13010);
    v.Value(13011, "raw13011", s.raw13011);
    v.Value(13012, "raw13012", s.raw13012);
    v.Value(13013, "raw13013", s.raw13013);
    v.Value(14007, "raw14007", s.raw14007);
    v.Value(14008, "raw14008", s.raw14008);
    v.List(13008, 14000, 14001, "kinds", s.kinds);
}

template <class V, class T> std::enable_if_t<Is<T, Level15000>> Fields(V& v, T& s)
{
    v.Value(15002, "shiftAlong", s.shiftAlong);
    v.Value(15003, "twist", s.twist);
}

template <class V, class T> std::enable_if_t<Is<T, Level16000>> Fields(V& v, T& s)
{
    v.Value(16002, "ringPower", s.ringPower);
    v.Value(16003, "bulges", s.bulges);
    v.Value(16004, "bulgeSpread", s.bulgeSpread);
    v.Value(16005, "bulgeWidth", s.bulgeWidth);
    v.Value(16006, "bulgeWidthVariation", s.bulgeWidthVariation);
    v.Value(16007, "bulgeRoundness", s.bulgeRoundness);
    v.Value(16008, "bulgeHeight", s.bulgeHeight);
    v.Value(16009, "bulgeHeightVariation", s.bulgeHeightVariation);
    v.Value(16010, "bulgeLength", s.bulgeLength);
    v.Value(16011, "bulgeLengthVariation", s.bulgeLengthVariation);
    v.Value(16012, "bulgeSlope", s.bulgeSlope);
}

template <class V, class T> std::enable_if_t<Is<T, Section18000>> Fields(V& v, T& s)
{
    v.Value(18002, "raw18002", s.raw18002);
    v.Value(18003, "raw18003", s.raw18003);
    v.Value(18004, "raw18004", s.raw18004);
    v.Value(18005, "raw18005", s.raw18005);
}

template <class V, class T> std::enable_if_t<Is<T, Section19000>> Fields(V& v, T& s)
{
    v.Value(19002, "crownText", s.crownText);
}

template <class V, class T> std::enable_if_t<Is<T, Section20000>> Fields(V& v, T& s)
{
    v.Value(20002, "leafTexture", s.leafTexture);
    v.Value(20003, "raw20003", s.raw20003);
    v.Value(20004, "raw20004", s.raw20004);
    v.Value(20005, "raw20005", s.raw20005);
}

template <class V, class T> std::enable_if_t<Is<T, Ending>> Fields(V& v, T& s)
{
    v.Value(21000, "rock", s.rock);
    v.Value(21001, "rustle", s.rustle);
    v.Value(22000, "branchesMove", s.branchesMove);
}

template <class V, class T> std::enable_if_t<Is<T, TreeFile>> Fields(V& v, T& s)
{
    v.Value(1000, "version", s.version);
    v.Section(1002, 1003, "general", s.general);
    v.Section(1004, 1005, "leaves", s.leaves);
    v.Section(1011, 1012, "section1011", s.section1011);
    v.Marker(1001);
    v.Section(8000, 8001, "section8000", s.section8000);
    v.Section(9000, 9001, "section9000", s.section9000);
    v.Section(11000, 11001, "section11000", s.section11000);
    v.Section(10000, 10001, "texturePlaces", s.texturePlaces);
    v.Optional(12000, 12001, "collision", s.collision);
    v.Section(13000, 13001, "fronds", s.fronds);
    v.Marker(15000);
    v.PerLevel(15002, "levels15000", s.levels15000, s.general.levels.size());
    v.Marker(15001);
    v.Marker(16000);
    v.PerLevel(16002, "levels16000", s.levels16000, s.general.levels.size());
    v.Marker(16001);
    v.Value(16013, "bulgeSeed", s.bulgeSeed);
    v.Value(16014, "raw16014", s.raw16014);
    v.Section(18000, 18001, "section18000", s.section18000);
    v.Section(19000, 19001, "section19000", s.section19000);
    v.Section(20000, 20001, "section20000", s.section20000);
    v.OptionalTail("ending", s.ending);
}
} // namespace septim::trees::detail

#endif
