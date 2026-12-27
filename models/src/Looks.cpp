#include "septim/models/Looks.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace septim::models
{
namespace
{
constexpr std::uint16_t HIDDEN = 1;
constexpr std::uint32_t HAS_EDITOR_MARKER = 1 << 5; // Of the number BSX.
constexpr Text TANGENTS = "Tangent space (binormal & tangent vectors)";

Vec3 operator+(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 operator*(const Vec3& a, float s) { return {a.x * s, a.y * s, a.z * s}; }
float Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 Cross(const Vec3& a, const Vec3& b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
// Nothing stays nothing.
Vec3 OneLong(const Vec3& a)
{
    const float squared = Dot(a, a);
    return squared > 0 ? a * (1 / std::sqrt(squared)) : Vec3();
}

Vec3 Turned(const Mat3& a, const Vec3& p)
{
    return {a.m[0] * p.x + a.m[1] * p.y + a.m[2] * p.z, a.m[3] * p.x + a.m[4] * p.y + a.m[5] * p.z,
            a.m[6] * p.x + a.m[7] * p.y + a.m[8] * p.z};
}

Transform Unmoved()
{
    Transform t;
    t.rotation.m[0] = t.rotation.m[4] = t.rotation.m[8] = 1;
    return t;
}

// b hangs under a.
Transform Under(const Transform& a, const Placed& b)
{
    Transform t;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k)
                t.rotation.m[3 * i + j] += a.rotation.m[3 * i + k] * b.rotation.m[3 * k + j];
    t.translation = a.translation + Turned(a.rotation, b.translation) * a.scale;
    t.scale = a.scale * b.scale;
    return t;
}

template <class T> void Take(const Model& model, Link link, const T*& to)
{
    if (const T* there = model.Get<T>(link))
        to = there;
}

void TakeLooks(const Model& model, const Placed& from, Look& look)
{
    for (const LinkTo<Property> link : from.properties)
    {
        if (const auto* pictures = model.Get<TexturingProperty>(link))
        {
            look.pictures = pictures;
            const Texture* const first = pictures->slots[TexturingProperty::Base];
            look.picture = first ? model.Get(first->source) : nullptr;
        }
        Take(model, link, look.material);
        Take(model, link, look.alpha);
        Take(model, link, look.stencil);
        Take(model, link, look.colours);
        Take(model, link, look.depth);
        Take(model, link, look.fog);
    }
}

// Calls f(placed, where it stands, its look) for everything in the tree, from the top down. When f gives false, what
// hangs under it is left out. A model never holds a ring, but it can be a chain as long as the file: so no recursion.
template <class F> void Walk(const Model& model, F f)
{
    struct Step
    {
        const Placed* placed;
        Transform above;
        Look look;
    };
    std::vector<Step> steps;
    for (std::size_t i = model.roots.size(); i-- > 0;)
        if (const Placed* root = model.Get<Placed>(model.roots[i]))
            steps.push_back({root, Unmoved(), {}});
    while (!steps.empty())
    {
        Step step = steps.back();
        steps.pop_back();
        const Transform place = Under(step.above, *step.placed);
        TakeLooks(model, *step.placed, step.look);
        if (!f(*step.placed, place, step.look))
            continue;
        if (const Node* node = As<Node>(step.placed))
            for (std::size_t i = node->children.size(); i-- > 0;)
                if (const Placed* child = model.Get(node->children[i]))
                    steps.push_back({child, place, step.look});
    }
}

bool HasEditorMarker(const Model& model)
{
    for (const Link root : model.roots)
        if (const Named* named = model.Get<Named>(root))
            for (const LinkTo<ExtraData> link : named->extraData)
                if (const auto* number = model.Get<NumberExtra>(link); number && number->name == "BSX")
                    return (number->value & HAS_EDITOR_MARKER) != 0;
    return false;
}

std::size_t PointsOf(const ShapeData& data)
{
    if (const auto* strips = As<StripsData>(&data))
        return strips->points.size();
    const auto* list = As<TrianglesData>(&data);
    return list ? list->triangles.size() : 0;
}

// Adds what each triangle says to its three corners, by its size.
bool WorkOut(const ShapeData& data, Directions& ways)
{
    const std::size_t count = data.vertices.size();
    if (count == 0 || data.normals.size() != count || data.uvs.size() < count)
        return false;
    ways.right.assign(count, {});
    ways.down.assign(count, {});
    std::vector<Triangle> made;
    Array<Triangle> all;
    if (const auto* strips = As<StripsData>(&data))
    {
        made = TrianglesOf(strips->lengths, strips->points);
        all = {made.data(), static_cast<std::uint32_t>(made.size())};
    }
    else if (const auto* list = As<TrianglesData>(&data))
        all = list->triangles;
    for (const Triangle& t : all)
    {
        if (std::max({t.a, t.b, t.c}) >= count)
            return false;
        const Vec3 one = data.vertices[t.b] - data.vertices[t.a], two = data.vertices[t.c] - data.vertices[t.a];
        const Vec2 a = data.uvs[t.a], b = data.uvs[t.b], c = data.uvs[t.c];
        const float u1 = b.x - a.x, v1 = b.y - a.y, u2 = c.x - a.x, v2 = c.y - a.y;
        // Without the size of the picture on the triangle only its sign counts: a picture can lie on it mirrored.
        const float sign = u1 * v2 - u2 * v1 < 0 ? -1.0f : 1.0f;
        const Vec3 right = (one * v2 - two * v1) * sign, down = (two * u1 - one * u2) * sign;
        const float size = std::sqrt(Dot(Cross(one, two), Cross(one, two)));
        for (const std::uint16_t corner : {t.a, t.b, t.c})
        {
            ways.right[corner] = ways.right[corner] + OneLong(right) * size;
            ways.down[corner] = ways.down[corner] + OneLong(down) * size;
        }
    }
    for (std::size_t i = 0; i < count; ++i)
    {
        // Flat on the surface. A corner of no triangle, or with a picture that has no size there, gets any two.
        const Vec3 out = OneLong(data.normals[i]);
        ways.right[i] = OneLong(ways.right[i] - out * Dot(out, ways.right[i]));
        ways.down[i] = OneLong(ways.down[i] - out * Dot(out, ways.down[i]));
        if (Dot(ways.right[i], ways.right[i]) == 0)
            ways.right[i] = Dot(ways.down[i], ways.down[i]) == 0
                                ? OneLong(Cross(std::fabs(out.z) < 0.9f ? Vec3{0, 0, 1} : Vec3{1, 0, 0}, out))
                                : Cross(ways.down[i], out);
        if (Dot(ways.down[i], ways.down[i]) == 0)
            ways.down[i] = Cross(out, ways.right[i]);
    }
    return true;
}
} // namespace

Mixing MixingOf(const AlphaProperty* alpha)
{
    Mixing mixing;
    if (!alpha)
        return mixing;
    const std::uint32_t flags = alpha->flags;
    const auto factor = [](std::uint32_t number)
    {
        return number > static_cast<std::uint32_t>(MixFactor::NewAlphaUpToFull) ? MixFactor::Zero
                                                                                : static_cast<MixFactor>(number);
    };
    mixing.mixes = (flags & 1) != 0;
    mixing.forNew = factor(flags >> 1 & 15);
    mixing.forThere = factor(flags >> 5 & 15);
    mixing.cutsOut = (flags >> 9 & 1) != 0;
    mixing.stays = static_cast<AlphaTest>(flags >> 10 & 7);
    mixing.keepsOrder = (flags >> 13 & 1) != 0;
    mixing.threshold = alpha->threshold;
    return mixing;
}

std::vector<PlacedShape> ShapesOf(const Model& model, const ShapesWanted& wanted)
{
    const bool leaveMarker = !wanted.forEditor && HasEditorMarker(model);
    std::vector<PlacedShape> shapes;
    Walk(model,
         [&](const Placed& placed, const Transform& place, const Look& look)
         {
             if ((!wanted.hidden && (placed.flags & HIDDEN) != 0) || (leaveMarker && placed.name == "EditorMarker") ||
                 (!wanted.collision && placed.kind == Kind::RootCollisionNode))
                 return false;
             if (const Shape* shape = As<Shape>(&placed))
                 if (const ShapeData* data = model.Get(shape->data); data && PointsOf(*data) > 0)
                     shapes.push_back({shape, data, place, look});
             return true;
         });
    return shapes;
}

const Placed* FindPlaced(const Model& model, Text name, Transform& place)
{
    const Placed* found = nullptr;
    Walk(model,
         [&](const Placed& placed, const Transform& there, const Look&)
         {
             if (!found && placed.name == name)
             {
                 found = &placed;
                 place = there;
             }
             return !found;
         });
    return found;
}

bool WaysOf(const Model& model, const PlacedShape& shape, Directions& ways)
{
    const std::size_t count = shape.data->vertices.size(), bytes = count * sizeof(Vec3);
    for (const LinkTo<ExtraData> link : shape.shape->extraData)
    {
        const auto* extra = model.Get<BinaryExtra>(link);
        if (!extra || extra->name != TANGENTS || extra->bytes.size() != 2 * bytes || count == 0)
            continue;
        ways.right.resize(count);
        ways.down.resize(count);
        std::memcpy(ways.down.data(), extra->bytes.data, bytes);
        std::memcpy(ways.right.data(), extra->bytes.data + bytes, bytes);
        ways.fromFile = true;
        return true;
    }
    ways.fromFile = false;
    return WorkOut(*shape.data, ways);
}

Corners CornersOf(const ShapeData& data)
{
    static_assert(sizeof(Triangle) == 3 * sizeof(std::uint16_t), "a list of them is a list of numbers");
    Corners corners;
    if (const auto* strips = As<StripsData>(&data))
    {
        corners.strip = strips->lengths.size() == 1;
        if (corners.strip)
        {
            corners.numbers = strips->points.data;
            corners.count = std::min<std::size_t>(strips->lengths[0], strips->points.size());
            return corners;
        }
        corners.own = TrianglesOf(strips->lengths, strips->points);
        corners.numbers = reinterpret_cast<const std::uint16_t*>(corners.own.data());
        corners.count = 3 * corners.own.size();
    }
    else if (const auto* list = As<TrianglesData>(&data))
    {
        corners.numbers = reinterpret_cast<const std::uint16_t*>(list->triangles.data);
        corners.count = 3 * list->triangles.size();
    }
    return corners;
}

std::string BesideOf(Text picture, Text ending)
{
    std::string name(picture);
    if (name.empty())
        return name;
    const std::size_t dot = name.rfind('.'), folder = name.find_last_of("\\/");
    const bool hasDot = dot != std::string::npos && (folder == std::string::npos || dot > folder);
    name.insert(hasDot ? dot : name.size(), ending.data(), ending.size());
    return name;
}

} // namespace septim::models
