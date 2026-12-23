// The game's tree files (.spt): bytes in, plain data out. Nothing is grown here.
//
// trees/FORMAT.md describes the format and says how each fact was found. A value whose meaning is not known has the
// name `raw` with the number of its tag in the file, so nothing of a file is lost. The members stand in the order of
// the file. A std::uint8_t is a single byte there, only ever 0 or 1 in the game's files.
#ifndef SEPTIM_TREES_TREE_FILE_H
#define SEPTIM_TREES_TREE_FILE_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace septim::trees
{
struct Vec3
{
    float x = 0, y = 0, z = 0;
};

// One point of a curve, with a direction of length 1 and a weight for that direction.
struct CurvePoint
{
    float x = 0, y = 0;
    float directionX = 0, directionY = 0;
    float weight = 0;
};

// A value that changes along a branch or tree. Probably it is low + y * (high - low) at a point, give or take something
// of `variation`. `low` can be larger than `high`.
struct Curve
{
    float low = 0, high = 0, variation = 0;
    std::vector<CurvePoint> points;
};

// Four corners in a texture: right top, left top, left bottom, right bottom for a picture that lies straight. Across
// counts from the left, and the height from below.
struct TextureCorners
{
    std::array<float, 8> uv{};
};

// The first level is the trunk, then its branches, their twigs and so on. The last level has no children;
// what it is for is not known.
struct BranchLevel
{
    Curve bend; // How strongly it bends at random at each ring, along its length; `variation` is in degrees.
    Curve straightenStrength; // How much of `straighten` counts, one number for a branch; 0 is nothing.
    Curve wind;      // How strongly it follows the wind.
    Curve windAlong; // How that runs along its length.
    Curve length;               // As a part of the tree's size.
    Curve radius;               // As a part of the tree's size.
    Curve radiusAlong;          // As a part of the radius at the foot, along its length.
    Curve startAngle;           // In degrees; -90 for a trunk that stands upright.
    std::uint32_t sides = 0;    // Around the branch, 3 or more in the game.
    std::uint32_t segments = 0; // Along the branch, 1 or more in the game.
    float childrenFrom = 0, childrenTo = 0; // Where they start, from 0 at its foot to 1 at its end.
    float children = 0; // Branches of the next level, or leaves.
    float repeatAcross = 0, repeatAlong = 0; // How often the bark picture repeats.
    std::uint8_t raw6015 = 0;
    std::uint8_t repeatAlongWhole = 0; // 1: over its length, whatever that is. 0: over the size of the tree.
    Curve straighten; // How strongly it turns up (above 0.5) or down (below), along its length.
};

struct General
{
    std::string barkPicture; // With the path on the computer of whoever made it.
    float raw2001 = 0;
    std::uint8_t raw2002 = 0;
    float raw2003 = 0;
    std::optional<std::uint32_t> raw2004; // Never in the game's files.
    std::uint32_t seed = 0; // A record of the game can give others.
    float size = 0;         // One tenth of the game's units.
    float sizeVariation = 0;
    std::vector<BranchLevel> levels;
};

struct LeafKind
{
    std::uint8_t blossom = 0; // 1: only grows where Leaves::blossomsFrom lets it.
    Vec3 colour;
    float lightVariation = 0; // How much the direction it takes its light from varies.
    std::string picture; // With the path on the computer of whoever made it.
    Vec3 middle; // Of the card, from 0 to 1, across and up: the place that sits on the twig.
    Vec3 relativeSize; // Often `size` divided by the tree's size, but not always.
    Vec3 size;
    float raw4007 = 0;
};

struct Leaves
{
    float blossomsFrom = 0; // The place of a branch on its parent, 0 to 1, from which on it has blossoms.
    std::uint32_t lightFrom = 0; // Leaves are lit away from the start of a branch: their own, or so many further down.
    float blossomChance = 0; // Of a leaf there to be a blossom.
    std::uint8_t raw3003 = 0;
    float raw3004 = 0;
    std::uint8_t darkened = 0;
    float dimming = 0; // How dark leaves get inside the crown. A record of the game can give another.
    float raw3005 = 0;
    std::uint8_t raw3006 = 0;
    float spacing = 0; // The least distance between two leaves, as a part of the card's width.
    std::uint32_t spacingWithin = 0; // Between which leaves: 1 is on one branch, 2 in the whole tree.
    std::vector<LeafKind> kinds;
};

struct Section1011
{
    Vec3 raw5000, raw5001, raw5002, raw5003, raw5004;
    float raw5005 = 0;
    std::uint8_t raw5006 = 0;
};

// Looks like four colours and a strength of at most 128, as for light on a surface. Not confirmed.
struct Surface
{
    std::array<float, 13> values{};
};

struct Section8000
{
    std::uint32_t raw8002 = 0;
    Surface raw8003;
    std::uint32_t raw8004 = 0;
    Surface raw8005;
    float raw8006 = 0;
    std::uint32_t raw8007 = 0;
    std::uint32_t raw8008 = 0;
    Surface raw8009;
};

// Levels of detail.
struct Section9000
{
    std::uint32_t raw9002 = 0;
    float fade = 0; // How near to a change of level the fading starts, as a part of the whole distance.
    float raw9004 = 0;
    float leafGrowth = 0; // How much larger the leaf cards are in each coarser level.
    std::uint32_t branchLevels = 0;
    float coarseBranches = 0; // The part of the branches' surface that is drawn in the coarsest level.
    float fewerLeaves = 0;    // How many more leaves are left out in coarser levels.
    std::uint32_t leafLevels = 0;
    float fineBranches = 0; // The part of the branches' surface that is drawn in the finest level.
    float raw9013 = 0, raw9014 = 0;
};

struct Section11000
{
    std::uint32_t windLevel = 0; // The branch level from which on everything moves with the wind: 0 is the trunk.
};

// Where each picture lies in the texture that holds them all.
struct TexturePlaces
{
    std::vector<TextureCorners> leaves; // One for each leaf kind, or none at all.
    std::vector<TextureCorners> fronds;
    std::vector<TextureCorners> raw10004; // Always empty in the game's files, like the three below.
    std::optional<std::string> raw10005;
    std::optional<std::uint8_t> raw10006, raw10007;
};

struct Ball
{
    Vec3 centre;
    float radius = 0;
};

struct Cylinder
{
    Vec3 position;
    float radius = 0;
    float height = 0;
};

struct Box
{
    Vec3 position; // The middle of the bottom.
    Vec3 size;     // Along x, along y, and the height.
};

// Shapes around the crown, in tens of the game's units. The size of the tree does not change them.
struct CollisionShapes
{
    enum Kind : std::uint8_t
    {
        BALL,
        CYLINDER,
        BOX
    };

    std::vector<Cylinder> cylinders;
    std::vector<Ball> balls;
    std::vector<Box> boxes; // Not in the game's files.
    std::vector<Kind> order; // Which kind comes next, as in the file.
};

struct FrondKind
{
    std::string picture;
    float raw14003 = 0, raw14004 = 0, raw14005 = 0, raw14006 = 0;
};

struct Fronds
{
    std::uint32_t raw13002 = 0, raw13003 = 0, raw13004 = 0;
    Curve raw13005;
    std::uint32_t raw13006 = 0;
    std::uint8_t raw13007 = 0;
    std::uint32_t raw13009 = 0;
    float raw13010 = 0;
    std::uint32_t raw13011 = 0, raw13012 = 0;
    float raw13013 = 0;
    std::uint32_t raw14007 = 0, raw14008 = 0;
    std::vector<FrondKind> kinds;
};

// More about each branch level, in the order of General::levels and as many.
struct Level15000
{
    std::uint8_t shiftAlong = 0; // Does the bark picture start at another height in each tree?
    float twist = 0;             // How often the picture goes around on its way up.
};

struct Level16000
{
    float ringPower = 0; // Ring i of n stands at (i / n) to this power: above 1 the rings are closer at the foot.
    // The bulges at the foot of the trunk, which run up along it.
    std::uint32_t bulges = 0;
    float bulgeSpread = 0; // 1: evenly around the trunk.
    float bulgeWidth = 0, bulgeWidthVariation = 0; // In degrees, to one side.
    float bulgeRoundness = 0;                      // A power: how its height falls off to the side.
    float bulgeHeight = 0, bulgeHeightVariation = 0; // As a part of the radius.
    float bulgeLength = 0, bulgeLengthVariation = 0; // As a part of the trunk's length.
    float bulgeSlope = 0;                            // A power: how its height falls off along the trunk.
};

struct Section18000
{
    Vec3 raw18002, raw18003, raw18004;
    std::string raw18005; // Empty in the game's files.
};

struct Section19000
{
    // Empty in the game's files. "~CF" and a digit somewhere in it say how often the crown throws aside what touches it:
    // that digit times 25% of the time, instead of 50%.
    std::string crownText;
};

struct Section20000
{
    std::string leafTexture; // Name without extension; empty in most files.
    std::uint8_t raw20003 = 0, raw20004 = 0;
    TextureCorners raw20005;
};

struct Ending
{
    float rock = 0, rustle = 0;    // How strongly leaves move.
    std::uint8_t branchesMove = 0; // 1: branches move by themselves too, not only with the trunk.
};

struct TreeFile
{
    std::string version; // "__IdvSpt_02_"
    General general;
    Leaves leaves;
    Section1011 section1011;
    Section8000 section8000;
    Section9000 section9000;
    Section11000 section11000;
    TexturePlaces texturePlaces;
    std::optional<CollisionShapes> collision;
    Fronds fronds;
    std::vector<Level15000> levels15000;
    std::vector<Level16000> levels16000;
    std::uint32_t bulgeSeed = 0; // The same bulges in every tree of a kind. 444 in most files.
    float raw16014 = 0;
    Section18000 section18000;
    Section19000 section19000;
    Section20000 section20000;
    std::optional<Ending> ending; // Two files of the game do not have it.
};

struct ReadError
{
    std::size_t offset = 0; // Where in the file it went wrong.
    std::string message;    // In plain words, for a log.
};

// Reads a whole file. The sections may come in any order, and those after tag 1001 may be missing: then they have the
// values that the game takes. An unknown tag between them ends the reading, and the tree grows from what came before.
// Gives nothing and fills `error` for all else that is wrong, such as a file that ends inside a section. Keeps no state and
// may run on several threads at once. The memory it takes stays in proportion to `size`.
std::optional<TreeFile> ReadTreeFile(const std::uint8_t* data, std::size_t size, ReadError& error) noexcept;
} // namespace septim::trees

#endif
