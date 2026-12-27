// The files here are made by hand, in the layout of 20.0.0.5.
#include "Check.h"

#include "Hand.h"
#include "septim/models/Nodes.h"
#include "septim/models/Solids.h"

#include <cmath>

using namespace septim::models;
using namespace septim::models::made;

namespace
{
using Kind = SolidPiece::Kind;

bool Near(const Vec3& a, const Vec3& b, float off = 1e-4f)
{
    return std::fabs(a.x - b.x) < off && std::fabs(a.y - b.y) < off && std::fabs(a.z - b.z) < off;
}

struct Rigid
{
    int shape = 0, layer = 1, motion = 7;
    Vec3 move{};
    Vec4 turn{0, 0, 0, 1};
    Vec3 inertia{}, center{};
    float weight = 0;
};
Hand& Body(Hand& hand, const Rigid& r)
{
    hand.I(r.shape).B(r.layer).B(0).W(0).I(0).I(0).I(0).I(0).I(0).B(1).B(0).W(0).W(0).W(0).I(0);
    for (int i = 0; i < 6; ++i)
        hand.W(0);
    hand.Put(r.move).F(0).Put(r.turn).F({0, 0, 0, 0, 0, 0, 0, 0});
    hand.F({r.inertia.x, 0, 0, 9, 0, r.inertia.y, 0, 9, 0, 0, r.inertia.z, 9}).Put(r.center).F(0);
    hand.F({r.weight, 0.1f, 0.05f, 0.4f, 0.2f, 100, 31.4f, 0.1f}).B(r.motion).B(0).B(0).B(1);
    return hand.I(0).I(0).I(0).I(0).I(0);
}
// The node moved, turned a quarter so that x goes to y, and twice as large.
Hand& NodeWith(Hand& hand, int object, const std::vector<int>& children = {}, bool moved = false)
{
    hand.NameAndFlags("a");
    if (moved)
        hand.F({10, 0, 0}).F({0, -1, 0, 1, 0, 0, 0, 0, 1}).F(2);
    else
        hand.Unmoved();
    hand.I(0).I(object).I(static_cast<int>(children.size()));
    for (const int child : children)
        hand.I(child);
    return hand.I(0);
}
Hand& Object(Hand& hand, int node, int body) { return hand.I(node).W(1).I(body); }
Hand& Box(Hand& hand, int material, std::initializer_list<float> half)
{
    return hand.I(material).F(0.1f).I(0).I(0).F(half).F(1);
}
// Two triangles in one strip, that lie flat and face up.
Hand& Strip(Hand& hand, int last = 3)
{
    hand.I(0).W(4).B(0).B(0).B(1).F({0, 0, 0, 2, 0, 0, 0, 2, 0, 2, 2, 0}).W(0).B(0);
    hand.F({1, 1, 0}).F(2).B(0).W(0x4000).I(-1).W(2);
    return hand.W(1).W(4).B(1).W(0).W(1).W(2).W(last);
}
Hand& Strips(Hand& hand, int data)
{
    hand.I(3).F(0.1f);
    for (int i = 0; i < 6; ++i)
        hand.I(0);
    return hand.F({1, 1, 1}).I(0).I(1).I(data).I(0);
}
std::unique_ptr<const Model> Read(const Hand& hand)
{
    std::string error;
    auto model = ReadModel(hand.bytes.data(), hand.bytes.size(), error);
    CHECK_EQ(error, "");
    return model;
}

Hand OneMesh()
{
    Hand hand;
    hand.Start({"NiNode", "bhkCollisionObject", "bhkRigidBody", "bhkMoppBvTreeShape", "bhkNiTriStripsShape",
                "NiTriStripsData"},
               {0, 1, 2, 3, 4, 5});
    NodeWith(hand, 1, {}, true);
    Object(hand, 0, 2);
    Body(hand, {3});
    hand.I(4).I(9).I(0).I(0).F(1).I(0).F({0, 0, 0}).F(1);
    Strips(hand, 5);
    Strip(hand);
    hand.I(1).I(0);
    return hand;
}
Hand OneList()
{
    Hand hand;
    hand.Start({"NiNode", "bhkCollisionObject", "bhkRigidBodyT", "bhkListShape", "bhkConvexTransformShape",
                "bhkBoxShape", "bhkCapsuleShape", "bhkConvexVerticesShape", "bhkSphereShape"},
               {0, 1, 2, 3, 4, 5, 6, 7, 8});
    NodeWith(hand, 1);
    Object(hand, 0, 2);
    Rigid loose{3, 4, 4, {0, 0, 1}, {0, 0, std::sqrt(0.5f), std::sqrt(0.5f)}, {1, 2, 3}, {1, 0, 0}, 5};
    Body(hand, loose);
    hand.I(4).I(4).I(6).I(7).I(8).I(5).F({0, 0, 0, 0, 0, 0}).I(0);
    // Column by column: x goes to z, y stays, z goes to -x. The last number is left over from something else.
    hand.I(5).I(0).F(0.1f).I(0).I(0).F({0, 0, 1, 0, 0, 1, 0, 0, -1, 0, 0, 0, 2, 0, 0, 0.5f});
    Box(hand, 0, {1, 2, 3});
    hand.I(1).F(0.3f).I(0).I(0).F({0, 0, 0}).F(0.3f).F({1, 0, 0}).F(0.3f);
    hand.I(1).F(0.1f).F({0, 0, 0, 0, 0, 0}).I(1).F({1, 0, 0, 0}).I(0);
    hand.I(1).F(2);
    hand.I(1).I(0);
    return hand;
}
// What always holds.
void AskSolids(const Model& model)
{
    const Tree tree = TreeOf(model);
    for (const SolidBody& body : SolidsOf(model, 2))
    {
        const std::uint32_t node = tree.NumberOf(body.on);
        CHECK(node != NO_NODE && tree.nodes[node].hasBody);
        CHECK(body.on && body.block && !body.pieces.empty() && body.place.scale == 1);
        for (const SolidPiece& piece : body.pieces)
        {
            const std::size_t triangles = piece.corners.size() / 3;
            CHECK(piece.corners.size() % 3 == 0 && piece.fronts.size() == triangles);
            CHECK(piece.materials.empty() || piece.materials.size() == triangles);
            CHECK((triangles > 0) == (piece.kind == SolidPiece::Kind::Mesh));
            for (const std::uint32_t corner : piece.corners)
                if (corner >= piece.points.size())
                    CHECK(corner < piece.points.size());
        }
    }
}

TEST_CASE("models solids: only the kind with a T uses the place that it has")
{
    for (const bool withPlace : {false, true})
    {
        Hand hand;
        hand.Start({"NiNode", "bhkCollisionObject", withPlace ? "bhkRigidBodyT" : "bhkRigidBody", "bhkBoxShape"},
                   {0, 1, 2, 3});
        NodeWith(hand, 1);
        Object(hand, 0, 2);
        // A quarter about z as in the books: x goes to y.
        Body(hand, {3, 1, 7, {1, 2, 3}, {0, 0, std::sqrt(0.5f), std::sqrt(0.5f)}});
        Box(hand, 9, {1, 2, 3});
        const auto model = Read(hand.I(1).I(0));
        REQUIRE(model != nullptr);
        const auto bodies = SolidsOf(*model);
        REQUIRE(bodies.size() == 1 && bodies[0].pieces.size() == 1);
        const SolidBody& body = bodies[0];
        CHECK(body.motion == SolidBody::Motion::Still && !body.zone && body.layer == 1 && body.leftOut == 0);
        CHECK(std::fabs(body.friction - 0.4f) < 1e-6f && std::fabs(body.bounce - 0.2f) < 1e-6f);
        const SolidPiece& box = body.pieces[0];
        CHECK(box.kind == Kind::Box && box.material == 9 && Near(box.half, {7, 14, 21}));
        CHECK(std::fabs(box.rounding - 0.7f) < 1e-5f);
        CHECK(Near(box.move, withPlace ? Vec3{7, 14, 21} : Vec3{0, 0, 0}));
        CHECK(Near({box.turn.m[0], box.turn.m[3], box.turn.m[6]}, withPlace ? Vec3{0, 1, 0} : Vec3{1, 0, 0}));
    }
}

TEST_CASE("models solids: sizes of the node and of the thing are in the pieces, and strips are in units of the model")
{
    const auto model = Read(OneMesh());
    REQUIRE(model != nullptr);
    const auto bodies = SolidsOf(*model, 3);
    REQUIRE(bodies.size() == 1 && bodies[0].pieces.size() == 1);
    CHECK(Near(bodies[0].place.translation, {30, 0, 0}) && bodies[0].place.scale == 1);
    const SolidPiece& mesh = bodies[0].pieces[0];
    CHECK(mesh.kind == Kind::Mesh && mesh.material == 3); // The innermost.
    REQUIRE(mesh.points.size() == 4 && mesh.corners.size() == 6 && mesh.fronts.size() == 2);
    CHECK(Near(mesh.points[3], {12, 12, 0}));
    CHECK(Near(mesh.fronts[0], {0, 0, 1}) && Near(mesh.fronts[1], {0, 0, 1}));
    CHECK(std::fabs(mesh.rounding - 4.2f) < 1e-5f);
}

TEST_CASE("models solids: a list with moved shapes, and the numbers of a loose thing")
{
    const auto model = Read(OneList());
    REQUIRE(model != nullptr);
    const auto bodies = SolidsOf(*model);
    REQUIRE(bodies.size() == 1 && bodies[0].pieces.size() == 4);
    const SolidBody& body = bodies[0];
    CHECK(body.motion == SolidBody::Motion::Loose && body.weight == 5 && body.layer == 4);
    CHECK(Near(body.middle, {0, 7, 7}));
    // Turned a quarter, what it takes about x and about y change places.
    CHECK(std::fabs(body.inertia.m[0] - 98) < 1e-3f && std::fabs(body.inertia.m[4] - 49) < 1e-3f);
    CHECK(std::fabs(body.inertia.m[8] - 147) < 1e-3f && std::fabs(body.inertia.m[1]) < 1e-3f);
    CHECK(std::fabs(body.topSpeed - 700) < 1e-3f && std::fabs(body.topSpin - 31.4f) < 1e-5f);

    const SolidPiece &box = body.pieces[0], &capsule = body.pieces[1], &hull = body.pieces[2], &ball = body.pieces[3];
    CHECK(box.kind == Kind::Box && box.material == 5 && Near(box.move, {0, 14, 7}));
    CHECK(Near({box.turn.m[0], box.turn.m[3], box.turn.m[6]}, {0, 0, 1}));  // Its x goes up,
    CHECK(Near({box.turn.m[2], box.turn.m[5], box.turn.m[8]}, {0, -1, 0})); // and its z to -x, and then with the body.
    CHECK(capsule.kind == Kind::Capsule && Near(capsule.ends[1], {7, 0, 0}) &&
          std::fabs(capsule.radius - 2.1f) < 1e-5f);
    CHECK(Near(capsule.move, {0, 0, 7}));
    CHECK(hull.kind == Kind::Hull && hull.points.size() == 1 && Near(hull.points[0], {0, 7, 7}));
    CHECK(ball.kind == Kind::Sphere && ball.radius == 14);
}

TEST_CASE("models solids: what is not there is left out and counted")
{
    Hand hand;
    hand.Start(
        {"NiNode", "bhkCollisionObject", "bhkRigidBody", "bhkListShape", "bhkNiTriStripsShape", "NiTriStripsData"},
        {0, 0, 0, 1, 1, 2, 2, 3, 4, 5});
    NodeWith(hand, 3, {1, 2});
    NodeWith(hand, 4);
    NodeWith(hand, -1);
    Object(hand, 0, 5);
    Object(hand, 1, 6);
    Body(hand, {7, 2, 6});
    Body(hand, {-1});
    hand.I(2).I(8).I(-1).I(0).F({0, 0, 0, 0, 0, 0}).I(0);
    Strips(hand, 9);
    Strip(hand, 4); // The second triangle goes past the last corner.
    const auto model = Read(hand.I(1).I(0));
    REQUIRE(model != nullptr);
    const auto bodies = SolidsOf(*model);
    REQUIRE(bodies.size() == 1 && bodies[0].pieces.size() == 1); // The other has no shape at all.
    CHECK(bodies[0].motion == SolidBody::Motion::Driven);
    CHECK_EQ(bodies[0].leftOut, 2u);
    CHECK_EQ(bodies[0].pieces[0].corners.size(), std::size_t{3});
}

TEST_CASE("damaged: solids of files with one wrong byte")
{
    int read = 0, refused = 0;
    for (const Hand& whole : {OneMesh(), OneList()})
        for (std::size_t i = 0; i < whole.bytes.size(); ++i)
            for (const int change : {1, 0x40, 0x7F, 0x80, 0xFF})
            {
                std::vector<std::uint8_t> bytes = whole.bytes;
                bytes[i] = static_cast<std::uint8_t>(bytes[i] ^ change);
                std::string error;
                if (const auto model = ReadModel(bytes.data(), bytes.size(), error))
                {
                    ++read;
                    AskSolids(*model);
                }
                else
                    ++refused;
            }
    CHECK(read > 1000 && refused > 100);
}
} // namespace
