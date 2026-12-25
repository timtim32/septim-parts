#include "septim/bodies/Shape.h"

#include "Convert.h"
#include "septim/jolt/Start.h"

#include <Jolt/Geometry/ConvexHullBuilder.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>

#include <algorithm>
#include <array>
#include <map>

namespace septim
{
namespace bodies
{
namespace
{
constexpr float THIN = 0.05f;       // In game units: nothing is thinner than this to all sides.
constexpr float LARGEST = 1e7f;     // In game units: larger numbers come from a broken file.
constexpr float MOST_ROUND = 0.05f; // In metres, for the inside of Jolt. The outside stays as it is.
// In game units: the skin that everything has on its inside, also without a rounding. As long as two things are no
// deeper in each other than their skins, Jolt knows the way out for sure. Without a skin two flat faces that just touch
// were now and then pushed 8 units sideways in one step, and high stacks fell.
constexpr float SKIN = 0.2f;

using Triangle = std::array<std::uint32_t, 3>;

struct Made
{
    JPH::RefConst<JPH::Shape> shape;
    JPH::Vec3 at = JPH::Vec3::sZero();
    JPH::Quat turn = JPH::Quat::sIdentity();
};

class Maker
{
public:
    Maker(float itsUnit, Shape::For itsUse) : unit(itsUnit), use(itsUse) {}

    std::string wrong;
    bool hasMesh = false;
    float roundest = 0; // Of the meshes.
    std::vector<Made> made;

    bool Add(const Piece& piece, std::uint32_t number)
    {
        if (!Finite(piece.place) || !Sane(piece.place.at))
            return Fail("the place of a piece is not a number");
        if (!std::isfinite(piece.radius) || !std::isfinite(piece.rounding) || piece.radius < 0 || piece.rounding < 0 ||
            piece.radius > LARGEST || piece.rounding > LARGEST)
            return Fail("the radius of a piece is not a size");
        material = new Material(piece.material);
        const float rounding = piece.rounding * unit;
        switch (piece.kind)
        {
        case Piece::Kind::Sphere:
            if (piece.radius <= 0)
                return Fail("a sphere without a size");
            return Keep(JPH::SphereShapeSettings(piece.radius * unit, material), piece, number);
        case Piece::Kind::Box:
        {
            if (!Sane(piece.half) || piece.half.x < 0 || piece.half.y < 0 || piece.half.z < 0)
                return Fail("the size of a box is not a size");
            // Thinner than its rounding, as an arrow is: with the corners of a box it would stay standing on its edge.
            if (std::min({piece.half.x, piece.half.y, piece.half.z}) < piece.rounding)
                return AddThinBox(piece, number);
            const JPH::Vec3 half = JPH::Vec3::sMax(To(piece.half, unit) + JPH::Vec3::sReplicate(rounding),
                                                   JPH::Vec3::sReplicate(THIN * unit));
            const float round = std::min({std::max(rounding, SKIN * unit), MOST_ROUND, half.ReduceMin() * 0.5f});
            return Keep(JPH::BoxShapeSettings(half, round, material), piece, number);
        }
        case Piece::Kind::Capsule:
        case Piece::Kind::Cylinder:
            return AddLong(piece, number);
        case Piece::Kind::Hull:
            return AddHull(piece, number);
        case Piece::Kind::Mesh:
            return use == Shape::For::Loose ? AddHull(piece, number) : AddMesh(piece, number);
        }
        return Fail("a piece of an unknown kind");
    }

    JPH::RefConst<JPH::Shape> Whole()
    {
        if (made.empty())
        {
            Fail("a shape without pieces");
            return nullptr;
        }
        JPH::ShapeSettings::ShapeResult result;
        if (made.size() == 1)
        {
            const Made& one = made.front();
            if (one.at == JPH::Vec3::sZero() && one.turn == JPH::Quat::sIdentity())
                return one.shape;
            result = JPH::RotatedTranslatedShapeSettings(one.at, one.turn, one.shape).Create();
        }
        else
        {
            JPH::StaticCompoundShapeSettings all;
            for (const Made& one : made)
                all.AddShape(one.at, one.turn, one.shape);
            result = all.Create();
        }
        if (result.HasError())
        {
            Fail(result.GetError().c_str());
            return nullptr;
        }
        return result.Get();
    }

    // A place inside it, and the largest ball about that place that fits in.
    void Core(JPH::Vec3& core, float& inner) const
    {
        const Made* largest = &made.front();
        for (const Made& one : made)
            if (one.shape->GetVolume() > largest->shape->GetVolume())
                largest = &one;
        core = largest->at + largest->turn * largest->shape->GetCenterOfMass();
        inner = largest->shape->GetInnerRadius();
    }

private:
    const float unit;
    const Shape::For use;
    JPH::RefConst<Material> material;

    static bool Sane(const Vec& v)
    {
        return Finite(v) && std::max({std::abs(v.x), std::abs(v.y), std::abs(v.z)}) <= LARGEST;
    }

    bool Fail(const char* why)
    {
        if (wrong.empty())
            wrong = why;
        return false;
    }

    bool Keep(JPH::ShapeSettings&& settings, const Piece& piece, std::uint32_t number,
              JPH::Vec3 at = JPH::Vec3::sZero(), JPH::Quat turn = JPH::Quat::sIdentity())
    {
        settings.SetEmbedded();
        settings.mUserData = number;
        const JPH::ShapeSettings::ShapeResult result = settings.Create();
        if (result.HasError())
            return Fail(result.GetError().c_str());
        const JPH::Quat outer = To(piece.place.turn);
        made.push_back({result.Get(), To(piece.place.at, unit) + outer * at, (outer * turn).Normalized()});
        return true;
    }

    // Capsules and cylinders: Jolt has them along y about their middle.
    bool AddLong(const Piece& piece, std::uint32_t number)
    {
        if (!Sane(piece.ends[0]) || !Sane(piece.ends[1]) || piece.radius <= 0)
            return Fail("a capsule or cylinder without a size");
        const JPH::Vec3 from = To(piece.ends[0], unit), to = To(piece.ends[1], unit), along = to - from;
        const float length = along.Length(), radius = piece.radius * unit;
        const JPH::Vec3 middle = (from + to) * 0.5f;
        const JPH::Quat turn =
            length > 1e-6f ? JPH::Quat::sFromTo(JPH::Vec3::sAxisY(), along / length) : JPH::Quat::sIdentity();
        if (piece.kind == Piece::Kind::Capsule)
        {
            if (length < 1e-4f)
                return Keep(JPH::SphereShapeSettings(radius, material), piece, number, middle);
            return Keep(JPH::CapsuleShapeSettings(length * 0.5f, radius, material), piece, number, middle, turn);
        }
        const float rounding = piece.rounding * unit;
        const float half = std::max(length * 0.5f + rounding, THIN * unit);
        const float round =
            std::min({std::max(rounding, SKIN * unit), MOST_ROUND, half * 0.5f, (radius + rounding) * 0.5f});
        return Keep(JPH::CylinderShapeSettings(half, radius + rounding, round, material), piece, number, middle, turn);
    }

    bool AddThinBox(Piece piece, std::uint32_t number)
    {
        const Vec h = piece.half;
        piece.points.clear();
        for (int corner = 0; corner < 8; ++corner)
            piece.points.push_back({corner & 1 ? h.x : -h.x, corner & 2 ? h.y : -h.y, corner & 4 ? h.z : -h.z});
        return AddHull(piece, number);
    }

    bool AddHull(const Piece& piece, std::uint32_t number)
    {
        if (piece.points.empty())
            return Fail("a hull without points");
        JPH::Array<JPH::Vec3> points;
        points.reserve(piece.points.size());
        JPH::AABox box;
        for (const Vec& p : piece.points)
        {
            if (!Sane(p))
                return Fail("a point of a hull is not a number");
            points.push_back(To(p, unit));
            box.Encapsulate(points.back());
        }
        const float skin = std::max(piece.rounding, THIN) * unit;
        const float tolerance = std::min(1e-3f, std::max(box.GetSize().ReduceMax(), skin) * 0.01f);

        // Jolt rounds a hull inside the size given, so the skin goes on first: every face is moved out.
        JPH::ConvexHullShapeSettings settings;
        settings.mMaterial = material;
        settings.mMaxConvexRadius = std::min(std::max(skin, SKIN * unit), MOST_ROUND);
        // Finer than the skin, or the flat sides come out aslant, and nothing stays lying on them.
        settings.mHullTolerance = std::min(tolerance, skin * 0.2f);
        JPH::ConvexHullBuilder builder(points);
        const char* error = nullptr;
        const auto result = builder.Initialize(256, tolerance, error);
        if (result == JPH::ConvexHullBuilder::EResult::Success ||
            result == JPH::ConvexHullBuilder::EResult::MaxVerticesReached)
        {
            for (const JPH::ConvexHullBuilder::Face* face : builder.GetFaces())
            {
                const JPH::Vec3 out = face->mNormal.NormalizedOr(JPH::Vec3::sZero()) * skin;
                const JPH::ConvexHullBuilder::Edge* edge = face->mFirstEdge;
                do
                {
                    settings.mPoints.push_back(points[static_cast<size_t>(edge->mStartIdx)] + out);
                    edge = edge->mNextEdge;
                } while (edge != face->mFirstEdge);
            }
        }
        else // All on one line, or one point.
        {
            for (const JPH::Vec3 p : {box.mMin, box.mMax})
                for (int corner = 0; corner < 8; ++corner)
                    settings.mPoints.push_back(p + skin * JPH::Vec3(corner & 1 ? 1.0f : -1.0f,
                                                                    corner & 2 ? 1.0f : -1.0f,
                                                                    corner & 4 ? 1.0f : -1.0f));
        }
        settings.SetEmbedded();
        settings.mUserData = number;
        if (settings.Create().HasError()) // Jolt cannot make every hull that finely.
        {
            settings.ClearCachedResult();
            settings.mHullTolerance = tolerance;
        }
        return Keep(std::move(settings), piece, number);
    }

    // Each triangle twice, once for each side. Jolt stops things at the front of a triangle only, and in the files
    // neighbours often face different ways. First they are made to face one way together, so that Jolt sees which edges
    // lie in a flat floor and lets things slide over them.
    bool AddMesh(const Piece& piece, std::uint32_t number)
    {
        if (piece.corners.empty() || piece.corners.size() % 3 != 0)
            return Fail("a mesh without triangles");
        if (!piece.materials.empty() && piece.materials.size() != piece.corners.size() / 3)
            return Fail("a mesh needs a material for each triangle");
        if (!piece.fronts.empty() && piece.fronts.size() != piece.corners.size() / 3)
            return Fail("a mesh needs a front for each triangle");

        // Points at the same place become one.
        std::map<std::array<float, 3>, std::uint32_t> known;
        std::vector<std::uint32_t> same;
        JPH::VertexList points;
        for (const Vec& p : piece.points)
        {
            if (!Sane(p))
                return Fail("a point of a mesh is not a number");
            const auto found = known.emplace(std::array<float, 3>{p.x + 0.0f, p.y + 0.0f, p.z + 0.0f},
                                             static_cast<std::uint32_t>(points.size()));
            if (found.second)
                points.push_back(JPH::Float3(p.x * unit, p.y * unit, p.z * unit));
            same.push_back(found.first->second);
        }

        std::vector<Triangle> triangles;
        std::vector<std::uint32_t> materialOf;
        JPH::PhysicsMaterialList materials;
        std::map<std::uint32_t, std::uint32_t> materialPlace;
        std::vector<JPH::Vec3> fronts; // Of length 1 or 0, in the body.
        std::map<Triangle, size_t> seen;
        for (size_t t = 0; t < piece.corners.size() / 3; ++t)
        {
            Triangle triangle{};
            for (size_t c = 0; c < 3; ++c)
            {
                if (piece.corners[t * 3 + c] >= same.size())
                    return Fail("a triangle names a point that is not there");
                triangle[c] = same[piece.corners[t * 3 + c]];
            }
            Triangle sorted = triangle;
            std::sort(sorted.begin(), sorted.end());
            if (sorted[0] == sorted[1] || sorted[1] == sorted[2])
                continue;
            JPH::Vec3 front = JPH::Vec3::sZero();
            if (!piece.fronts.empty())
            {
                if (!Sane(piece.fronts[t]))
                    return Fail("the front of a triangle is not a number");
                front = To(piece.place.turn) * To(piece.fronts[t]).NormalizedOr(JPH::Vec3::sZero());
            }
            const auto twice = seen.emplace(sorted, triangles.size());
            if (!twice.second) // The same one again. Facing the other way it makes both sides stop rays.
            {
                JPH::Vec3& first = fronts[twice.first->second];
                if (first.Dot(front) <= 0)
                    first = JPH::Vec3::sZero();
                continue;
            }
            const std::uint32_t name = piece.materials.empty() ? piece.material : piece.materials[t];
            const auto found = materialPlace.emplace(name, static_cast<std::uint32_t>(materials.size()));
            if (found.second)
                materials.push_back(new Material(name, piece.rounding * unit));
            triangles.push_back(triangle);
            fronts.push_back(front);
            materialOf.push_back(found.first->second);
        }
        FaceTogether(triangles);

        // The back has points of its own. With shared ones Jolt would see three or four triangles at each edge, and no
        // edge as lying in a flat floor.
        const std::uint32_t half = static_cast<std::uint32_t>(points.size());
        points.reserve(2 * points.size());
        for (std::uint32_t p = 0; p < half; ++p)
            points.push_back(JPH::Float3(points[p]));
        JPH::IndexedTriangleList list;
        list.reserve(2 * triangles.size());
        for (const bool back : {false, true})
            for (size_t t = 0; t < triangles.size(); ++t)
            {
                const Triangle& c = triangles[t];
                const std::uint32_t front = fronts[t] == JPH::Vec3::sZero() ? 0 : Pack(fronts[t]);
                list.push_back(back ? JPH::IndexedTriangle(half + c[0], half + c[2], half + c[1], materialOf[t], front)
                                    : JPH::IndexedTriangle(c[0], c[1], c[2], materialOf[t], front));
            }
        JPH::MeshShapeSettings settings(points, list, materials);
        settings.mPerTriangleUserData = !piece.fronts.empty();
        if (settings.mIndexedTriangles.empty())
            return Fail("a mesh of which no triangle has a size");
        if (!Keep(std::move(settings), piece, number))
            return false;
        hasMesh = true;
        roundest = std::max(roundest, piece.rounding * unit);
        return true;
    }

    // Goes from neighbour to neighbour and turns round what faces the other way.
    static void FaceTogether(std::vector<Triangle>& triangles)
    {
        struct Side
        {
            size_t triangle;
            bool forward; // From the lower number to the higher.
        };
        std::map<std::array<std::uint32_t, 2>, std::vector<Side>> sides;
        const auto sideOf = [](const Triangle& t, size_t c)
        { return std::array<std::uint32_t, 2>{std::min(t[c], t[(c + 1) % 3]), std::max(t[c], t[(c + 1) % 3])}; };
        for (size_t t = 0; t < triangles.size(); ++t)
            for (size_t c = 0; c < 3; ++c)
                sides[sideOf(triangles[t], c)].push_back({t, triangles[t][c] < triangles[t][(c + 1) % 3]});

        std::vector<bool> done(triangles.size()), turned(triangles.size());
        std::vector<size_t> next;
        for (size_t first = 0; first < triangles.size(); ++first)
        {
            if (done[first])
                continue;
            done[first] = true;
            next.push_back(first);
            while (!next.empty())
            {
                const size_t now = next.back();
                next.pop_back();
                for (size_t c = 0; c < 3; ++c)
                {
                    const std::vector<Side>& shared = sides[sideOf(triangles[now], c)];
                    if (shared.size() != 2)
                        continue; // An end, or more than two meet there: no side is right for all.
                    const Side& mine = shared[shared[0].triangle == now ? 0 : 1];
                    const Side& other = shared[shared[0].triangle == now ? 1 : 0];
                    if (done[other.triangle])
                        continue;
                    done[other.triangle] = true;
                    // Two that face one way go along their shared side in opposite directions.
                    turned[other.triangle] = turned[now] != (mine.forward == other.forward);
                    next.push_back(other.triangle);
                }
            }
        }
        for (size_t t = 0; t < triangles.size(); ++t)
            if (turned[t])
                std::swap(triangles[t][1], triangles[t][2]);
    }
};
} // namespace

Shape Shape::Make(const std::vector<Piece>& pieces, For use, std::string* wrong, float unit)
{
    jolt::Start();
    if (wrong != nullptr)
        wrong->clear();
    Shape shape;
    Maker maker(unit, use);
    bool good = true;
    for (size_t i = 0; i < pieces.size() && good; ++i)
        good = maker.Add(pieces[i], static_cast<std::uint32_t>(i));
    if (good)
    {
        auto data = std::make_shared<Data>();
        data->shape = maker.Whole();
        data->hasMesh = maker.hasMesh;
        data->rounding = maker.roundest;
        if (data->shape != nullptr && !data->hasMesh)
            maker.Core(data->core, data->inner);
        data->unit = unit;
        if (data->shape != nullptr)
            shape.data = std::move(data);
    }
    if (wrong != nullptr)
        *wrong = maker.wrong;
    return shape;
}
} // namespace bodies
} // namespace septim
