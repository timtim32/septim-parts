#include "septim/models/Solids.h"

#include "Tree.h"

#include <cmath>

namespace septim::models
{
namespace
{
constexpr std::uint8_t NEVER_MOVES = 7; // RigidBody::motion.
// Points and corners of one model. A short file can name the same triangles over and over; those of the game stay far
// under it.
constexpr std::size_t MOST_NUMBERS = std::size_t{1} << 23;

// Without a scale: those are in the numbers themselves.
struct Stand
{
    Mat3 turn{{1, 0, 0, 0, 1, 0, 0, 0, 1}};
    Vec3 move;
};
Vec3 At(const Stand& a, const Vec3& p) { return Turned(a.turn, p) + a.move; }
Stand Under(const Stand& a, const Stand& b) { return {Times(a.turn, b.turn), At(a, b.move)}; }

Vec3 Three(const Vec4& a) { return {a.x, a.y, a.z}; }

// A quaternion of any length. Four zeros turn nothing.
Mat3 TurnOf(const Vec4& q)
{
    const float squared = q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w;
    const float s = squared > 0 ? 2 / squared : 0;
    const float xx = q.x * q.x * s, yy = q.y * q.y * s, zz = q.z * q.z * s, xy = q.x * q.y * s, xz = q.x * q.z * s,
                yz = q.y * q.z * s, wx = q.w * q.x * s, wy = q.w * q.y * s, wz = q.w * q.z * s;
    return {{1 - yy - zz, xy - wz, xz + wy, xy + wz, 1 - xx - zz, yz - wx, xz - wy, yz + wx, 1 - xx - yy}};
}

// The file has it column by column, with the move last. The last number of each column means nothing.
Stand StandOf(const Mat4& a, float unit)
{
    const float* m = a.m;
    return {{{m[0], m[4], m[8], m[1], m[5], m[9], m[2], m[6], m[10]}}, Vec3{m[12], m[13], m[14]} * unit};
}

// Takes one shape apart, with all that hangs in it.
class Pieces
{
public:
    Pieces(const Model& m, SolidBody& to, float units, float s, std::size_t& room)
        : model(m), body(to), left(room), unit(units), size(s)
    {
    }

    void Put(LinkTo<CollisionShape> whole, const Stand& stand)
    {
        steps.push_back({whole, stand, 0});
        while (!steps.empty())
        {
            const Step step = steps.back();
            steps.pop_back();
            if (const CollisionShape* shape = model.Get(step.shape))
                One(*shape, step);
            else
                ++body.leftOut;
        }
    }

private:
    struct Step
    {
        LinkTo<CollisionShape> shape;
        Stand stand;
        std::uint32_t material;
    };

    template <class List> void Each(const List& shapes, const Step& step, std::uint32_t material)
    {
        for (std::size_t i = shapes.size(); i-- > 0;)
            steps.push_back({shapes[i], step.stand, material});
    }

    SolidPiece& Add(SolidPiece::Kind kind, const Step& step, std::uint32_t material)
    {
        SolidPiece& piece = body.pieces.emplace_back();
        piece.kind = kind;
        piece.material = material;
        piece.turn = step.stand.turn;
        piece.move = step.stand.move;
        return piece;
    }

    void One(const CollisionShape& shape, const Step& step)
    {
        using Kind = SolidPiece::Kind;
        const std::uint32_t material = shape.material != 0 ? shape.material : step.material;
        if (const auto* list = As<ListShape>(&shape))
            Each(list->shapes, step, material);
        else if (const auto* hulls = As<HullListShape>(&shape))
            Each(hulls->shapes, step, material);
        else if (const auto* tree = As<TreeShape>(&shape))
            steps.push_back({tree->shape, step.stand, material});
        else if (const auto* sweep = As<SweepShape>(&shape))
            steps.push_back({sweep->shape, step.stand, material});
        else if (const auto* moved = As<TransformShape>(&shape))
            steps.push_back({moved->shape, Under(step.stand, StandOf(moved->transform, unit)), material});
        else if (const auto* box = As<BoxShape>(&shape))
        {
            SolidPiece& piece = Add(Kind::Box, step, material);
            piece.half = box->size * unit;
            piece.rounding = box->radius * unit;
        }
        else if (const auto* capsule = As<CapsuleShape>(&shape))
        {
            SolidPiece& piece = Add(Kind::Capsule, step, material);
            piece.ends[0] = capsule->first * unit;
            piece.ends[1] = capsule->second * unit;
            piece.radius = capsule->radius * unit;
        }
        else if (const auto* balls = As<MultiBallShape>(&shape))
            for (const Vec4& ball : balls->balls)
            {
                SolidPiece& piece = Add(Kind::Sphere, step, material);
                piece.move = At(step.stand, Three(ball) * unit);
                piece.radius = ball.w * unit;
            }
        else if (const auto* hull = As<HullShape>(&shape))
        {
            if (!Room(hull->points.size()))
                return;
            SolidPiece& piece = Add(Kind::Hull, {step.shape, {}, 0}, material);
            piece.rounding = hull->radius * unit;
            piece.points.reserve(hull->points.size());
            for (const Vec4& point : hull->points)
                piece.points.push_back(At(step.stand, Three(point) * unit));
        }
        else if (const auto* strips = As<StripsShape>(&shape))
            // These alone are in the units of the model. Their scale is 1, and 0 in two files where it cannot count.
            Strips(strips->strips, strips->raw1, step, material);
        else if (const auto* mesh = As<MeshShape>(&shape))
            Strips(mesh->strips, 0, step, material);
        else if (const auto* packed = As<PackedShape>(&shape))
            Packed(*packed, step, material);
        else if (const auto* ball = As<RoundShape>(&shape); ball && shape.kind == models::Kind::bhkSphereShape)
            Add(Kind::Sphere, step, material).radius = ball->radius * unit;
        else
            ++body.leftOut;
    }

    // False when there is no room for so many more.
    bool Room(std::size_t numbers)
    {
        if (numbers > left)
        {
            ++body.leftOut;
            return false;
        }
        left -= numbers;
        return true;
    }

    // False when a corner does not exist.
    static bool Triangles(SolidPiece& piece, std::size_t first, std::uint32_t a, std::uint32_t b, std::uint32_t c)
    {
        const std::size_t count = piece.points.size() - first;
        if (a >= count || b >= count || c >= count)
            return false;
        for (const std::uint32_t corner : {a, b, c})
            piece.corners.push_back(static_cast<std::uint32_t>(first + corner));
        return true;
    }
    void Drop(SolidPiece& piece)
    {
        if (!piece.corners.empty())
            return;
        body.pieces.pop_back();
        ++body.leftOut;
    }

    void Strips(const Array<LinkTo<StripsData>>& all, float rounding, const Step& step, std::uint32_t material)
    {
        SolidPiece& piece = Add(SolidPiece::Kind::Mesh, {step.shape, {}, 0}, material);
        piece.rounding = rounding * unit;
        for (const LinkTo<StripsData> link : all)
        {
            const StripsData* data = model.Get(link);
            if (!data)
            {
                ++body.leftOut;
                continue;
            }
            if (!Room(data->vertices.size() + 3 * data->points.size()))
                continue;
            const std::size_t first = piece.points.size();
            for (const Vec3& p : data->vertices)
                piece.points.push_back(At(step.stand, p * size));
            for (const Triangle& t : TrianglesOf(data->lengths, data->points))
            {
                if (!Triangles(piece, first, t.a, t.b, t.c))
                {
                    ++body.leftOut;
                    continue;
                }
                const Vec3 &a = piece.points[first + t.a], &b = piece.points[first + t.b],
                           &c = piece.points[first + t.c];
                piece.fronts.push_back(OneLong(Cross(b - a, c - a)));
            }
        }
        Drop(piece);
    }

    void Packed(const PackedShape& shape, const Step& step, std::uint32_t material)
    {
        const PackedShapeData* data = model.Get(shape.data);
        if (!data)
        {
            ++body.leftOut;
            return;
        }
        if (!Room(data->vertices.size() + 3 * data->triangles.size()))
            return;
        SolidPiece& piece = Add(SolidPiece::Kind::Mesh, {step.shape, {}, 0}, material);
        piece.rounding = shape.raw4 * unit;
        for (const Vec3& p : data->vertices)
            piece.points.push_back(At(step.stand, p * unit));
        // The parts have the corners one after the other.
        std::vector<std::uint32_t> ofPoint(data->vertices.size(), material);
        std::size_t from = 0;
        for (const SubShape& part : data->parts)
            for (std::uint32_t i = 0; i < part.vertexCount && from < ofPoint.size(); ++i)
                ofPoint[from++] = part.material;
        for (const PackedTriangle& t : data->triangles)
        {
            if (!Triangles(piece, 0, t.triangle.a, t.triangle.b, t.triangle.c))
            {
                ++body.leftOut;
                continue;
            }
            piece.materials.push_back(ofPoint[t.triangle.a]);
            piece.fronts.push_back(Turned(step.stand.turn, t.normal));
        }
        Drop(piece);
    }

    const Model& model;
    SolidBody& body;
    std::size_t& left;      // Of MOST_NUMBERS.
    const float unit, size; // Units of this body in one of the physics, and in one of the model.
    std::vector<Step> steps;
};

void TakeRigid(const RigidBody& from, const Stand& stand, float unit, SolidBody& to)
{
    to.weight = from.mass;
    to.motion = from.motion == NEVER_MOVES ? SolidBody::Motion::Still
                : from.mass > 0            ? SolidBody::Motion::Loose
                                           : SolidBody::Motion::Driven;
    to.middle = At(stand, Three(from.center) * unit);
    Mat3 inertia; // The file has rows of four.
    for (int i = 0; i < 9; ++i)
        inertia.m[i] = from.inertia[i / 3 * 4 + i % 3] * unit * unit;
    const Mat3& t = stand.turn;
    const Mat3 back{{t.m[0], t.m[3], t.m[6], t.m[1], t.m[4], t.m[7], t.m[2], t.m[5], t.m[8]}};
    to.inertia = Times(Times(t, inertia), back);
    to.damping = from.linearDamping;
    to.spinDamping = from.angularDamping;
    to.topSpeed = from.maxSpeed * PHYSICS_UNIT;
    to.topSpin = from.maxSpin;
    to.friction = from.friction;
    to.bounce = from.restitution;
}
} // namespace

std::vector<SolidBody> SolidsOf(const Model& model, float size)
{
    std::vector<SolidBody> all;
    std::size_t room = MOST_NUMBERS;
    struct None
    {
    };
    WalkTree<None>(model,
                   [&](const Placed& placed, const Transform& place, None&)
                   {
                       const CollisionObject* object = model.Get(placed.collision);
                       const WorldObject* block = object ? model.Get(object->body) : nullptr;
                       if (!block)
                           return true;
                       SolidBody body;
                       body.on = &placed;
                       body.block = block;
                       body.layer = block->filter.layer;
                       body.place = place;
                       body.place.translation = place.translation * size;
                       body.place.scale = 1;
                       const float scale = place.scale * size, unit = scale * PHYSICS_UNIT;
                       Stand stand;
                       const RigidBody* rigid = As<RigidBody>(block);
                       // Only the kind with a T uses the place it has; in the other it is left over from something
                       // else.
                       if (rigid && rigid->kind == Kind::bhkRigidBodyT)
                           stand = {TurnOf(rigid->rotation), Three(rigid->translation) * unit};
                       if (rigid)
                           TakeRigid(*rigid, stand, unit, body);
                       else
                           body.zone = true;
                       Pieces(model, body, unit, scale, room).Put(block->shape, stand);
                       if (!body.pieces.empty())
                           all.push_back(std::move(body));
                       return true;
                   });
    return all;
}
} // namespace septim::models
