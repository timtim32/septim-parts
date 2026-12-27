// The files here are made by hand, in the layout of 20.0.0.5.
#include "Check.h"

#include "Hand.h"
#include "septim/models/Looks.h"
#include "septim/models/Nodes.h"
#include "septim/models/Skins.h"

#include <cmath>

using namespace septim::models;
using namespace septim::models::made;

namespace
{
bool Near(const Vec3& a, const Vec3& b)
{
    return std::fabs(a.x - b.x) < 1e-5f && std::fabs(a.y - b.y) < 1e-5f && std::fabs(a.z - b.z) < 1e-5f;
}
std::unique_ptr<const Model> Read(const Hand& hand)
{
    std::string error;
    auto model = ReadModel(hand.bytes.data(), hand.bytes.size(), error);
    CHECK_EQ(error, "");
    return model;
}
// A node that is moved by 10 along x, turned a quarter so that x goes to y, and twice as large.
Hand& Moved(Hand& hand, const std::string& name, int flags, const std::vector<int>& children)
{
    hand.S(name).I(0).I(-1).W(flags).F({10, 0, 0}).F({0, -1, 0, 1, 0, 0, 0, 0, 1}).F(2).I(0).I(-1);
    hand.I(static_cast<int>(children.size()));
    for (const int child : children)
        hand.I(child);
    return hand.I(0);
}
Hand& ShapeWith(Hand& hand, const std::string& name, int data, int skin)
{
    return hand.NameAndFlags(name).Unmoved().I(0).I(-1).I(data).I(skin).B(0);
}
// Four corners and two triangles.
Hand& Square(Hand& hand)
{
    hand.I(0).W(4).B(0).B(0).B(1).F({0, 0, 0, 2, 0, 0, 0, 2, 0, 2, 2, 0}).W(0).B(0);
    hand.F({1, 1, 0}).F(2).B(0).W(0x4000).I(-1);
    return hand.W(2).I(6).B(1).W(0).W(1).W(2).W(2).W(1).W(3).W(0);
}
Hand& BoneWith(Hand& hand, float move, const std::vector<std::pair<int, float>>& weights)
{
    hand.F({1, 0, 0, 0, 1, 0, 0, 0, 1}).F({move, 0, 0}).F(1).F({0, 0, 0}).F(1).W(static_cast<int>(weights.size()));
    for (const auto& [corner, weight] : weights)
        hand.W(corner).F(weight);
    return hand;
}
struct Wrong
{
    int bone = 1, boneOf = 1, corner = 3, last = 3;
    float weight = 0.25f;
};
// A shape that hangs on two bones, with its pieces or without.
Hand Skinned(bool pieces, const Wrong& w = {})
{
    Hand hand;
    hand.Start({"NiNode", "NiTriShape", "NiTriShapeData", "NiSkinInstance", "NiSkinData", "NiSkinPartition"},
               {0, 0, 0, 1, 2, 3, 4, 5});
    hand.SmallNode("Scene", {1, 2, 3}).SmallNode("Arm", {}).SmallNode("Hand", {});
    ShapeWith(hand, "Sleeve", 4, 5);
    Square(hand);
    hand.I(6).I(pieces ? 7 : -1).I(0).I(2).I(1).I(2);
    hand.F({1, 0, 0, 0, 1, 0, 0, 0, 1}).F({0, 0, 0}).F(1).I(2).B(1);
    BoneWith(hand, 3, {{0, 1.0f}, {1, 1.0f}, {2, 1.0f}, {3, 0.75f}});
    BoneWith(hand, 4, {{3, 0.25f}});
    // One piece of one strip, with two weights for each corner.
    hand.I(1).W(4).W(2).W(2).W(1).W(2).W(0).W(w.bone);
    hand.B(1).W(0).W(1).W(2).W(w.corner).B(1).F({1, 0, 1, 0, 1, 0, 0.75f, w.weight});
    hand.W(4).B(1).W(0).W(1).W(2).W(w.last).B(1);
    for (const int bone : {0, 1, 0, 1, 0, 1, 0, w.boneOf})
        hand.B(bone);
    return hand.I(1).I(0);
}
} // namespace

TEST_CASE("models nodes: what hangs on what, and where")
{
    Hand hand;
    hand.Start({"NiNode", "NiTriShape", "NiTriShapeData", "NiBillboardNode"}, {0, 0, 0, 1, 2, 3});
    hand.SmallNode("Scene", {1, 5});
    Moved(hand, "Lid", 15, {2, 3});
    Moved(hand, "FlameNode0", 14, {});
    ShapeWith(hand, "Lid:0", 4, -1);
    Square(hand);
    hand.SmallNode("FlameNode0", {}).W(0);
    hand.I(1).I(0);
    const auto model = Read(hand);
    REQUIRE(model);
    const Tree tree = TreeOf(*model);
    REQUIRE(tree.nodes.size() == 5);
    const char* const names[] = {"Scene", "Lid", "FlameNode0", "Lid:0", "FlameNode0"};
    const std::uint32_t above[] = {NO_NODE, 0, 1, 1, 0};
    for (std::size_t i = 0; i < 5; ++i)
    {
        CHECK_EQ(tree.nodes[i].name, names[i]);
        CHECK_EQ(tree.nodes[i].above, above[i]);
        CHECK_EQ(tree.nodes[i].hidden, i == 1);
        CHECK_EQ(tree.nodes[i].isShape, i == 3);
        CHECK_EQ(tree.nodes[i].facesEye, i == 4);
        CHECK(!tree.nodes[i].hasBody);
        CHECK_EQ(tree.NumberOf(tree.nodes[i].placed), i);
    }
    CHECK(Near(tree.nodes[2].place.translation, {10, 0, 0}));
    CHECK(Near(tree.nodes[2].inModel.translation, {10, 20, 0})); // 10 of a node twice as large, and x is y there.
    CHECK_EQ(tree.nodes[2].inModel.scale, 4);
    CHECK_EQ(tree.Find("FlameNode0"), 2u);
    CHECK_EQ(tree.Find("FlameNode0", 3), 4u);
    CHECK_EQ(tree.Find("FlameNode0", 5), NO_NODE);
    CHECK_EQ(tree.Find("lid"), NO_NODE);
    CHECK_EQ(tree.NumberOf(nullptr), NO_NODE);
    const std::vector<PlacedShape> shapes = ShapesOf(*model, {true, true, true});
    REQUIRE(shapes.size() == 1);
    CHECK_EQ(tree.NumberOf(shapes[0].shape), 3u);
}

TEST_CASE("models nodes: all roots count, and one that hangs in two places is there twice")
{
    Hand hand;
    hand.Start({"NiNode"}, {0, 0, 0});
    hand.SmallNode("First", {2}).SmallNode("Second", {2}).SmallNode("Both", {});
    hand.I(2).I(0).I(1);
    const auto model = Read(hand);
    REQUIRE(model);
    const Tree tree = TreeOf(*model);
    REQUIRE(tree.nodes.size() == 4);
    CHECK_EQ(tree.nodes[1].above, 0u);
    CHECK_EQ(tree.nodes[2].above, NO_NODE);
    CHECK_EQ(tree.nodes[3].above, 2u);
    CHECK_EQ(tree.NumberOf(tree.nodes[3].placed), 1u);
    CHECK_EQ(TreeOf(Model()).nodes.size(), 0u);
}

TEST_CASE("models skins: the pieces of the file")
{
    const auto model = Read(Skinned(true));
    REQUIRE(model);
    const Tree tree = TreeOf(*model);
    const Shape* const shape = As<Shape>(tree.nodes[3].placed);
    REQUIRE(shape);
    Skin skin;
    std::string error;
    REQUIRE(SkinOf(*model, *shape, skin, error));
    REQUIRE(skin.bones.size() == 2 && skin.pieces.size() == 1);
    CHECK_EQ(skin.bones[0].name, "Arm");
    CHECK_EQ(skin.bones[1].name, "Hand");
    CHECK(Near(skin.bones[1].fromMesh.translation, {4, 0, 0}));
    CHECK_EQ(skin.corners, 4u);
    const Skin::Piece& piece = skin.pieces[0];
    CHECK(piece.bones == std::vector<std::uint16_t>({0, 1}));
    CHECK(piece.inMesh == std::vector<std::uint16_t>({0, 1, 2, 3}));
    REQUIRE(piece.weights.size() == 16 && piece.boneOf.size() == 16);
    CHECK(piece.weights[12] == 0.75f && piece.weights[13] == 0.25f && piece.weights[14] == 0);
    CHECK(piece.boneOf[12] == 0 && piece.boneOf[13] == 1);
    REQUIRE(piece.triangles.size() == 2);
    CHECK(piece.triangles[1].a == 2 && piece.triangles[1].b == 1 && piece.triangles[1].c == 3);
}

TEST_CASE("models skins: without pieces the mesh is one")
{
    const auto model = Read(Skinned(false));
    REQUIRE(model);
    Skin skin;
    std::string error;
    REQUIRE(SkinOf(*model, *model->Get<Shape>(Link{3}), skin, error));
    REQUIRE(skin.pieces.size() == 1);
    const Skin::Piece& piece = skin.pieces[0];
    REQUIRE(piece.weights.size() == 16);
    float arm = 0, hand = 0;
    for (int i = 12; i < 16; ++i)
        (piece.boneOf[static_cast<std::size_t>(i)] == 0 ? arm : hand) += piece.weights[static_cast<std::size_t>(i)];
    CHECK_EQ(arm, 0.75f);
    CHECK_EQ(hand, 0.25f);
    CHECK_EQ(piece.triangles.size(), 2u);
    CHECK_EQ(piece.inMesh.size(), 4u);
}

TEST_CASE("models skins: damaged ones are refused with the reason")
{
    const auto why = [](const Wrong& wrong)
    {
        const auto model = Read(Skinned(true, wrong));
        Skin skin;
        std::string error;
        if (!model)
            return error;
        CHECK(!SkinOf(*model, *model->Get<Shape>(Link{3}), skin, error));
        CHECK(skin.bones.empty() && skin.pieces.empty());
        return error;
    };
    const std::string of = "the skin of \"Sleeve\": ";
    Wrong bone, boneOf, corner, last, weight;
    bone.bone = 2;
    boneOf.boneOf = 2;
    corner.corner = 4;
    last.last = 4;
    weight.weight = std::nanf("");
    CHECK_EQ(why(bone), of + "a bone that it does not have");
    CHECK_EQ(why(boneOf), of + "a bone that it does not have");
    CHECK_EQ(why(corner), of + "a corner that the mesh does not have");
    CHECK_EQ(why(last), of + "a triangle with a corner that is not there");
    CHECK_EQ(why(weight), of + "a weight that is not finite");

    // A shape without a skin is no fault.
    Hand hand;
    hand.Start({"NiTriShape"}, {0});
    ShapeWith(hand, "Plain", -1, -1).I(1).I(0);
    const auto model = Read(hand);
    REQUIRE(model);
    Skin skin;
    std::string error = "old";
    CHECK(!SkinOf(*model, *model->Get<Shape>(Link{0}), skin, error));
    CHECK_EQ(error, "");
}
