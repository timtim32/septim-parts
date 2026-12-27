// What the blocks of a model file hold, as plain data. A struct is named for what it is; Kinds.h says which kinds of
// the file it stands for. Values whose meaning is not known are called raw, and are kept as they are in the file.
#ifndef SEPTIM_MODELS_BLOCKS_H
#define SEPTIM_MODELS_BLOCKS_H

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace septim::models
{
// Small structs on one line, so that this file can be read as a table.
// clang-format off

enum class Kind : std::uint16_t;

using Text = std::string_view; // As in the file: not always UTF-8, and it can hold a zero.

struct Vec2 { float x = 0, y = 0; };
struct Vec3 { float x = 0, y = 0, z = 0; };
struct Vec4 { float x = 0, y = 0, z = 0, w = 0; };
struct Quat { float w = 1, x = 0, y = 0, z = 0; }; // The real part first, as in the file.
struct Color3 { float r = 0, g = 0, b = 0; };
struct Color4 { float r = 0, g = 0, b = 0, a = 0; };
struct Mat3 { float m[9] = {}; };  // Row by row, to be multiplied with a column.
struct Mat4 { float m[16] = {}; }; // The same.
struct Triangle { std::uint16_t a = 0, b = 0, c = 0; };

// A run of values, aligned and in one piece. The model owns them.
template <class T> struct Array
{
    const T* data = nullptr;
    std::uint32_t count = 0;

    const T* begin() const { return data; }
    const T* end() const { return data + count; }
    std::size_t size() const { return count; }
    bool empty() const { return count == 0; }
    const T& operator[](std::size_t i) const { return data[i]; }
};

// The number of another block in the same file, or -1. After reading it is never out of range.
struct Link { std::int32_t block = -1; };

// The same, with what belongs there. A file can be wrong about it, so ask Model::Get for the block.
template <class T> struct LinkTo : Link {};

struct Block
{
    Kind kind{};
    std::uint32_t from = 0, size = 0; // Where it stands in the file, in bytes. The blocks follow each other without a gap.
};

struct ByteData;
struct Collider;
struct CollisionObject;
struct CollisionShape;
struct ColorData;
struct Constraint;
struct Controller;
struct ControllerManager;
struct Effect;
struct ExtraData;
struct FloatData;
struct Interpolator;
struct MorphData;
struct Modifier;
struct Node;
struct ObjectPalette;
struct PackedShapeData;
struct Palette;
struct ParticleSystem;
struct PixelData;
struct Placed;
struct Property;
struct RigidBody;
struct Sequence;
struct Shape;
struct ShapeData;
struct SkinData;
struct SkinInstance;
struct SkinPartition;
struct SourceTexture;
struct SplineBasis;
struct SplineData;
struct StripsData;
struct TextKeys;
struct TextPalette;
struct TransformData;
struct UvKeys;
struct Vec3Data;
struct WorldObject;

// A kind that this part does not know, see README.md. The bytes are those of the file.
struct UnknownBlock : Block
{
    Text kindName;
    Array<std::uint8_t> bytes;
};

// ---- Names, extra data ----

struct Named : Block
{
    Text name;
    Array<LinkTo<ExtraData>> extraData; // All of them, also where the file has a chain.
    LinkTo<ExtraData> chain;            // The first of that chain, in files before 10.0.1.0.
    LinkTo<Controller> controller; // The first one; the others follow through Controller::next.
};

struct ExtraData : Block
{
    Text name;
    LinkTo<ExtraData> next; // Only in files before 10.0.1.0.
};
struct BinaryExtra : ExtraData { Array<std::uint8_t> bytes; };
struct TextExtra : ExtraData { std::uint32_t rawSize = 0; Text text; };
struct NumberExtra : ExtraData { std::uint32_t value = 0; };
struct FlagExtra : ExtraData { std::uint8_t value = 0; };
struct FloatExtra : ExtraData { float value = 0; };
struct FloatsExtra : ExtraData { Array<float> values; };
struct NumbersExtra : ExtraData { Array<std::uint32_t> values; };
struct TextsExtra : ExtraData { Array<Text> values; };
struct VectorExtra : ExtraData { Vec3 value; float raw = 0; };
struct ColorExtra : ExtraData { Color4 value; };
struct BoundExtra : ExtraData { Vec3 center, size; };
struct TextKey { float time = 0; Text text; };
struct TextKeys : ExtraData { std::uint32_t raw = 0; Array<TextKey> keys; };
struct FurniturePlace { Vec3 offset; std::uint16_t heading = 0; std::uint8_t reference1 = 0, reference2 = 0; };
struct FurnitureExtra : ExtraData { Array<FurniturePlace> places; };

// ---- What stands in the scene ----

struct OldBound { std::uint32_t raw = 0; Vec3 center; Mat3 axes; Vec3 size; };

struct Placed : Named
{
    std::uint16_t flags = 0;
    Vec3 translation;
    Mat3 rotation;
    float scale = 1;
    Vec3 velocity;                   // Only in files up to 4.2.2.0, like the bound.
    const OldBound* bound = nullptr; // Null if there is none.
    Array<LinkTo<Property>> properties;
    LinkTo<CollisionObject> collision;
};

struct Node : Placed { Array<LinkTo<Placed>> children; Array<LinkTo<Effect>> effects; };
struct BillboardNode : Node { std::uint16_t mode = 0; };
struct SwitchNode : Node { std::uint16_t raw1 = 0; std::int32_t raw2 = 0; };
struct Range { float nearest = 0, farthest = 0; };
struct LodNode : SwitchNode { Vec3 center; Array<Range> ranges; Link levels; }; // RangeLevels or ScreenLevels.
struct SortNode : Node { std::uint32_t mode = 0; std::int32_t raw = 0; };
struct RangeLevels : Block { Vec3 center; Array<Range> ranges; };
struct ScreenLevels : Block
{
    Vec3 center;
    float radius = 0;
    Vec3 worldCenter;
    float worldRadius = 0;
    Array<float> sizes;
};

struct Effect : Placed
{
    std::uint8_t on = 0;
    Array<LinkTo<Node>> nodes;     // What it works on.
};
struct Light : Effect { float dimmer = 0; Color3 ambient, diffuse, specular; };
struct PointLight : Light { float constant = 0, linear = 0, quadratic = 0; };
struct SpotLight : PointLight { float cutoff = 0, exponent = 0; };
struct TextureEffect : Effect
{
    Mat3 projection;
    Vec3 projectionOffset;
    std::uint32_t filter = 0, clamp = 0, type = 0, coordinates = 0;
    LinkTo<SourceTexture> texture;
    std::uint8_t clip = 0;
    Vec3 raw1;
    float raw2 = 0;
    std::int16_t ps2L = 0, ps2K = 0;
};

struct Camera : Placed
{
    std::uint16_t raw1 = 0;
    float left = 0, right = 0, top = 0, bottom = 0, nearest = 0, farthest = 0;
    std::uint8_t orthographic = 0;
    float viewLeft = 0, viewRight = 0, viewTop = 0, viewBottom = 0, lodAdjust = 0;
    Link rawLink;
    std::uint32_t raw2 = 0, raw3 = 0;
};

// ---- Geometry ----

struct Shape : Placed // Triangles, strips, lines or particles: the kind of the data says which.
{
    LinkTo<ShapeData> data;
    LinkTo<SkinInstance> skin;
    std::uint8_t hasShader = 0;
    Text shader;
    std::int32_t shaderRaw = 0;
    std::int32_t raw = 0; // Only in 10.4.0.1.
};

// An array that is not in the file is empty. "has" is the byte of the file that says so.
struct ShapeData : Block
{
    std::int32_t raw = 0;
    std::uint16_t vertexCount = 0;
    std::uint8_t keepFlags = 0, compressFlags = 0;
    std::uint8_t hasVertices = 0, hasNormals = 0, hasColors = 0;
    Array<Vec3> vertices, normals;
    std::uint16_t uvFlags = 0; // The number of sets in the lowest six bits, tangents in the highest four.
    Array<Vec3> tangents, bitangents;
    Vec3 center;
    float radius = 0;
    Array<Color4> colors;
    Array<Vec2> uvs; // All sets after each other, of vertexCount each.
    std::uint16_t changes = 0; // 0x4000 never, 0x8000 often, 0 now and then.
    Link moreData;

    std::uint32_t UvSets() const { return vertexCount ? static_cast<std::uint32_t>(uvs.size() / vertexCount) : 0; }
};

struct VertexGroup { Array<std::uint16_t> vertices; };

struct TrianglesData : ShapeData
{
    std::uint16_t triangleCount = 0;
    std::uint32_t pointCount = 0;
    std::uint8_t hasTriangles = 0;
    Array<Triangle> triangles;
    Array<VertexGroup> groups; // Vertices with the same place.
};

struct StripsData : ShapeData
{
    std::uint16_t triangleCount = 0;
    std::uint8_t hasPoints = 0;
    Array<std::uint16_t> lengths; // Points in each strip.
    Array<std::uint16_t> points;  // Of all strips, after each other.
};

struct LinesData : ShapeData { Array<std::uint8_t> joined; }; // Per vertex: is there a line to the next one.

// ---- Skin ----

struct SkinInstance : Block
{
    LinkTo<SkinData> data;
    LinkTo<SkinPartition> partition; // In files before 10.1.0.106 taken from the data.
    LinkTo<Node> root;
    Array<LinkTo<Node>> bones;
};

struct Transform { Mat3 rotation; Vec3 translation; float scale = 1; };
struct VertexWeight { std::uint16_t vertex = 0; float weight = 0; };
struct SkinBone
{
    Transform transform;
    Vec3 center;
    float radius = 0;
    std::uint16_t vertexCount = 0;
    Array<VertexWeight> weights;
};
struct SkinData : Block
{
    Transform transform;
    std::uint32_t boneCount = 0;
    LinkTo<SkinPartition> partition;
    std::uint8_t hasWeights = 0;
    Array<SkinBone> bones;
};

struct SkinPart
{
    std::uint16_t vertexCount = 0, triangleCount = 0, boneCount = 0, stripCount = 0, weightsPerVertex = 0;
    std::uint8_t hasVertexMap = 0, hasWeights = 0, hasFaces = 0, hasBoneIndices = 0;
    Array<std::uint16_t> bones;     // Which bones of the skin this part uses.
    Array<std::uint16_t> vertexMap; // Which vertex of the shape each vertex is.
    Array<float> weights;           // weightsPerVertex for each vertex.
    Array<std::uint16_t> stripLengths, points;
    Array<Triangle> triangles; // Only if there are no strips.
    Array<std::uint8_t> boneIndices; // As many as the weights; places in bones.
};
struct SkinPartition : Block { Array<SkinPart> parts; };

// ---- Properties ----

struct Property : Named {};
struct FlagProperty : Property { std::uint16_t flags = 0; };
struct AlphaProperty : FlagProperty { std::uint8_t threshold = 0; };
struct FogProperty : FlagProperty { float depth = 0; Color3 color; };
struct DepthProperty : FlagProperty { std::uint32_t test = 0; };
struct VertexColorProperty : FlagProperty { std::uint32_t vertexMode = 0, lightingMode = 0; };
struct MaterialProperty : FlagProperty // The flags only in files up to 10.0.1.2.
{
    Color3 ambient, diffuse, specular, emissive;
    float glossiness = 0, alpha = 1;
};
struct StencilProperty : FlagProperty // The flags only in files up to 10.0.1.2.
{
    std::uint8_t on = 0;
    std::uint32_t test = 0, reference = 0, mask = 0, onFail = 0, onDepthFail = 0, onPass = 0;
    std::uint32_t faces = 0; // Which side of a triangle is drawn: 3 is both.
};

struct TextureMove { Vec2 translation, tiling; float rotation = 0; std::uint32_t order = 0; Vec2 center; };
struct Texture
{
    LinkTo<SourceTexture> source;
    std::uint32_t clamp = 0, filter = 0, uvSet = 0;
    std::int16_t ps2L = 0, ps2K = 0;
    const TextureMove* move = nullptr; // Null if the texture is used as it is.
};
struct ShaderTexture { const Texture* texture = nullptr; std::uint32_t map = 0; };

struct TexturingProperty : FlagProperty // The flags only in files up to 10.0.1.2.
{
    enum Slot { Base, Dark, Detail, Gloss, Glow, Bump, Decal0, Decal1, Decal2, Decal3, Slots };

    std::uint32_t mode = 0, slotCount = 0;
    const Texture* slots[Slots] = {}; // Null if not used.
    float bumpScale = 0, bumpOffset = 0;
    float bumpMatrix[4] = {};
    Array<ShaderTexture> shaderTextures;
};

struct SourceTexture : Named
{
    std::uint8_t external = 0; // 1: the picture is the file with this name. 0: it is in this file.
    Text file;
    LinkTo<PixelData> pixels;
    std::uint8_t raw = 0;
    std::uint32_t layout = 0, mipmaps = 0, alpha = 0;
    std::uint8_t fixed = 0, direct = 1; // The second only from 10.1.0.106.
};

struct Mipmap { std::uint32_t width = 0, height = 0, offset = 0; };
struct PixelData : Block // The pictures as in the file; how the pixels are built follows from the raw values.
{
    std::uint32_t format = 0;
    std::uint32_t masks[4] = {};
    std::uint8_t bitsPerPixel = 0;
    std::uint8_t raw1[11] = {};
    std::uint32_t raw2 = 0, raw3 = 0, raw4 = 0;
    std::uint8_t flags = 0;
    std::uint8_t channels[52] = {};
    LinkTo<Palette> palette;
    std::uint32_t mipmapCount = 0, bytesPerPixel = 0;
    Array<Mipmap> mipmaps;
    std::uint32_t faceSize = 0, faceCount = 1, raw5 = 0, raw6 = 0;
    Array<std::uint8_t> pixels; // Of all faces.
};
struct Palette : Block { std::uint8_t raw = 0; std::uint32_t count = 0; std::uint8_t colors[1024] = {}; };

// ---- Keys ----

enum class KeyType : std::uint32_t
{
    None = 0, // There are no keys.
    Linear = 1,
    Quadratic = 2, // With a tangent forward and backward.
    Tbc = 3,       // With tension, bias and continuity.
    Xyz = 4,       // Only for rotations: three lists of angles.
    Step = 5,
};

// Keys of N numbers each, as in the file: time, value and what the type adds, all as floats.
template <int N> struct Keys
{
    KeyType type = KeyType::None;
    std::uint32_t count = 0, stride = 0;
    Array<float> numbers;

    float Time(std::size_t i) const { return numbers[i * stride]; }
    const float* Value(std::size_t i) const { return &numbers[i * stride + 1]; }
    // Quadratic: N numbers forward, then N backward. Tbc: tension, bias, continuity.
    const float* More(std::size_t i) const { return &numbers[i * stride + 1 + N]; }
};

struct ByteKey { float time = 0; std::uint8_t value = 0; };
struct ByteKeys { KeyType type = KeyType::None; std::uint32_t count = 0; Array<ByteKey> keys; };

struct FloatData : Block { Keys<1> keys; };
struct Vec3Data : Block { Keys<3> keys; };
struct ColorData : Block { Keys<4> keys; };
struct ByteData : Block { ByteKeys keys; };
struct UvKeys : Block { Keys<1> keys[4]; };
struct VisibilityKeys : Block { Array<ByteKey> keys; };
struct EmitterKeys : Block { Keys<1> rate; Array<ByteKey> on; };
struct TransformData : Block
{
    std::uint32_t rotationCount = 0;
    KeyType rotationType = KeyType::None;
    // Quaternions, the real part first. Never with tangents. Empty for Xyz. A key more than half a turn from the one
    // before it has its sign turned round, which is the same turn, so that the way between them is the short one.
    Keys<4> rotations;
    float raw = 0;
    Keys<1> angles[3]; // Only for Xyz.
    Keys<3> translations;
    Keys<1> scales;
};

struct Morph { Text name; Keys<1> keys; std::uint32_t raw = 0; Array<Vec3> vectors; };
struct MorphData : Block
{
    std::uint32_t morphCount = 0, vertexCount = 0;
    std::uint8_t relative = 0;
    Array<Morph> morphs;
};

struct SplineData : Block { Array<float> floats; Array<std::int16_t> shorts; };
struct SplineBasis : Block { std::uint32_t points = 0; };

// ---- Interpolators: where a value comes from ----

struct Interpolator : Block {};
struct ByteInterpolator : Interpolator { std::uint8_t value = 0; LinkTo<ByteData> data; };
struct FloatInterpolator : Interpolator { float value = 0; LinkTo<FloatData> data; };
struct Vec3Interpolator : Interpolator { Vec3 value; LinkTo<Vec3Data> data; };
// A value that the file leaves open is the lowest float there is, -3.4028235e38.
struct TransformInterpolator : Interpolator
{
    Vec3 translation;
    Quat rotation;
    float scale = 1;
    std::uint8_t raw[3] = {};
    LinkTo<TransformData> data;
};
struct PathInterpolator : Interpolator
{
    std::uint16_t raw1 = 0;
    std::uint32_t raw2 = 0;
    float raw3 = 0, raw4 = 0;
    std::uint16_t raw5 = 0;
    LinkTo<Vec3Data> path;
    LinkTo<FloatData> percent;
};
struct LookAtInterpolator : Interpolator
{
    std::uint16_t raw = 0;
    LinkTo<Placed> target;
    Text targetName;
    Vec3 translation;
    Quat rotation;
    float scale = 1;
    Link rawLinks[3];
};

struct SplineInterpolator : Interpolator
{
    float start = 0, stop = 0;
    LinkTo<SplineData> data;
    LinkTo<SplineBasis> basis;
};
struct PackedSplineFloat : SplineInterpolator
{
    float value = 0;
    std::uint32_t offset = 0;
    float bias = 0, factor = 0;
};
struct SplineVec3 : SplineInterpolator { float raw[6] = {}; };
// An offset of 0xffff, or 0xffffffff, says that there is no curve and the value itself counts. See FORMAT.md.
struct SplineTransform : SplineInterpolator
{
    Vec3 translation;
    Quat rotation;
    float scale = 1;
    std::uint32_t translationOffset = 0, rotationOffset = 0, scaleOffset = 0;
};
// Points of 16 bits: value = bias + factor * point / 32767.
struct PackedSplineTransform : SplineTransform
{
    float translationBias = 0, translationFactor = 0, rotationBias = 0, rotationFactor = 0, scaleBias = 0,
          scaleFactor = 0;
};

struct OldBlend { std::int32_t raw1 = 0; float raw2 = 0, raw3 = 0; std::uint8_t raw4 = 0; float raw5 = 0; };
struct BlendInterpolator : Interpolator
{
    std::uint16_t raw1 = 0;
    std::uint32_t raw2 = 0;
    Array<OldBlend> olds; // These two only in files before 10.2.0.0.
    std::uint8_t rawOld[24] = {};
};
struct BlendByte : BlendInterpolator { std::uint8_t value = 0; };
struct BlendFloat : BlendInterpolator { float value = 0; };
struct BlendVec3 : BlendInterpolator { Vec3 value; };
struct BlendTransform : BlendInterpolator // The values only in files before 10.2.0.0.
{
    Vec3 translation;
    Quat rotation;
    float scale = 1;
    std::uint8_t raw3[3] = {};
};

// ---- Controllers: what is moved ----

struct Controller : Block
{
    LinkTo<Controller> next;
    std::uint16_t flags = 0;
    float frequency = 1, phase = 0, start = 0, stop = 0;
    Link target; // What it belongs to: nearly any kind.
};
struct RawController : Controller { std::uint32_t raw = 0; };
// Files before 10.2.0.0 name the keys, later ones an interpolator.
// The raw only in 10.1.0.106.
struct SingleController : Controller
{
    std::uint8_t raw106 = 0;
    LinkTo<Interpolator> interpolator;
    Link data;
};
struct ColorController : SingleController { std::uint16_t color = 0; };
struct FlipController : SingleController
{
    std::uint32_t slot = 0, raw = 0;
    float delta = 0;
    Array<LinkTo<SourceTexture>> textures;
};
struct TextureMoveController : SingleController { std::uint8_t shaderMap = 0; std::uint32_t slot = 0, operation = 0; };
struct ExtraDataController : SingleController { Text extraData; std::uint8_t raw[7] = {}; Array<std::uint8_t> bytes; };
struct ParticleController : SingleController { Text modifier; };
struct EmitterController : ParticleController { LinkTo<Interpolator> visibility; };
struct TargetsController : Controller { Array<LinkTo<Placed>> targets; };
struct LookAtController : Controller { std::uint16_t raw = 0; LinkTo<Placed> lookAt; };
struct UvController : Controller { std::uint16_t raw = 0; LinkTo<UvKeys> data; };
struct PathController : Controller
{
    std::uint16_t raw1 = 0;
    std::uint32_t raw2 = 0;
    float raw3 = 0, raw4 = 0;
    std::uint16_t raw5 = 0;
    LinkTo<Vec3Data> path;
    LinkTo<FloatData> percent;
};
struct MorphController : Controller
{
    std::uint16_t extraFlags = 0;
    std::uint8_t raw = 0;
    LinkTo<MorphData> data;
    std::uint8_t always = 0;
    Array<LinkTo<Interpolator>> interpolators;
    Array<std::uint32_t> raws;
};
struct BoneGroup { Array<LinkTo<Node>> bones; };
struct ShapeSkin { LinkTo<Shape> shape; LinkTo<SkinInstance> skin; };
struct ShapeGroup { Array<ShapeSkin> shapes; };
struct BoneLodController : Controller
{
    std::uint32_t raw1 = 0, groupCount = 0, raw2 = 0;
    Array<BoneGroup> groups;
    Array<ShapeGroup> shapeGroups;
    Array<LinkTo<Shape>> shapes;
};

struct ControllerManager : Controller
{
    std::uint8_t cumulative = 0;
    Array<LinkTo<Sequence>> sequences;
    LinkTo<ObjectPalette> palette;
};

// What one interpolator of a sequence drives. The five texts are found for you, whether the file holds them here or in
// a palette; a text that is not there is empty.
struct SequenceTarget
{
    LinkTo<Interpolator> interpolator;
    LinkTo<Controller> controller;
    LinkTo<Interpolator> blend;
    std::uint16_t raw = 0;
    std::uint8_t priority = 0;
    LinkTo<TextPalette> palette;
    std::uint32_t nodeAt = 0, propertyAt = 0, controllerAt = 0, variable1At = 0, variable2At = 0;
    Text node, property, controllerKind, variable1, variable2;
    LinkTo<Controller> oldController; // Up to 10.1.0.0, with the name of what is driven in node.
};
struct Sequence : Block
{
    Text name;
    Text textKeysName; // Up to 10.1.0.0.
    std::uint32_t raw = 0;
    Array<SequenceTarget> targets;
    float weight = 1;
    LinkTo<TextKeys> textKeys;
    std::uint32_t cycle = 0; // 0 again and again, 1 to and fro, 2 once.
    float frequency = 1, raw1 = 0, start = 0, stop = 0;
    std::uint8_t raw2 = 0;
    LinkTo<ControllerManager> manager;
    Text rootName;
    LinkTo<TextPalette> palette;
};
struct TextPalette : Block { Text texts; std::uint32_t length = 0; }; // Texts with a zero after each.
struct PaletteEntry { Text name; LinkTo<Placed> object; };
struct ObjectPalette : Block { std::uint32_t raw = 0; Array<PaletteEntry> objects; };

// ---- Particles ----

struct ParticleSystem : Shape { std::uint8_t worldSpace = 0; Array<LinkTo<Modifier>> modifiers; };
struct Particle { Vec3 raw1; float raw2[6] = {}; std::uint32_t raw3 = 0; };
struct ParticlesData : ShapeData
{
    float particleRadius = 0;
    std::uint16_t activeCount = 0;
    std::uint8_t hasRadii = 0, hasSizes = 0, hasRotations = 0, hasAngles = 0, hasAxes = 0, hasRotations2 = 0;
    Array<float> radii, sizes;
    Array<Quat> rotations, rotations2;
    Array<float> angles;
    Array<Vec3> axes;
};
struct ParticleSystemData : ParticlesData
{
    Array<Particle> particles;
    std::uint8_t hasRaw = 0;
    Array<float> raws;
    std::uint16_t raw1 = 0, raw2 = 0;
};
struct MeshParticleData : ParticleSystemData
{
    std::uint32_t raw3 = 0;
    std::uint8_t raw4 = 0;
    Array<std::uint32_t> raws2;
    LinkTo<Node> meshes;
};

struct Modifier : Block { Text name; std::uint32_t order = 0; LinkTo<ParticleSystem> system; std::uint8_t active = 0; };
struct AgeDeathModifier : Modifier { std::uint8_t spawnOnDeath = 0; LinkTo<Modifier> spawn; };
struct BombModifier : Modifier
{
    LinkTo<Placed> object;
    Vec3 axis;
    float decay = 0, speed = 0;
    std::uint32_t decayType = 0, symmetry = 0;
};
struct BoundModifier : Modifier { std::uint16_t skip = 0; };
struct ColorModifier : Modifier { LinkTo<ColorData> colors; };
struct ColliderModifier : Modifier { LinkTo<Collider> first; };
struct LinksModifier : Modifier { Array<LinkTo<Placed>> links; };
struct FloatModifier : Modifier { float value = 0; };
struct DragModifier : Modifier { LinkTo<Placed> object; Vec3 axis; float percentage = 0, range = 0, falloff = 0; };
struct GravityModifier : Modifier
{
    LinkTo<Placed> object;
    Vec3 axis;
    float decay = 0, strength = 0;
    std::uint32_t type = 0;
    float turbulence = 0, turbulenceScale = 0;
};
struct GrowFadeModifier : Modifier
{
    float grow = 0;
    std::uint16_t growGeneration = 0;
    float fade = 0;
    std::uint16_t fadeGeneration = 0;
};
struct RotationModifier : Modifier
{
    float speed = 0, speedSpread = 0, angle = 0, angleSpread = 0;
    std::uint8_t randomSign = 0, randomAxis = 0;
    Vec3 axis;
};
struct SpawnModifier : Modifier
{
    std::uint16_t generations = 0;
    float percentage = 0;
    std::uint16_t least = 0, most = 0;
    float speedChaos = 0, directionChaos = 0, life = 0, lifeSpread = 0;
    std::int32_t raw = 0;
};
struct FieldModifier : Modifier
{
    LinkTo<Placed> object;
    float magnitude = 0, attenuation = 0;
    std::uint8_t hasLimit = 0;
    float limit = 0;
};
struct AirField : FieldModifier
{
    Vec3 direction;
    float raw1 = 0, raw2 = 0;
    std::uint8_t raw3[3] = {};
    float raw4 = 0;
};
struct DragField : FieldModifier { std::uint8_t useDirection = 0; Vec3 direction; };
struct DirectionField : FieldModifier { Vec3 direction; };
struct RadialField : FieldModifier { std::int32_t type = 0; };
struct TurbulenceField : FieldModifier { float frequency = 0; };

struct Emitter : Modifier
{
    float speed = 0, speedSpread = 0, declination = 0, declinationSpread = 0, planarAngle = 0, planarAngleSpread = 0;
    Color4 color;
    float radius = 0, radiusSpread = 0, life = 0, lifeSpread = 0;
};
struct VolumeEmitter : Emitter { LinkTo<Placed> object; };
struct BoxEmitter : VolumeEmitter { float width = 0, height = 0, depth = 0; };
struct CylinderEmitter : VolumeEmitter { float volumeRadius = 0, height = 0; };
struct SphereEmitter : VolumeEmitter { float volumeRadius = 0; };
struct MeshEmitter : Emitter { Array<LinkTo<Placed>> meshes; std::uint32_t velocityFrom = 0, emitFrom = 0; Vec3 axis; };

struct Collider : Block
{
    float bounce = 0;
    std::uint8_t spawn = 0, die = 0;
    LinkTo<Modifier> spawnModifier, manager;
    LinkTo<Collider> next;
    LinkTo<Placed> object;
};
struct PlaneCollider : Collider { float width = 0, height = 0; Vec3 x, y; };
struct SphereCollider : Collider { float radius = 0; };

// ---- Collision. Lengths are in the units of the physics, a seventh of those of the model. ----

struct CollisionObject : Block { LinkTo<Placed> target; std::uint16_t flags = 0; LinkTo<WorldObject> body; };
struct BlendCollision : CollisionObject { float raw1 = 0, raw2 = 0, raw3 = 0, raw4 = 0; };

struct CollisionFilter { std::uint8_t layer = 0, flags = 0; std::uint16_t group = 0; };
struct WorldObject : Block { LinkTo<CollisionShape> shape; CollisionFilter filter; };
struct Phantom : WorldObject { float raw[7] = {}; Mat4 transform; };
struct BoxPhantom : WorldObject { std::int32_t raw[15] = {}; };
struct RigidBody : WorldObject
{
    std::int32_t raw1[5] = {};
    std::uint8_t response = 0, raw2 = 0;
    std::uint16_t contactDelay = 0;
    std::uint16_t raw3[2] = {};
    CollisionFilter filter2;
    std::uint16_t raw4[6] = {};
    Vec4 translation;
    Vec4 rotation; // A quaternion with the real part last, unlike everywhere else.
    Vec4 velocity, spin;
    float inertia[12] = {};
    Vec4 center;
    float mass = 0, linearDamping = 0, angularDamping = 0, friction = 0, restitution = 0, maxSpeed = 0, maxSpin = 0,
          penetration = 0;
    std::uint8_t motion = 0, deactivator = 0, solverDeactivation = 0, quality = 0;
    std::uint32_t raw5[3] = {};
    Array<LinkTo<Constraint>> constraints;
    std::uint32_t raw6 = 0;
};

struct CollisionShape : Block { std::uint32_t material = 0; };
struct RoundShape : CollisionShape { float radius = 0; }; // A ball, or the skin around another shape.
struct BoxShape : RoundShape { std::uint8_t raw[8] = {}; Vec3 size; float least = 0; };
struct CapsuleShape : RoundShape
{
    std::uint8_t raw[8] = {};
    Vec3 first;
    float firstRadius = 0;
    Vec3 second;
    float secondRadius = 0;
};
struct HullShape : RoundShape { float raw[6] = {}; Array<Vec4> points, planes; };
struct MultiBallShape : RoundShape { float raw[2] = {}; Array<Vec4> balls; }; // The radius in w.
struct TransformShape : CollisionShape
{
    LinkTo<CollisionShape> shape;
    float radius = 0;
    std::uint8_t raw[8] = {};
    Mat4 transform;
};
struct SweepShape : CollisionShape
{
    LinkTo<CollisionShape> shape;
    float radius = 0;
    std::uint32_t raw = 0;
    float raws[2] = {};
};
struct ListShape : CollisionShape
{
    Array<LinkTo<CollisionShape>> shapes;
    float raw[6] = {};
    Array<std::uint32_t> raws;
};
struct HullListShape : CollisionShape
{
    Array<LinkTo<CollisionShape>> shapes;
    float raw1[6] = {};
    std::uint8_t raw2 = 0;
    float raw3 = 0;
};
struct TreeShape : CollisionShape // Another shape with a search tree over its triangles.
{
    LinkTo<CollisionShape> shape;
    std::uint8_t raw1[8] = {};
    float raw2 = 0;
    std::uint32_t codeSize = 0;
    Vec3 origin;
    float scale = 0;
    Array<std::uint8_t> code; // In files before 10.1.0.0 with the origin and the scale in front, and 32 bytes more.
};
struct StripsShape : CollisionShape
{
    float raw1 = 0;
    std::uint32_t raw2[6] = {};
    Vec3 scale;
    std::uint32_t raw3 = 0;
    Array<LinkTo<StripsData>> strips;
    Array<CollisionFilter> filters;
};
struct SubShape { CollisionFilter filter; std::uint32_t vertexCount = 0, material = 0; };
struct PackedShape : CollisionShape // Without a material of its own: the parts have them.
{
    std::uint32_t raw1[2] = {};
    float raw2 = 0;
    std::uint32_t raw3 = 0;
    Vec3 scale;
    float raw4 = 0, raw5 = 0;
    Vec3 scale2;
    float raw6 = 0;
    LinkTo<PackedShapeData> data;
};
struct PackedTriangle { Triangle triangle; std::uint16_t welding = 0; Vec3 normal; };
struct PackedShapeData : Block { Array<PackedTriangle> triangles; Array<Vec3> vertices; Array<SubShape> parts; };
struct MeshShape : CollisionShape // Without a material.
{
    float raw1[8] = {};
    Array<Vec3> raws;
    std::int32_t raw2[3] = {};
    Array<LinkTo<StripsData>> strips;
};

struct Hinge { Vec4 pivotA, perpendicularA1, perpendicularA2, pivotB, axisB; };
struct LimitedHinge
{
    Vec4 pivotA, axisA, perpendicularA1, perpendicularA2, pivotB, axisB, perpendicularB2;
    float least = 0, most = 0, friction = 0;
};
struct Ragdoll
{
    Vec4 pivotA, planeA, twistA, pivotB, planeB, twistB;
    float cone = 0, planeLeast = 0, planeMost = 0, twistLeast = 0, twistMost = 0, friction = 0;
};
struct Constraint : Block { Array<LinkTo<WorldObject>> bodies; std::uint32_t priority = 0; };
struct HingeConstraint : Constraint { Hinge hinge; };
struct LimitedHingeConstraint : Constraint { LimitedHinge hinge; };
struct RagdollConstraint : Constraint { Ragdoll ragdoll; };
struct MalleableConstraint : Constraint // Another constraint made softer: one of the three is there, by type.
{
    std::uint32_t type = 0; // 1 hinge, 2 limited hinge, 7 ragdoll.
    std::uint32_t raw1 = 0;
    LinkTo<WorldObject> bodyA, bodyB;
    std::uint32_t raw2 = 0;
    const Hinge* hinge = nullptr;
    const LimitedHinge* limitedHinge = nullptr;
    const Ragdoll* ragdoll = nullptr;
    float tau = 0, damping = 0;
};
struct SliderConstraint : Constraint
{
    Vec4 pivotA;
    Vec4 axesA[4];
    Vec4 pivotB, slidingB, planeB;
    float least = 0, most = 0, friction = 0;
};
struct SpringConstraint : Constraint { Vec4 pivotA, pivotB; float length = 0; };
struct BallConstraint : Constraint { std::uint8_t raw1[4] = {}; Vec3 raw2, raw3; std::uint32_t raw4 = 0; };
struct BallChain : Block
{
    Array<Vec4> raws;
    float raw1[2] = {};
    std::uint32_t raw2[2] = {};
    Array<LinkTo<WorldObject>> links, links2;
    std::uint32_t raw3 = 0;
};
struct BreakableConstraint : Constraint { std::int32_t raw1[41] = {}; std::int16_t raw2 = 0; };
struct LiquidAction : Block { std::int32_t raw1[3] = {}; float raw2[4] = {}; };
struct HingedAction : Block { std::int32_t raw[17] = {}; };

// clang-format on
} // namespace septim::models

#endif
