// The one description of what each block holds, in the order of the file. Reading, writing back and the made-up files
// of the tests all go through it, so they cannot differ. models/FORMAT.md says where the facts come from.
//
// F is one of those three. What it offers:
//   f(a, b, ...)               values as they are: numbers, vectors, links
//   f.Flag(x)                  yes or no: a byte, or four in old files
//   f.String(x)                a length and that many characters
//   f.Many(array, n)           n values in one piece
//   f.Rows(array, n, &T::a...) n structs of values, which the file has without gaps
//   f.List(array, n, least, g) n structs described by g, each at least `least` bytes in the file
//   f.Maybe(pointer, g)        a flag, and the struct if it is set
//   f.When(yes, pointer, g)    the struct if yes, without a flag
//   f.Type(x)                  the kind of keys
//   f.Refuse(yes, text)        the file is wrong if yes
#ifndef SEPTIM_MODELS_FIELDS_H
#define SEPTIM_MODELS_FIELDS_H

#include "septim/models/Model.h"

namespace septim::models
{

template <class F> bool Since(const F& f, unsigned a, unsigned b, unsigned c, unsigned d)
{
    return f.version >= Version(a, b, c, d);
}
template <class F> bool UpTo(const F& f, unsigned a, unsigned b, unsigned c, unsigned d)
{
    return f.version <= Version(a, b, c, d);
}

// See LateZero below.
inline bool ZeroIsLater(std::uint32_t version, Kind kind)
{
    return version <= Version(10, 0, 1, 2) &&
           (Holds<WorldObject>(kind) || Holds<TransformShape>(kind) || Holds<SweepShape>(kind) ||
            Holds<ListShape>(kind) || Holds<TreeShape>(kind));
}

// A number of four bytes (or of type N), then so many values.
template <class N = std::uint32_t, class F, class T> void Counted(F& f, Array<T>& array)
{
    N count = static_cast<N>(array.count);
    f(count);
    f.Many(array, count);
}

inline std::uint64_t Sum(const Array<std::uint16_t>& numbers)
{
    std::uint64_t sum = 0;
    for (std::uint16_t n : numbers)
        sum += n;
    return sum;
}

// ---- Parts of blocks ----

template <int N, class F> void KeysOf(F& f, Keys<N>& keys)
{
    std::uint32_t values = N;
    if (keys.type == KeyType::Quadratic)
        values = 3 * N;
    else if (keys.type == KeyType::Tbc)
        values = N + 3;
    keys.stride = 1 + values;
    f.Many(keys.numbers, std::uint64_t{keys.count} * keys.stride);
}

template <class F, int N> void Fields(F& f, Keys<N>& keys)
{
    f(keys.count);
    if (keys.count != 0)
        f.Type(keys.type);
    f.Refuse(keys.type == KeyType::Xyz, "keys of a type that is only for rotations");
    KeysOf(f, keys);
}

template <class F> void Fields(F& f, Transform& t) { f(t.rotation, t.translation, t.scale); }

template <class F> void Fields(F& f, Texture& t)
{
    f(t.source, t.clamp, t.filter, t.uvSet);
    if (UpTo(f, 10, 4, 0, 1))
        f(t.ps2L, t.ps2K);
    if (UpTo(f, 4, 1, 0, 12))
        f(t.raw);
    if (Since(f, 10, 1, 0, 0))
        f.Maybe(t.move, [](F& g, TextureMove& m) { g(m.translation, m.tiling, m.rotation, m.order, m.center); });
}

template <class F> void Fields(F& f, Hinge& h) { f(h.pivotA, h.perpendicularA1, h.perpendicularA2, h.pivotB, h.axisB); }
template <class F> void Fields(F& f, LimitedHinge& h)
{
    f(h.pivotA, h.axisA, h.perpendicularA1, h.perpendicularA2, h.pivotB, h.axisB, h.perpendicularB2);
    f(h.least, h.most, h.friction);
}
template <class F> void Fields(F& f, Ragdoll& r)
{
    f(r.pivotA, r.planeA, r.twistA, r.pivotB, r.planeB, r.twistB);
    f(r.cone, r.planeLeast, r.planeMost, r.twistLeast, r.twistMost, r.friction);
}
template <class F> void Fields(F& f, CollisionFilter& c) { f(c.layer, c.flags, c.group); }

template <class F> void FieldsOf(F& f, Array<SubShape>& parts)
{
    std::uint16_t count = static_cast<std::uint16_t>(parts.count);
    f(count);
    f.List(parts, count, 12,
           [](F& g, SubShape& s)
           {
               Fields(g, s.filter);
               g(s.vertexCount, s.material);
           });
}

// ---- Names, extra data ----

template <class F> void Fields(F& f, Named& b)
{
    f.String(b.name);
    if (UpTo(f, 4, 2, 2, 0))
        f.Many(b.extraData, 1);
    else
        Counted(f, b.extraData);
    f(b.controller);
}
template <class F> void Fields(F& f, ExtraData& b)
{
    if (Since(f, 10, 0, 1, 0))
        f.String(b.name);
    if (UpTo(f, 4, 2, 2, 0))
        f(b.next);
}
template <class F> void Fields(F& f, BinaryExtra& b)
{
    Fields(f, static_cast<ExtraData&>(b));
    Counted(f, b.bytes);
}
template <class F> void Fields(F& f, TextExtra& b)
{
    Fields(f, static_cast<ExtraData&>(b));
    if (UpTo(f, 4, 2, 2, 0))
        f(b.rawSize);
    f.String(b.text);
}
template <class F> void Fields(F& f, NumberExtra& b)
{
    Fields(f, static_cast<ExtraData&>(b));
    f(b.value);
}
template <class F> void Fields(F& f, FlagExtra& b)
{
    Fields(f, static_cast<ExtraData&>(b));
    f(b.value);
}
template <class F> void Fields(F& f, FloatExtra& b)
{
    Fields(f, static_cast<ExtraData&>(b));
    f(b.value);
}
template <class F> void Fields(F& f, FloatsExtra& b)
{
    Fields(f, static_cast<ExtraData&>(b));
    Counted(f, b.values);
}
template <class F> void Fields(F& f, NumbersExtra& b)
{
    Fields(f, static_cast<ExtraData&>(b));
    Counted(f, b.values);
}
template <class F> void Fields(F& f, TextsExtra& b)
{
    Fields(f, static_cast<ExtraData&>(b));
    std::uint32_t count = b.values.count;
    f(count);
    f.List(b.values, count, 4, [](F& g, Text& t) { g.String(t); });
}
template <class F> void Fields(F& f, VectorExtra& b)
{
    Fields(f, static_cast<ExtraData&>(b));
    f(b.value, b.raw);
}
template <class F> void Fields(F& f, ColorExtra& b)
{
    Fields(f, static_cast<ExtraData&>(b));
    f(b.value);
}
template <class F> void Fields(F& f, BoundExtra& b)
{
    Fields(f, static_cast<ExtraData&>(b));
    f(b.center, b.size);
}
template <class F> void Fields(F& f, TextKeys& b)
{
    Fields(f, static_cast<ExtraData&>(b));
    if (UpTo(f, 4, 2, 2, 0))
        f(b.raw);
    std::uint32_t count = b.keys.count;
    f(count);
    f.List(b.keys, count, 8,
           [](F& g, TextKey& k)
           {
               g(k.time);
               g.String(k.text);
           });
}
template <class F> void Fields(F& f, FurnitureExtra& b)
{
    Fields(f, static_cast<ExtraData&>(b));
    using P = FurniturePlace;
    std::uint32_t count = b.places.count;
    f(count);
    f.Rows(b.places, count, &P::offset, &P::heading, &P::reference1, &P::reference2);
}

// ---- What stands in the scene ----

template <class F> void Fields(F& f, Placed& b)
{
    Fields(f, static_cast<Named&>(b));
    f(b.flags, b.translation, b.rotation, b.scale);
    if (UpTo(f, 4, 2, 2, 0))
        f(b.velocity);
    Counted(f, b.properties);
    if (UpTo(f, 4, 2, 2, 0))
        f.Maybe(b.bound, [](F& g, OldBound& o) { g(o.raw, o.center, o.axes, o.size); });
    else
        f(b.collision);
}
template <class F> void Fields(F& f, Node& b)
{
    Fields(f, static_cast<Placed&>(b));
    Counted(f, b.children);
    Counted(f, b.effects);
}
template <class F> void Fields(F& f, BillboardNode& b)
{
    Fields(f, static_cast<Node&>(b));
    if (Since(f, 10, 1, 0, 0))
        f(b.mode);
}
template <class F> void Fields(F& f, SwitchNode& b)
{
    Fields(f, static_cast<Node&>(b));
    if (Since(f, 10, 1, 0, 0))
        f(b.raw1);
    f(b.raw2);
}
template <class F> void Fields(F& f, LodNode& b)
{
    Fields(f, static_cast<SwitchNode&>(b));
    if (Since(f, 4, 0, 0, 2) && UpTo(f, 10, 0, 1, 0))
        f(b.center);
    if (UpTo(f, 10, 0, 1, 0))
    {
        std::uint32_t count = b.ranges.count;
        f(count);
        f.Rows(b.ranges, count, &Range::nearest, &Range::farthest);
    }
    if (Since(f, 10, 1, 0, 0))
        f(b.levels);
}
template <class F> void Fields(F& f, SortNode& b)
{
    Fields(f, static_cast<Node&>(b));
    f(b.mode);
    if (UpTo(f, 10, 2, 0, 0))
        f(b.raw);
}
template <class F> void Fields(F& f, RangeLevels& b)
{
    f(b.center);
    std::uint32_t count = b.ranges.count;
    f(count);
    f.Rows(b.ranges, count, &Range::nearest, &Range::farthest);
}
template <class F> void Fields(F& f, ScreenLevels& b)
{
    f(b.center, b.radius, b.worldCenter, b.worldRadius);
    Counted(f, b.sizes);
}
template <class F> void Fields(F& f, Effect& b)
{
    Fields(f, static_cast<Placed&>(b));
    if (Since(f, 10, 1, 0, 106))
        f.Flag(b.on);
    if (UpTo(f, 4, 0, 0, 2))
        Counted(f, b.oldNodes);
    if (Since(f, 10, 1, 0, 0))
        Counted(f, b.nodes);
}
template <class F> void Fields(F& f, Light& b)
{
    Fields(f, static_cast<Effect&>(b));
    f(b.dimmer, b.ambient, b.diffuse, b.specular);
}
template <class F> void Fields(F& f, PointLight& b)
{
    Fields(f, static_cast<Light&>(b));
    f(b.constant, b.linear, b.quadratic);
}
template <class F> void Fields(F& f, SpotLight& b)
{
    Fields(f, static_cast<PointLight&>(b));
    f(b.cutoff, b.exponent);
}
template <class F> void Fields(F& f, TextureEffect& b)
{
    Fields(f, static_cast<Effect&>(b));
    f(b.projection, b.projectionOffset, b.filter, b.clamp, b.type, b.coordinates, b.texture, b.clip, b.raw1, b.raw2);
    if (UpTo(f, 10, 2, 0, 0))
        f(b.ps2L, b.ps2K);
    if (UpTo(f, 4, 1, 0, 12))
        f(b.raw3);
}
template <class F> void Fields(F& f, Camera& b)
{
    Fields(f, static_cast<Placed&>(b));
    if (Since(f, 10, 1, 0, 0))
        f(b.raw1);
    f(b.left, b.right, b.top, b.bottom, b.nearest, b.farthest);
    if (Since(f, 10, 1, 0, 0))
        f.Flag(b.orthographic);
    f(b.viewLeft, b.viewRight, b.viewTop, b.viewBottom, b.lodAdjust, b.rawLink, b.raw2);
    if (Since(f, 4, 2, 1, 0))
        f(b.raw3);
}

// ---- Geometry ----

template <class F> void Fields(F& f, Shape& b)
{
    Fields(f, static_cast<Placed&>(b));
    f(b.data, b.skin);
    if (Since(f, 10, 0, 1, 0))
    {
        f.Flag(b.hasShader);
        if (b.hasShader)
        {
            f.String(b.shader);
            f(b.shaderRaw);
        }
    }
    if (f.version == Version(10, 4, 0, 1))
        f(b.raw);
}

template <class F> void Fields(F& f, ShapeData& b)
{
    if (Since(f, 10, 2, 0, 0))
        f(b.raw);
    f(b.vertexCount);
    if (Since(f, 10, 1, 0, 0))
        f(b.keepFlags, b.compressFlags);
    f.Flag(b.hasVertices);
    if (b.hasVertices)
        f.Many(b.vertices, b.vertexCount);
    if (Since(f, 10, 0, 1, 0))
        f(b.uvFlags);
    f.Flag(b.hasNormals);
    if (b.hasNormals)
    {
        f.Many(b.normals, b.vertexCount);
        if (Since(f, 10, 1, 0, 0) && (b.uvFlags & 0xF000) != 0)
        {
            f.Many(b.tangents, b.vertexCount);
            f.Many(b.bitangents, b.vertexCount);
        }
    }
    f(b.center, b.radius);
    f.Flag(b.hasColors);
    if (b.hasColors)
        f.Many(b.colors, b.vertexCount);
    if (UpTo(f, 4, 2, 2, 0))
        f(b.uvFlags);
    if (UpTo(f, 4, 0, 0, 2))
        f.Flag(b.hasUvs);
    f.Many(b.uvs, std::uint64_t{b.vertexCount} * (b.uvFlags & 63u));
    if (Since(f, 10, 0, 1, 0))
        f(b.changes);
    if (Since(f, 20, 0, 0, 4))
        f(b.moreData);
}

template <class F> void Fields(F& f, TrianglesData& b)
{
    Fields(f, static_cast<ShapeData&>(b));
    f(b.triangleCount, b.pointCount);
    if (Since(f, 10, 1, 0, 0))
        f.Flag(b.hasTriangles);
    if (UpTo(f, 10, 0, 1, 2) || b.hasTriangles)
        f.Many(b.triangles, b.triangleCount);
    std::uint16_t groups = static_cast<std::uint16_t>(b.groups.count);
    f(groups);
    f.List(b.groups, groups, 2, [](F& g, VertexGroup& v) { Counted<std::uint16_t>(g, v.vertices); });
}
template <class F> void Fields(F& f, StripsData& b)
{
    Fields(f, static_cast<ShapeData&>(b));
    f(b.triangleCount);
    Counted<std::uint16_t>(f, b.lengths);
    if (Since(f, 10, 0, 1, 3))
        f.Flag(b.hasPoints);
    if (UpTo(f, 10, 0, 1, 2) || b.hasPoints)
        f.Many(b.points, Sum(b.lengths));
}
template <class F> void Fields(F& f, LinesData& b)
{
    Fields(f, static_cast<ShapeData&>(b));
    f.Many(b.joined, b.vertexCount);
}

// ---- Skin ----

template <class F> void Fields(F& f, SkinInstance& b)
{
    f(b.data);
    if (Since(f, 10, 1, 0, 106))
        f(b.partition);
    f(b.root);
    Counted(f, b.bones);
}
template <class F> void Fields(F& f, SkinData& b)
{
    Fields(f, b.transform);
    f(b.boneCount);
    if (Since(f, 4, 0, 0, 2) && UpTo(f, 10, 1, 0, 0))
        f(b.partition);
    if (Since(f, 4, 2, 1, 0))
        f(b.hasWeights);
    const bool weights = UpTo(f, 4, 2, 1, 0) || b.hasWeights != 0;
    f.List(b.bones, b.boneCount, 70,
           [weights](F& g, SkinBone& s)
           {
               Fields(g, s.transform);
               g(s.center, s.radius, s.vertexCount);
               if (weights)
                   g.Rows(s.weights, s.vertexCount, &VertexWeight::vertex, &VertexWeight::weight);
           });
}
template <class F> void Fields(F& f, SkinPart& p)
{
    f(p.vertexCount, p.triangleCount, p.boneCount, p.stripCount, p.weightsPerVertex);
    f.Many(p.bones, p.boneCount);
    const bool flags = Since(f, 10, 1, 0, 0);
    const std::uint64_t weights = std::uint64_t{p.vertexCount} * p.weightsPerVertex;
    if (flags)
        f.Flag(p.hasVertexMap);
    if (!flags || p.hasVertexMap)
        f.Many(p.vertexMap, p.vertexCount);
    if (flags)
        f.Flag(p.hasWeights);
    if (!flags || p.hasWeights)
        f.Many(p.weights, weights);
    f.Many(p.stripLengths, p.stripCount);
    if (flags)
        f.Flag(p.hasFaces);
    if (!flags || p.hasFaces)
    {
        if (p.stripCount != 0)
            f.Many(p.points, Sum(p.stripLengths));
        else
            f.Many(p.triangles, p.triangleCount);
    }
    f.Flag(p.hasBoneIndices);
    if (p.hasBoneIndices)
        f.Many(p.boneIndices, weights);
}
template <class F> void Fields(F& f, SkinPartition& b)
{
    std::uint32_t count = b.parts.count;
    f(count);
    f.List(b.parts, count, 11, [](F& g, SkinPart& p) { Fields(g, p); });
}

// ---- Properties ----

template <class F> void Fields(F& f, FlagProperty& b)
{
    Fields(f, static_cast<Named&>(b));
    f(b.flags);
}
template <class F> void OldFlags(F& f, FlagProperty& b)
{
    Fields(f, static_cast<Named&>(b));
    if (UpTo(f, 10, 0, 1, 2))
        f(b.flags);
}
template <class F> void Fields(F& f, AlphaProperty& b)
{
    Fields(f, static_cast<FlagProperty&>(b));
    f(b.threshold);
}
template <class F> void Fields(F& f, FogProperty& b)
{
    Fields(f, static_cast<FlagProperty&>(b));
    f(b.depth, b.color);
}
template <class F> void Fields(F& f, DepthProperty& b)
{
    Fields(f, static_cast<FlagProperty&>(b));
    if (Since(f, 4, 1, 0, 12))
        f(b.test);
}
template <class F> void Fields(F& f, VertexColorProperty& b)
{
    Fields(f, static_cast<FlagProperty&>(b));
    f(b.vertexMode, b.lightingMode);
}
template <class F> void Fields(F& f, MaterialProperty& b)
{
    OldFlags(f, b);
    f(b.ambient, b.diffuse, b.specular, b.emissive, b.glossiness, b.alpha);
}
template <class F> void Fields(F& f, StencilProperty& b)
{
    OldFlags(f, b);
    f(b.on, b.test, b.reference, b.mask, b.onFail, b.onDepthFail, b.onPass, b.faces);
}
template <class F> void Fields(F& f, TexturingProperty& b)
{
    using P = TexturingProperty;
    const auto one = [](F& g, Texture& t) { Fields(g, t); };
    OldFlags(f, b);
    f(b.mode, b.slotCount);
    for (int slot = 0; slot < P::Slots; ++slot)
    {
        if (slot > P::Decal0 && b.slotCount <= static_cast<std::uint32_t>(slot))
            break;
        f.Maybe(b.slots[slot], one);
        if (slot == P::Bump && b.slots[slot])
            f(b.bumpScale, b.bumpOffset, b.bumpMatrix);
    }
    if (Since(f, 10, 0, 1, 0))
    {
        std::uint32_t count = b.shaderTextures.count;
        f(count);
        f.List(b.shaderTextures, count, 1,
               [one](F& g, ShaderTexture& s)
               {
                   g.Maybe(s.texture, one);
                   if (s.texture)
                       g(s.map);
               });
    }
}
template <class F> void Fields(F& f, SourceTexture& b)
{
    Fields(f, static_cast<Named&>(b));
    f(b.external);
    f.Refuse(b.external > 1, "a texture that is neither in this file nor in another");
    if (b.external || Since(f, 10, 1, 0, 0))
        f.String(b.file);
    else
        f(b.raw);
    if (!b.external || Since(f, 10, 1, 0, 0))
        f(b.pixels);
    f(b.layout, b.mipmaps, b.alpha, b.fixed);
    if (Since(f, 10, 1, 0, 106))
        f.Flag(b.direct);
}
template <class F> void Fields(F& f, PixelData& b)
{
    f(b.format);
    if (UpTo(f, 10, 2, 0, 0))
    {
        f(b.masks, b.bitsPerPixel, b.raw1);
        if (Since(f, 10, 1, 0, 0))
            f(b.raw2);
    }
    if (Since(f, 20, 0, 0, 4))
        f(b.bitsPerPixel, b.raw2, b.raw3, b.flags, b.raw4, b.channels);
    f(b.palette, b.mipmapCount, b.bytesPerPixel);
    f.Rows(b.mipmaps, b.mipmapCount, &Mipmap::width, &Mipmap::height, &Mipmap::offset);
    f(b.faceSize);
    const bool kept = b.kind == Kind::NiPersistentSrcTextureRendererData;
    if (kept)
        f(b.raw5);
    if (kept || Since(f, 20, 0, 0, 4))
        f(b.faceCount);
    if (kept)
        f(b.raw6);
    f.Refuse(b.faceCount > 6, "a picture with more than six faces");
    f.Many(b.pixels, std::uint64_t{b.faceSize} * b.faceCount);
}
template <class F> void Fields(F& f, Palette& b) { f(b.raw, b.count, b.colors); }

// ---- Keys and curves ----

template <class F> void Fields(F& f, FloatData& b) { Fields(f, b.keys); }
template <class F> void Fields(F& f, Vec3Data& b) { Fields(f, b.keys); }
template <class F> void Fields(F& f, ColorData& b) { Fields(f, b.keys); }
template <class F> void Fields(F& f, ByteData& b)
{
    f(b.keys.count);
    if (b.keys.count != 0)
        f.Type(b.keys.type);
    f.Refuse(b.keys.count != 0 && b.keys.type != KeyType::Linear && b.keys.type != KeyType::Step,
             "keys of a type that cannot be for yes and no");
    f.Rows(b.keys.keys, b.keys.count, &ByteKey::time, &ByteKey::value);
}
template <class F> void Fields(F& f, UvKeys& b)
{
    for (Keys<1>& keys : b.keys)
        Fields(f, keys);
}
template <class F> void OnlyByteKeys(F& f, Array<ByteKey>& keys)
{
    std::uint32_t count = keys.count;
    f(count);
    f.Rows(keys, count, &ByteKey::time, &ByteKey::value);
}
template <class F> void Fields(F& f, VisibilityKeys& b) { OnlyByteKeys(f, b.keys); }
template <class F> void Fields(F& f, EmitterKeys& b)
{
    Fields(f, b.rate);
    OnlyByteKeys(f, b.on);
}
template <class F> void Fields(F& f, TransformData& b)
{
    f(b.rotationCount);
    if (b.rotationCount != 0)
        f.Type(b.rotationType);
    if (b.rotationType == KeyType::Xyz)
    {
        if (UpTo(f, 10, 1, 0, 0))
            f(b.raw);
        for (Keys<1>& keys : b.angles)
            Fields(f, keys);
    }
    else
    {
        // No tangents for quaternions, whatever the type says.
        Keys<4>& r = b.rotations;
        r.count = b.rotationCount;
        r.type = b.rotationType;
        r.stride = r.type == KeyType::Tbc ? 8 : 5;
        f.Many(r.numbers, std::uint64_t{r.count} * r.stride);
    }
    Fields(f, b.translations);
    Fields(f, b.scales);
}
template <class F> void Fields(F& f, MorphData& b)
{
    f(b.morphCount, b.vertexCount, b.relative);
    const std::uint32_t vertices = b.vertexCount;
    f.List(b.morphs, b.morphCount, 4,
           [vertices](F& g, Morph& m)
           {
               if (Since(g, 10, 1, 0, 106))
                   g.String(m.name);
               if (UpTo(g, 10, 1, 0, 0))
               {
                   g(m.keys.count);
                   g.Type(m.keys.type); // Also if there are none, unlike elsewhere.
                   KeysOf(g, m.keys);
               }
               if (Since(g, 10, 1, 0, 106) && g.userVersion2 < 10)
                   g(m.raw);
               g.Many(m.vectors, vertices);
           });
}
template <class F> void Fields(F& f, SplineData& b)
{
    Counted(f, b.floats);
    Counted(f, b.shorts);
}
template <class F> void Fields(F& f, SplineBasis& b) { f(b.points); }

// ---- Interpolators ----

template <class F> void Fields(F& f, ByteInterpolator& b) { f(b.value, b.data); }
template <class F> void Fields(F& f, FloatInterpolator& b) { f(b.value, b.data); }
template <class F> void Fields(F& f, Vec3Interpolator& b) { f(b.value, b.data); }
template <class F> void Fields(F& f, TransformInterpolator& b)
{
    f(b.translation, b.rotation, b.scale);
    if (f.version == Version(10, 1, 0, 106))
        f(b.raw);
    f(b.data);
}
template <class F> void Fields(F& f, PathInterpolator& b)
{
    f(b.raw1, b.raw2, b.raw3, b.raw4, b.raw5, b.path, b.percent);
}
template <class F> void Fields(F& f, LookAtInterpolator& b)
{
    f(b.raw, b.target);
    f.String(b.targetName);
    f(b.translation, b.rotation, b.scale, b.rawLinks[0], b.rawLinks[1], b.rawLinks[2]);
}
template <class F> void Fields(F& f, SplineInterpolator& b) { f(b.start, b.stop, b.data, b.basis); }
template <class F> void Fields(F& f, PackedSplineFloat& b)
{
    Fields(f, static_cast<SplineInterpolator&>(b));
    f(b.value, b.offset, b.bias, b.factor);
}
template <class F> void Fields(F& f, SplineVec3& b)
{
    Fields(f, static_cast<SplineInterpolator&>(b));
    f(b.raw);
}
template <class F> void Fields(F& f, SplineTransform& b)
{
    Fields(f, static_cast<SplineInterpolator&>(b));
    f(b.translation, b.rotation, b.scale, b.translationOffset, b.rotationOffset, b.scaleOffset);
}
template <class F> void Fields(F& f, PackedSplineTransform& b)
{
    Fields(f, static_cast<SplineTransform&>(b));
    f(b.translationBias, b.translationFactor, b.rotationBias, b.rotationFactor, b.scaleBias, b.scaleFactor);
}
template <class F> void Fields(F& f, BlendInterpolator& b)
{
    if (Since(f, 10, 2, 0, 0))
        return f(b.raw1, b.raw2);
    std::uint16_t count = static_cast<std::uint16_t>(b.olds.count);
    f(count, b.raw1);
    using O = OldBlend;
    f.Rows(b.olds, count, &O::raw1, &O::raw2, &O::raw3, &O::raw4, &O::raw5);
    f(b.rawOld);
}
template <class F> void Fields(F& f, BlendTransform& b)
{
    Fields(f, static_cast<BlendInterpolator&>(b));
    if (UpTo(f, 10, 1, 0, 106))
        f(b.translation, b.rotation, b.scale, b.raw3);
}
template <class F> void Fields(F& f, BlendByte& b)
{
    Fields(f, static_cast<BlendInterpolator&>(b));
    f(b.value);
}
template <class F> void Fields(F& f, BlendFloat& b)
{
    Fields(f, static_cast<BlendInterpolator&>(b));
    f(b.value);
}
template <class F> void Fields(F& f, BlendVec3& b)
{
    Fields(f, static_cast<BlendInterpolator&>(b));
    f(b.value);
}

// ---- Controllers ----

template <class F> void Fields(F& f, Controller& b)
{
    f(b.next, b.flags, b.frequency, b.phase, b.start, b.stop, b.target);
}
template <class F> void Fields(F& f, RawController& b)
{
    Fields(f, static_cast<Controller&>(b));
    f(b.raw);
}
template <class F> void OnlySingle(F& f, SingleController& b)
{
    Fields(f, static_cast<Controller&>(b));
    if (f.version == Version(10, 1, 0, 106))
        f(b.raw106);
    if (Since(f, 10, 1, 0, 106))
        f(b.interpolator);
}
template <class F> void OldData(F& f, SingleController& b)
{
    if (UpTo(f, 10, 1, 0, 0))
        f(b.data);
}
template <class F> void Fields(F& f, SingleController& b)
{
    OnlySingle(f, b);
    OldData(f, b);
}
template <class F> void Fields(F& f, TwoDataController& b)
{
    Fields(f, static_cast<SingleController&>(b));
    f(b.data2);
}
template <class F> void Fields(F& f, ColorController& b)
{
    OnlySingle(f, b);
    if (Since(f, 10, 1, 0, 0))
        f(b.color);
    OldData(f, b);
}
template <class F> void Fields(F& f, FlipController& b)
{
    OnlySingle(f, b);
    f(b.slot);
    if (Since(f, 4, 0, 0, 0) && UpTo(f, 10, 1, 0, 0))
        f(b.raw);
    if (UpTo(f, 10, 1, 0, 0))
        f(b.delta);
    Counted(f, b.textures);
}
template <class F> void Fields(F& f, TextureMoveController& b)
{
    OnlySingle(f, b);
    f(b.shaderMap, b.slot, b.operation);
    OldData(f, b);
}
template <class F> void Fields(F& f, ExtraDataController& b)
{
    OnlySingle(f, b);
    if (Since(f, 10, 2, 0, 0))
        f.String(b.extraData);
    if (UpTo(f, 10, 1, 0, 0))
    {
        std::uint8_t count = static_cast<std::uint8_t>(b.bytes.count);
        f(count, b.raw);
        f.Many(b.bytes, count);
    }
}
template <class F> void Fields(F& f, ParticleController& b)
{
    OnlySingle(f, b);
    f.String(b.modifier);
    OldData(f, b);
}
template <class F> void Fields(F& f, EmitterController& b)
{
    Fields(f, static_cast<ParticleController&>(b));
    if (Since(f, 10, 1, 0, 106))
        f(b.visibility);
}
template <class F> void Fields(F& f, TargetsController& b)
{
    Fields(f, static_cast<Controller&>(b));
    Counted<std::uint16_t>(f, b.targets);
}
template <class F> void Fields(F& f, LookAtController& b)
{
    Fields(f, static_cast<Controller&>(b));
    if (Since(f, 10, 1, 0, 0))
        f(b.raw);
    f(b.lookAt);
}
template <class F> void Fields(F& f, UvController& b)
{
    Fields(f, static_cast<Controller&>(b));
    f(b.raw, b.data);
}
template <class F> void Fields(F& f, PathController& b)
{
    Fields(f, static_cast<Controller&>(b));
    if (Since(f, 10, 1, 0, 0))
        f(b.raw1);
    f(b.raw2, b.raw3, b.raw4, b.raw5, b.path, b.percent);
}
template <class F> void Fields(F& f, MorphController& b)
{
    Fields(f, static_cast<Controller&>(b));
    if (Since(f, 10, 0, 1, 2))
        f(b.extraFlags);
    if (f.version == Version(10, 1, 0, 106))
        f(b.raw);
    f(b.data, b.always);
    if (Since(f, 10, 1, 0, 106))
        Counted(f, b.interpolators);
    if (Since(f, 10, 2, 0, 0) && f.userVersion2 >= 10)
        Counted(f, b.raws);
}
template <class F> void Fields(F& f, BoneLodController& b)
{
    Fields(f, static_cast<Controller&>(b));
    f(b.raw1, b.groupCount, b.raw2);
    f.List(b.groups, b.groupCount, 4, [](F& g, BoneGroup& o) { Counted(g, o.bones); });
    if (Since(f, 4, 2, 2, 0) && f.userVersion == 0)
    {
        std::uint32_t count = b.shapeGroups.count;
        f(count);
        f.List(b.shapeGroups, count, 4,
               [](F& g, ShapeGroup& s)
               {
                   std::uint32_t pairs = s.shapes.count;
                   g(pairs);
                   g.List(s.shapes, pairs, 8, [](F& h, ShapeSkin& p) { h(p.shape, p.skin); });
               });
        Counted(f, b.shapes);
    }
}
template <class F> void Fields(F& f, ControllerManager& b)
{
    Fields(f, static_cast<Controller&>(b));
    f.Flag(b.cumulative);
    Counted(f, b.sequences);
    f(b.palette);
}
template <class F> void Fields(F& f, SequenceTarget& t)
{
    if (UpTo(f, 10, 1, 0, 0))
    {
        f.String(t.node);
        f(t.oldController);
        return;
    }
    f(t.interpolator, t.controller);
    if (f.version == Version(10, 1, 0, 106))
        f(t.blend, t.raw);
    if (f.userVersion >= 10)
        f(t.priority);
    if (Since(f, 10, 2, 0, 0))
        f(t.palette, t.nodeAt, t.propertyAt, t.controllerAt, t.variable1At, t.variable2At);
    else
    {
        f.String(t.node);
        f.String(t.property);
        f.String(t.controllerKind);
        f.String(t.variable1);
        f.String(t.variable2);
    }
}
template <class F> void Fields(F& f, Sequence& b)
{
    const bool old = UpTo(f, 10, 1, 0, 0);
    f.String(b.name);
    if (old)
    {
        f.String(b.textKeysName);
        f(b.textKeys);
    }
    std::uint32_t count = b.targets.count;
    f(count);
    if (!old)
        f(b.raw);
    f.List(b.targets, count, 8, [](F& g, SequenceTarget& t) { Fields(g, t); });
    if (old)
        return;
    f(b.weight, b.textKeys, b.cycle);
    f(b.frequency);
    if (f.version == Version(10, 1, 0, 106))
        f(b.raw1);
    f(b.start);
    if (Since(f, 10, 2, 0, 0) && UpTo(f, 10, 4, 0, 1))
        f(b.raw1);
    f(b.stop);
    if (f.version == Version(10, 1, 0, 106))
        f(b.raw2);
    f(b.manager);
    f.String(b.rootName);
    if (Since(f, 10, 2, 0, 0))
        f(b.palette);
}
template <class F> void Fields(F& f, TextPalette& b)
{
    f.String(b.texts);
    f(b.length);
}
template <class F> void Fields(F& f, ObjectPalette& b)
{
    std::uint32_t count = b.objects.count;
    f(b.raw, count);
    f.List(b.objects, count, 8,
           [](F& g, PaletteEntry& e)
           {
               g.String(e.name);
               g(e.object);
           });
}

// ---- Particles ----

template <class F> void Fields(F& f, ParticleSystem& b)
{
    Fields(f, static_cast<Shape&>(b));
    if (Since(f, 10, 1, 0, 0))
    {
        f.Flag(b.worldSpace);
        Counted(f, b.modifiers);
    }
}
template <class F> void Fields(F& f, ParticlesData& b)
{
    Fields(f, static_cast<ShapeData&>(b));
    if (UpTo(f, 4, 0, 0, 2))
        f(b.particleCount);
    if (UpTo(f, 10, 0, 1, 0))
        f(b.particleRadius);
    if (Since(f, 10, 1, 0, 0))
        f.Flag(b.hasRadii);
    if (b.hasRadii)
        f.Many(b.radii, b.vertexCount);
    f(b.activeCount);
    f.Flag(b.hasSizes);
    if (b.hasSizes)
        f.Many(b.sizes, b.vertexCount);
    if (Since(f, 10, 0, 1, 0))
        f.Flag(b.hasRotations);
    if (b.hasRotations)
        f.Many(b.rotations, b.vertexCount);
    if (Since(f, 20, 0, 0, 4))
        f.Flag(b.hasAngles);
    if (b.hasAngles)
        f.Many(b.angles, b.vertexCount);
    if (Since(f, 20, 0, 0, 4))
        f.Flag(b.hasAxes);
    if (b.hasAxes)
        f.Many(b.axes, b.vertexCount);
    if (UpTo(f, 4, 2, 2, 0))
        f.Flag(b.hasRotations2);
    if (b.hasRotations2)
        f.Many(b.rotations2, b.vertexCount);
}
template <class F> void Fields(F& f, ParticleSystemData& b)
{
    Fields(f, static_cast<ParticlesData&>(b));
    const bool old = UpTo(f, 10, 4, 0, 1);
    f.List(b.particles, b.vertexCount, old ? 40 : 28,
           [old](F& g, Particle& p)
           {
               g(p.raw1);
               if (old)
                   g(p.raw2[3], p.raw2[4], p.raw2[5]);
               g(p.raw2[0], p.raw2[1], p.raw2[2], p.raw3);
           });
    if (Since(f, 20, 0, 0, 4))
        f.Flag(b.hasRaw);
    if (b.hasRaw)
        f.Many(b.raws, b.vertexCount);
    f(b.raw1, b.raw2);
}
template <class F> void Fields(F& f, MeshParticleData& b)
{
    Fields(f, static_cast<ParticleSystemData&>(b));
    if (Since(f, 10, 2, 0, 0))
    {
        f(b.raw3, b.raw4);
        Counted(f, b.raws2);
    }
    f(b.meshes);
}
template <class F> void Fields(F& f, Modifier& b)
{
    f.String(b.name);
    f(b.order, b.system);
    f.Flag(b.active);
}
template <class F> void Fields(F& f, AgeDeathModifier& b)
{
    Fields(f, static_cast<Modifier&>(b));
    f.Flag(b.spawnOnDeath);
    f(b.spawn);
}
template <class F> void Fields(F& f, BombModifier& b)
{
    Fields(f, static_cast<Modifier&>(b));
    f(b.object, b.axis, b.decay, b.speed, b.decayType, b.symmetry);
}
template <class F> void Fields(F& f, BoundModifier& b)
{
    Fields(f, static_cast<Modifier&>(b));
    f(b.skip);
}
template <class F> void Fields(F& f, ColorModifier& b)
{
    Fields(f, static_cast<Modifier&>(b));
    f(b.colors);
}
template <class F> void Fields(F& f, ColliderModifier& b)
{
    Fields(f, static_cast<Modifier&>(b));
    f(b.first);
}
template <class F> void Fields(F& f, LinksModifier& b)
{
    Fields(f, static_cast<Modifier&>(b));
    Counted(f, b.links);
}
template <class F> void Fields(F& f, FloatModifier& b)
{
    Fields(f, static_cast<Modifier&>(b));
    f(b.value);
}
template <class F> void Fields(F& f, DragModifier& b)
{
    Fields(f, static_cast<Modifier&>(b));
    f(b.object, b.axis, b.percentage, b.range, b.falloff);
}
template <class F> void Fields(F& f, GravityModifier& b)
{
    Fields(f, static_cast<Modifier&>(b));
    f(b.object, b.axis, b.decay, b.strength, b.type, b.turbulence, b.turbulenceScale);
}
template <class F> void Fields(F& f, GrowFadeModifier& b)
{
    Fields(f, static_cast<Modifier&>(b));
    f(b.grow, b.growGeneration, b.fade, b.fadeGeneration);
}
template <class F> void Fields(F& f, RotationModifier& b)
{
    Fields(f, static_cast<Modifier&>(b));
    f(b.speed);
    if (Since(f, 20, 0, 0, 4))
    {
        f(b.speedSpread, b.angle, b.angleSpread);
        f.Flag(b.randomSign);
    }
    f.Flag(b.randomAxis);
    f(b.axis);
}
template <class F> void Fields(F& f, SpawnModifier& b)
{
    Fields(f, static_cast<Modifier&>(b));
    f(b.generations, b.percentage, b.least, b.most, b.speedChaos, b.directionChaos, b.life, b.lifeSpread);
    if (f.version == Version(10, 4, 0, 1))
        f(b.raw);
}
template <class F> void Fields(F& f, FieldModifier& b)
{
    Fields(f, static_cast<Modifier&>(b));
    f(b.object, b.magnitude, b.attenuation);
    f.Flag(b.hasLimit);
    f(b.limit);
}
template <class F> void Fields(F& f, AirField& b)
{
    Fields(f, static_cast<FieldModifier&>(b));
    f(b.direction, b.raw1, b.raw2, b.raw3, b.raw4);
}
template <class F> void Fields(F& f, DragField& b)
{
    Fields(f, static_cast<FieldModifier&>(b));
    f.Flag(b.useDirection);
    f(b.direction);
}
template <class F> void Fields(F& f, DirectionField& b)
{
    Fields(f, static_cast<FieldModifier&>(b));
    f(b.direction);
}
template <class F> void Fields(F& f, RadialField& b)
{
    Fields(f, static_cast<FieldModifier&>(b));
    f(b.type);
}
template <class F> void Fields(F& f, TurbulenceField& b)
{
    Fields(f, static_cast<FieldModifier&>(b));
    f(b.frequency);
}

template <class F> void Fields(F& f, Emitter& b)
{
    Fields(f, static_cast<Modifier&>(b));
    f(b.speed, b.speedSpread, b.declination, b.declinationSpread, b.planarAngle, b.planarAngleSpread, b.color,
      b.radius);
    if (Since(f, 10, 4, 0, 1))
        f(b.radiusSpread);
    f(b.life, b.lifeSpread);
}
template <class F> void Fields(F& f, VolumeEmitter& b)
{
    Fields(f, static_cast<Emitter&>(b));
    if (Since(f, 10, 1, 0, 0))
        f(b.object);
}
template <class F> void Fields(F& f, BoxEmitter& b)
{
    Fields(f, static_cast<VolumeEmitter&>(b));
    f(b.width, b.height, b.depth);
}
template <class F> void Fields(F& f, CylinderEmitter& b)
{
    Fields(f, static_cast<VolumeEmitter&>(b));
    f(b.volumeRadius, b.height);
}
template <class F> void Fields(F& f, SphereEmitter& b)
{
    Fields(f, static_cast<VolumeEmitter&>(b));
    f(b.volumeRadius);
}
template <class F> void Fields(F& f, MeshEmitter& b)
{
    Fields(f, static_cast<Emitter&>(b));
    Counted(f, b.meshes);
    f(b.velocityFrom, b.emitFrom, b.axis);
}
template <class F> void Fields(F& f, Collider& b)
{
    f(b.bounce);
    f.Flag(b.spawn);
    f.Flag(b.die);
    f(b.spawnModifier, b.manager, b.next, b.object);
}
template <class F> void Fields(F& f, PlaneCollider& b)
{
    Fields(f, static_cast<Collider&>(b));
    f(b.width, b.height, b.x, b.y);
}
template <class F> void Fields(F& f, SphereCollider& b)
{
    Fields(f, static_cast<Collider&>(b));
    f(b.radius);
}

// ---- Collision ----

template <class F> void Fields(F& f, CollisionObject& b) { f(b.target, b.flags, b.body); }
template <class F> void Fields(F& f, BlendCollision& b)
{
    Fields(f, static_cast<CollisionObject&>(b));
    f(b.raw1, b.raw2);
    if (f.userVersion2 < 9)
        f(b.raw3, b.raw4);
}

// In the oldest files the zero that blocks begin with stands after the shapes, for the kinds that begin with those.
template <class F> void LateZero(F& f)
{
    if (UpTo(f, 10, 0, 1, 2))
    {
        std::uint32_t zero = 0;
        f(zero);
        f.Refuse(zero != 0, "a shape without a zero after it");
    }
}
template <class F> void Fields(F& f, WorldObject& b)
{
    f(b.shape);
    LateZero(f);
    Fields(f, b.filter);
}
template <class F> void Fields(F& f, Phantom& b)
{
    Fields(f, static_cast<WorldObject&>(b));
    f(b.raw, b.transform);
}
template <class F> void Fields(F& f, BoxPhantom& b)
{
    Fields(f, static_cast<WorldObject&>(b));
    f(b.raw);
}
template <class F> void Fields(F& f, RigidBody& b)
{
    Fields(f, static_cast<WorldObject&>(b));
    const bool old = UpTo(f, 10, 0, 1, 2);
    f(b.raw1, b.response, b.raw2, b.contactDelay, b.raw3);
    if (!old)
    {
        Fields(f, b.filter2);
        f(b.raw4);
    }
    f(b.translation, b.rotation, b.velocity, b.spin, b.inertia, b.center);
    f(b.mass, b.linearDamping, b.angularDamping, b.friction, b.restitution);
    if (!old)
        f(b.maxSpeed, b.maxSpin, b.penetration);
    f(b.motion, b.deactivator, b.solverDeactivation, b.quality, b.raw5[0], b.raw5[1]);
    if (!old)
        f(b.raw5[2]);
    Counted(f, b.constraints);
    f(b.raw6);
}
template <class F> void Fields(F& f, RoundShape& b) { f(b.material, b.radius); }
template <class F> void Fields(F& f, BoxShape& b)
{
    Fields(f, static_cast<RoundShape&>(b));
    f(b.raw, b.size, b.least);
}
template <class F> void Fields(F& f, CapsuleShape& b)
{
    Fields(f, static_cast<RoundShape&>(b));
    f(b.raw, b.first, b.firstRadius, b.second, b.secondRadius);
}
template <class F> void Fields(F& f, HullShape& b)
{
    Fields(f, static_cast<RoundShape&>(b));
    f(b.raw);
    Counted(f, b.points);
    Counted(f, b.planes);
}
template <class F> void Fields(F& f, MultiBallShape& b)
{
    Fields(f, static_cast<RoundShape&>(b));
    f(b.raw);
    Counted(f, b.balls);
}
template <class F> void Fields(F& f, TransformShape& b)
{
    f(b.shape);
    LateZero(f);
    f(b.material, b.radius, b.raw, b.transform);
}
template <class F> void Fields(F& f, SweepShape& b)
{
    f(b.shape);
    LateZero(f);
    f(b.material, b.radius, b.raw, b.raws);
}
template <class F> void Fields(F& f, ListShape& b)
{
    Counted(f, b.shapes);
    LateZero(f);
    f(b.material, b.raw);
    Counted(f, b.raws);
}
template <class F> void Fields(F& f, HullListShape& b)
{
    Counted(f, b.shapes);
    f(b.material, b.raw1, b.raw2, b.raw3);
}
template <class F> void Fields(F& f, TreeShape& b)
{
    f(b.shape);
    LateZero(f);
    if (Since(f, 10, 0, 1, 2))
        f(b.material);
    f(b.raw1);
    if (f.version != Version(10, 0, 1, 2))
        f(b.raw2);
    f(b.codeSize);
    if (Since(f, 10, 1, 0, 0))
        f(b.origin, b.scale);
    f.Many(b.code, b.codeSize);
}
template <class F> void Fields(F& f, StripsShape& b)
{
    f(b.material, b.raw1, b.raw2);
    if (Since(f, 10, 1, 0, 0))
        f(b.scale, b.raw3);
    Counted(f, b.strips);
    std::uint32_t count = b.filters.count;
    f(count);
    using C = CollisionFilter;
    f.Rows(b.filters, count, &C::layer, &C::flags, &C::group);
}
template <class F> void Fields(F& f, PackedShape& b)
{
    FieldsOf(f, b.parts);
    f(b.raw1, b.raw2, b.raw3, b.scale, b.raw4, b.raw5, b.scale2, b.raw6, b.data);
}
template <class F> void Fields(F& f, PackedShapeData& b)
{
    using T = PackedTriangle;
    std::uint32_t count = b.triangles.count;
    f(count);
    f.Rows(b.triangles, count, &T::triangle, &T::welding, &T::normal);
    Counted(f, b.vertices);
}
template <class F> void Fields(F& f, MeshShape& b)
{
    f(b.raw1);
    Counted(f, b.raws);
    f(b.raw2);
    if (UpTo(f, 10, 0, 1, 0))
        Counted(f, b.strips);
}
template <class F> void Fields(F& f, Constraint& b)
{
    Counted(f, b.bodies);
    f(b.priority);
}
template <class F> void Fields(F& f, HingeConstraint& b)
{
    Fields(f, static_cast<Constraint&>(b));
    Fields(f, b.hinge);
}
template <class F> void Fields(F& f, LimitedHingeConstraint& b)
{
    Fields(f, static_cast<Constraint&>(b));
    Fields(f, b.hinge);
}
template <class F> void Fields(F& f, RagdollConstraint& b)
{
    Fields(f, static_cast<Constraint&>(b));
    Fields(f, b.ragdoll);
}
template <class F> void Fields(F& f, MalleableConstraint& b)
{
    Fields(f, static_cast<Constraint&>(b));
    f(b.type, b.raw1, b.bodyA, b.bodyB, b.raw2);
    f.When(b.type == 1, b.hinge, [](F& g, Hinge& h) { Fields(g, h); });
    f.When(b.type == 2, b.limitedHinge, [](F& g, LimitedHinge& h) { Fields(g, h); });
    f.When(b.type == 7, b.ragdoll, [](F& g, Ragdoll& r) { Fields(g, r); });
    f(b.tau, b.damping);
}
template <class F> void Fields(F& f, SliderConstraint& b)
{
    Fields(f, static_cast<Constraint&>(b));
    f(b.pivotA, b.axesA, b.pivotB, b.slidingB, b.planeB, b.least, b.most, b.friction);
}
template <class F> void Fields(F& f, SpringConstraint& b)
{
    Fields(f, static_cast<Constraint&>(b));
    f(b.pivotA, b.pivotB, b.length);
}
template <class F> void Fields(F& f, BallConstraint& b)
{
    Fields(f, static_cast<Constraint&>(b));
    f(b.raw1, b.raw2, b.raw3, b.raw4);
}
template <class F> void Fields(F& f, BallChain& b)
{
    Counted(f, b.raws);
    f(b.raw1, b.raw2);
    Counted(f, b.links);
    Counted(f, b.links2);
    f(b.raw3);
}
template <class F> void Fields(F& f, BreakableConstraint& b)
{
    Fields(f, static_cast<Constraint&>(b));
    f(b.raw1, b.raw2);
}
template <class F> void Fields(F& f, LiquidAction& b) { f(b.raw1, b.raw2); }
template <class F> void Fields(F& f, HingedAction& b) { f(b.raw); }

} // namespace septim::models

#endif
