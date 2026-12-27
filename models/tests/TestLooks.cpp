// The files here are made by hand, in the layout of 20.0.0.5.
#include "Check.h"

#include "Hand.h"
#include "septim/models/Looks.h"

#include <cmath>

using namespace septim::models;
using namespace septim::models::made;

namespace
{
constexpr const char* TANGENTS = "Tangent space (binormal & tangent vectors)";

bool Near(const Vec3& a, const Vec3& b)
{
    return std::fabs(a.x - b.x) < 1e-5f && std::fabs(a.y - b.y) < 1e-5f && std::fabs(a.z - b.z) < 1e-5f;
}

// A square of two triangles that lies flat, with its picture across along x and down along -y: as one reads it from
// above with y to the north.
Hand& Square(Hand& hand, bool twoStrips = false, bool withPicture = true, int last = 3)
{
    hand.I(0).W(4).B(0).B(0).B(1).F({0, 0, 0, 2, 0, 0, 0, 2, 0, 2, 2, 0}).W(withPicture ? 1 : 0).B(1);
    for (int i = 0; i < 4; ++i)
        hand.F({0, 0, 1});
    hand.F({1, 1, 0}).F(2).B(0);
    if (withPicture)
        hand.F({0, 1, 1, 1, 0, 0, 1, 0});
    hand.W(0x4000).I(-1).W(2);
    if (twoStrips)
        return hand.W(2).W(3).W(3).B(1).W(0).W(1).W(2).W(2).W(1).W(last);
    return hand.W(1).W(4).B(1).W(0).W(1).W(2).W(last);
}
Hand& ShapeOf(Hand& hand, const std::string& name, int flags, const std::vector<int>& extra,
              const std::vector<int>& properties, int data)
{
    hand.S(name).I(static_cast<int>(extra.size()));
    for (const int link : extra)
        hand.I(link);
    hand.I(-1).W(flags).Unmoved().I(static_cast<int>(properties.size()));
    for (const int link : properties)
        hand.I(link);
    return hand.I(-1).I(data).I(-1).B(0);
}
std::unique_ptr<const Model> Read(const Hand& hand)
{
    std::string error;
    auto model = ReadModel(hand.bytes.data(), hand.bytes.size(), error);
    CHECK_EQ(error, "");
    return model;
}

TEST_CASE("models looks: places and properties come from the nodes above")
{
    Hand hand;
    hand.Start({"NiNode", "NiTriStrips", "NiTriStripsData", "NiMaterialProperty", "NiAlphaProperty"},
               {0, 0, 1, 1, 2, 3, 3, 4});
    // Moved by 10, turned a quarter so that x goes to y, twice as large, and with a material and alpha.
    hand.S("root").I(0).I(-1).W(14).F({10, 0, 0}).F({0, -1, 0, 1, 0, 0, 0, 0, 1}).F(2);
    hand.I(2).I(5).I(7).I(-1).I(2).I(1).I(2).I(0);
    hand.S("inner").I(0).I(-1).W(14).F({1, 2, 3}).F({1, 0, 0, 0, 1, 0, 0, 0, 1}).F(3);
    hand.I(1).I(6).I(-1).I(1).I(3).I(0);
    ShapeOf(hand, "first", 14, {}, {}, 4);
    ShapeOf(hand, "second", 14, {}, {}, 4);
    Square(hand);
    for (const float glossiness : {25.0f, 60.0f})
        hand.S("").I(0).I(-1).F({0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}).F(glossiness).F(1);
    hand.S("").I(0).I(-1).W(0x12ED).B(77);
    hand.I(1).I(0);
    const auto model = Read(hand);
    REQUIRE(model != nullptr);

    const std::vector<PlacedShape> shapes = ShapesOf(*model);
    REQUIRE(shapes.size() == 2);
    CHECK(shapes[0].shape->name == "second"); // Under the inner node, which is the first child.
    CHECK(shapes[1].shape->name == "first");
    CHECK_EQ(shapes[0].place.scale, 6.0f);
    CHECK(Near(shapes[0].place.translation, {6, 2, 6}));
    CHECK_EQ(shapes[0].place.rotation.m[3], 1.0f);
    CHECK(Near(shapes[1].place.translation, {10, 0, 0}));
    CHECK_EQ(shapes[0].look.material->glossiness, 60.0f);
    CHECK_EQ(shapes[1].look.material->glossiness, 25.0f);
    CHECK(shapes[0].look.alpha != nullptr && shapes[0].look.alpha == shapes[1].look.alpha);
    CHECK(shapes[0].look.Picture().empty());

    Transform place;
    CHECK(FindPlaced(*model, "second", place) == shapes[0].shape);
    CHECK(Near(place.translation, {6, 2, 6}));
    CHECK(FindPlaced(*model, "Second", place) == nullptr);
}

TEST_CASE("models looks: all places with one name, and the marks of a model")
{
    Hand hand;
    hand.Start({"NiNode", "BSXFlags"}, {0, 1, 0, 0, 0});
    hand.S("root").I(1).I(1).I(-1).W(14).Unmoved().I(0).I(-1).I(2).I(2).I(3).I(0);
    hand.S("BSX").I(0x13);
    hand.SmallNode("FlameNode0", {4}).SmallNode("FlameNode1", {}).SmallNode("FlameNode0", {});
    hand.I(1).I(0);
    const auto model = Read(hand);
    REQUIRE(model != nullptr);
    CHECK_EQ(PlacesOf(*model, "FlameNode0").size(), 2u); // Also the one that hangs under another one.
    CHECK_EQ(PlacesOf(*model, "FlameNode1").size(), 1u);
    CHECK(PlacesOf(*model, "FlameNode").empty());
    CHECK_EQ(MarksOf(*model), 0x13u);
    CHECK((MarksOf(*model) & MARK_FLAMES) != 0 && (MarksOf(*model) & MARK_EDITOR_MARKER) == 0);
}

TEST_CASE("models looks: what is not to be seen")
{
    const auto count = [](int bsx, const ShapesWanted& wanted)
    {
        Hand hand;
        hand.Start({"NiNode", "BSXFlags", "NiTriStrips", "NiTriStripsData", "RootCollisionNode"},
                   {0, 1, 0, 4, 2, 2, 2, 2, 3});
        hand.S("root").I(1).I(1).I(-1).W(14).Unmoved().I(0).I(-1).I(4).I(2).I(3).I(4).I(5).I(0);
        hand.S("BSX").I(bsx);
        hand.SmallNode("EditorMarker", {6}).SmallNode("", {7});
        ShapeOf(hand, "seen", 14, {}, {}, 8);
        ShapeOf(hand, "hidden", 15, {}, {}, 8);
        ShapeOf(hand, "marker", 14, {}, {}, 8);
        ShapeOf(hand, "collision", 14, {}, {}, 8);
        Square(hand);
        hand.I(1).I(0);
        const auto model = Read(hand);
        return model ? ShapesOf(*model, wanted).size() : 99;
    };
    CHECK_EQ(count(0x23, {}), 1u);
    CHECK_EQ(count(0x03, {}), 2u); // The model does not say that it has a marker.
    CHECK_EQ(count(0x23, {true, false, false}), 2u);
    CHECK_EQ(count(0x23, {false, true, false}), 2u);
    CHECK_EQ(count(0x23, {true, true, true}), 4u);
}

TEST_CASE("models looks: pictures, sides and corner colours")
{
    Hand hand;
    hand.Start({"NiTriStrips", "NiTriStripsData", "NiTexturingProperty", "NiSourceTexture", "NiStencilProperty",
                "NiVertexColorProperty"},
               {0, 1, 2, 3, 4, 5});
    ShapeOf(hand, "", 14, {}, {2, 4, 5}, 1);
    Square(hand);
    hand.S("").I(0).I(-1).I(2).I(7).B(1).I(3).I(2).I(2).I(0).B(0); // Again across, and to the edge down.
    for (int i = 1; i < 7; ++i)
        hand.B(0);
    hand.I(0);
    hand.S("").I(0).I(-1).B(1).S("textures\\a.b\\wall.dds").I(-1).I(6).I(1).I(2).B(1).B(1);
    hand.S("").I(0).I(-1).B(0).I(0).I(0).I(0).I(0).I(0).I(0).I(3);
    hand.S("").I(0).I(-1).W(0).I(0).I(1);
    hand.I(1).I(0);
    const auto model = Read(hand);
    REQUIRE(model != nullptr);
    const std::vector<PlacedShape> shapes = ShapesOf(*model);
    REQUIRE(shapes.size() == 1);
    const Look& look = shapes[0].look;
    CHECK(look.Picture() == "textures\\a.b\\wall.dds");
    CHECK(look.RepeatsAcross() && !look.RepeatsDown());
    CHECK(look.BothSides());
    CHECK(!look.TakesCornerColours());
    CHECK(Look().RepeatsAcross() && Look().RepeatsDown() && !Look().BothSides() && Look().TakesCornerColours());
}

TEST_CASE("models looks: how a shape mixes")
{
    CHECK(!MixingOf(nullptr).mixes && !MixingOf(nullptr).cutsOut);
    AlphaProperty alpha;
    alpha.flags = 0x12ED;
    alpha.threshold = 77;
    Mixing mixing = MixingOf(&alpha);
    CHECK(mixing.mixes && mixing.forNew == MixFactor::NewAlpha && mixing.forThere == MixFactor::OneMinusNewAlpha);
    CHECK(mixing.cutsOut && mixing.stays == AlphaTest::Above && mixing.threshold == 77 && !mixing.keepsOrder);
    alpha.flags = 0x100D; // Adds: new alpha and all of what is there.
    mixing = MixingOf(&alpha);
    CHECK(mixing.mixes && mixing.forNew == MixFactor::NewAlpha && mixing.forThere == MixFactor::One && !mixing.cutsOut);
    alpha.flags = 0x32EC;
    mixing = MixingOf(&alpha);
    CHECK(!mixing.mixes && mixing.cutsOut && mixing.keepsOrder);
    alpha.flags = 0xFFFF;
    CHECK(MixingOf(&alpha).forNew == MixFactor::Zero);
}

TEST_CASE("models looks: the ways on the surface")
{
    const auto ways = [](bool extra, int bytes, bool withPicture, Directions& to, int last = 3)
    {
        Hand hand;
        hand.Start({"NiTriStrips", "NiTriStripsData", "NiBinaryExtraData"}, {0, 1, 2});
        ShapeOf(hand, "", 14, extra ? std::vector<int>{2} : std::vector<int>{}, {}, 1);
        Square(hand, false, withPicture, last);
        hand.S(TANGENTS).I(bytes);
        for (int i = 0; i < bytes / 4; ++i)
            hand.F(static_cast<float>(i));
        hand.I(1).I(0);
        const auto model = Read(hand);
        return model && WaysOf(*model, ShapesOf(*model).at(0), to);
    };
    Directions to;
    REQUIRE(ways(true, 96, true, to));
    CHECK(to.fromFile && to.down.size() == 4 && to.right.size() == 4); // First all ways down, then all to the right.
    CHECK(Near(to.down[1], {3, 4, 5}) && Near(to.right[0], {12, 13, 14}));
    for (const bool wrongLength : {false, true})
    {
        REQUIRE(ways(wrongLength, 92, true, to));
        CHECK(!to.fromFile);
        for (int i = 0; i < 4; ++i)
            CHECK(Near(to.right[i], {1, 0, 0}) && Near(to.down[i], {0, -1, 0}));
    }
    CHECK(!ways(false, 0, false, to));   // No places in the picture.
    CHECK(!ways(false, 0, true, to, 9)); // A triangle past the last corner.
}

TEST_CASE("models looks: triangles as one strip or one list")
{
    for (const bool two : {false, true})
    {
        Hand hand;
        hand.Start({"NiTriStrips", "NiTriStripsData"}, {0, 1});
        ShapeOf(hand, "", 14, {}, {}, 1);
        Square(hand, two).I(1).I(0);
        const auto model = Read(hand);
        REQUIRE(model != nullptr);
        const Corners made = CornersOf(*ShapesOf(*model).at(0).data);
        Corners corners;
        corners = CornersOf(*ShapesOf(*model).at(0).data);
        REQUIRE(corners.count == (two ? 6u : 4u) && made.count == corners.count);
        CHECK_EQ(corners.strip, !two);
        CHECK_EQ(corners.numbers[corners.count - 1], 3);
        CHECK_EQ(corners.numbers[2], 2);
    }
}

TEST_CASE("models looks: the pictures beside a picture")
{
    CHECK_EQ(BesideOf("a\\b.dds", "_n"), "a\\b_n.dds");
    CHECK_EQ(BesideOf("a.b\\c", "_g"), "a.b\\c_g");
    CHECK_EQ(BesideOf("c.d.dds", "_g"), "c.d_g.dds");
    CHECK_EQ(BesideOf("", "_n"), "");
}
} // namespace
