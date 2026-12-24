// What a shape is made from, and what is refused.
#include "Check.h"
#include "septim/bodies/World.h"

#include <cmath>
#include <limits>

using namespace septim::bodies;

namespace
{
Piece Of(Piece::Kind kind)
{
    Piece piece;
    piece.kind = kind;
    piece.half = {10, 10, 10};
    piece.ends[0] = {0, 0, -10};
    piece.ends[1] = {0, 0, 10};
    piece.radius = 10;
    piece.points = {{-10, -10, -10}, {10, -10, -10}, {0, 10, -10}, {0, 0, 10}};
    piece.corners = {0, 2, 1, 0, 1, 3, 1, 2, 3, 2, 0, 3};
    return piece;
}

const Piece::Kind ALL[] = {Piece::Kind::Sphere,   Piece::Kind::Box,  Piece::Kind::Capsule,
                           Piece::Kind::Cylinder, Piece::Kind::Hull, Piece::Kind::Mesh};

// Where a thing comes to rest that falls from 100 onto a floor at 0.
float RestsAt(const std::vector<Piece>& pieces)
{
    World world;
    Piece floor;
    floor.half = {500, 500, 50};
    Body ground;
    ground.shape = Shape::Make({floor}, Shape::For::Still);
    ground.place.at.z = -50;
    CHECK(static_cast<bool>(world.Add(ground)));
    Body body;
    std::string wrong;
    body.shape = Shape::Make(pieces, Shape::For::Loose, &wrong);
    CHECK_EQ(wrong, "");
    body.weight = 1;
    body.awake = true;
    body.place.at.z = 100;
    const BodyId id = world.Add(body, &wrong);
    CHECK_EQ(wrong, "");
    for (int i = 0; i < 600; ++i)
        CHECK(world.Step());
    CHECK(!world.Read(id).awake);
    return world.Read(id).place.at.z;
}

bool Near(float value, float wanted, float within = 0.2f) { return std::abs(value - wanted) < within; }
} // namespace

TEST_CASE("every kind of piece can fall and rests on the floor")
{
    for (const Piece::Kind kind : ALL)
    {
        const float z = RestsAt({Of(kind)});
        CHECK(z > 2 && z < 21);
    }
    CHECK(Near(RestsAt({Of(Piece::Kind::Sphere)}), 10));
    CHECK(Near(RestsAt({Of(Piece::Kind::Box)}), 10));
}

TEST_CASE("the rounding lies outside the size")
{
    Piece box = Of(Piece::Kind::Box);
    box.rounding = 0.7f;
    CHECK(Near(RestsAt({box}), 10.7f, 0.1f));

    Piece hull = Of(Piece::Kind::Hull);
    hull.points.clear();
    for (const float x : {-10.0f, 10.0f})
        for (const float y : {-10.0f, 10.0f})
            for (const float z : {-4.0f, 4.0f})
                hull.points.push_back({x, y, z});
    hull.rounding = 0.7f;
    CHECK(Near(RestsAt({hull}), 4.7f, 0.1f));
}

TEST_CASE("a loose thing of flat triangles has its rounding as thickness")
{
    Piece poster = Of(Piece::Kind::Mesh);
    poster.points = {{-10, -10, 0}, {10, -10, 0}, {10, 10, 0}, {-10, 10, 0}};
    poster.corners = {0, 1, 2, 0, 2, 3};
    poster.rounding = 0.7f;
    CHECK(Near(RestsAt({poster}), 0.7f, 0.1f));
}

TEST_CASE("a piece lies where it is put in the body")
{
    Piece box = Of(Piece::Kind::Box);
    box.half = {10, 10, 2};
    box.place.at = {0, 0, 30};
    CHECK(Near(RestsAt({box}), -28));

    // Turned a quarter about x: what was along y is up.
    Piece plank = Of(Piece::Kind::Box);
    plank.half = {20, 2, 20};
    plank.place.turn = {std::sqrt(0.5f), 0, 0, std::sqrt(0.5f)};
    CHECK(Near(RestsAt({plank}), 2));

    Piece rod = Of(Piece::Kind::Capsule);
    rod.ends[0] = {-20, 0, 5};
    rod.ends[1] = {20, 0, 5};
    rod.radius = 3;
    Piece other = rod;
    other.place.at = {0, 15, 0};
    CHECK(Near(RestsAt({rod, other}), -2));
}

TEST_CASE("flat hulls, and points on a line, still have a body")
{
    Piece flat = Of(Piece::Kind::Hull);
    flat.points = {{-10, -10, 0}, {10, -10, 0}, {10, 10, 0}, {-10, 10, 0}};
    CHECK(Near(RestsAt({flat}), 0));
    flat.points = {{-10, 0, 0}, {10, 0, 0}};
    flat.rounding = 0.7f;
    CHECK(Near(RestsAt({flat}), 0.7f));
    flat.points = {{0, 0, 0}};
    CHECK(Near(RestsAt({flat}), 0.7f));
}

TEST_CASE("nonsense gives nothing, and says why")
{
    const float bad = std::numeric_limits<float>::quiet_NaN();
    const auto refused = [](const std::vector<Piece>& pieces)
    {
        std::string wrong;
        for (const Shape::For use : {Shape::For::Still, Shape::For::Loose})
        {
            if (Shape::Make(pieces, use, &wrong) || wrong.empty())
                return false;
        }
        return true;
    };
    CHECK(refused({}));
    for (const Piece::Kind kind : ALL)
    {
        Piece piece = Of(kind);
        piece.place.at.x = bad;
        CHECK(refused({piece}));
        piece = Of(kind);
        piece.place.turn = {0, 0, 0, 0};
        CHECK(refused({piece}));
        piece = Of(kind);
        piece.half.y = bad;
        piece.radius = -1;
        piece.points[2].z = std::numeric_limits<float>::infinity();
        CHECK(refused({piece}));
        CHECK(refused({Of(Piece::Kind::Box), piece})); // One bad piece is enough.
    }
    Piece piece = Of(Piece::Kind::Hull);
    piece.points.clear();
    CHECK(refused({piece}));
}

TEST_CASE("triangles without a size are left out, and a mesh of only those is refused")
{
    Piece mesh = Of(Piece::Kind::Mesh);
    mesh.corners.insert(mesh.corners.end(), {0, 0, 1});
    CHECK(static_cast<bool>(Shape::Make({mesh}, Shape::For::Still)));
    mesh.corners = {0, 0, 1};
    CHECK(!Shape::Make({mesh}, Shape::For::Still));
    mesh = Of(Piece::Kind::Mesh);
    mesh.corners[4] = 77;
    CHECK(!Shape::Make({mesh}, Shape::For::Still));
    mesh = Of(Piece::Kind::Mesh);
    mesh.corners.pop_back();
    CHECK(!Shape::Make({mesh}, Shape::For::Still));
    mesh = Of(Piece::Kind::Mesh);
    mesh.materials = {1, 2};
    CHECK(!Shape::Make({mesh}, Shape::For::Still));
    mesh.materials = {1, 2, 3, 4};
    CHECK(static_cast<bool>(Shape::Make({mesh}, Shape::For::Still)));
}
