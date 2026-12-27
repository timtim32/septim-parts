// What a renderer asks of a model: which shapes it has, where each one stands, and what decides how it looks. All of it
// is in the model already; this walks the tree and looks up what belongs together. Nothing is changed or kept.
//
//     for (const PlacedShape& s : ShapesOf(*model))
//         if (Directions ways; WaysOf(*model, s, ways))
//             Draw(s.data->vertices, ways.right, ways.up, s.look.Picture(), BesideOf(s.look.Picture(), "_n"));
#ifndef SEPTIM_MODELS_LOOKS_H
#define SEPTIM_MODELS_LOOKS_H

#include "septim/models/Model.h"

#include <string>
#include <vector>

namespace septim::models
{

// ---- What decides the look ----

// The numbers of NiAlphaProperty, in the order of the file. "New" is the colour that the shape gives, "there" the one
// already in the picture.
enum class MixFactor : std::uint8_t
{
    One,
    Zero,
    New,
    OneMinusNew,
    There,
    OneMinusThere,
    NewAlpha,
    OneMinusNewAlpha,
    ThereAlpha,
    OneMinusThereAlpha,
    NewAlphaUpToFull, // The smaller of the new alpha and 1 less the one that is there.
};
// Holds when the alpha of the picture is so against the threshold.
enum class AlphaTest : std::uint8_t
{
    Always,
    Below,
    Same,
    BelowOrSame,
    Above,
    Other,
    AboveOrSame,
    Never
};
struct Mixing
{
    bool mixes = false;
    MixFactor forNew = MixFactor::NewAlpha, forThere = MixFactor::OneMinusNewAlpha;
    bool cutsOut = false; // Pixels for which the test does not hold are not drawn.
    AlphaTest stays = AlphaTest::Always;
    std::uint8_t threshold = 0; // 0 to 255.
    bool keepsOrder = false;    // Not to be sorted by distance.
};
// Null gives a shape that is solid. Factors that do not exist count as Zero.
Mixing MixingOf(const AlphaProperty* alpha);

// The property of each kind that counts for a shape: its own, or else that of the nearest node above it that has one.
// Null when there is none.
struct Look
{
    const TexturingProperty* pictures = nullptr;
    const MaterialProperty* material = nullptr;
    const AlphaProperty* alpha = nullptr;
    const StencilProperty* stencil = nullptr;
    const VertexColorProperty* colours = nullptr;
    const DepthProperty* depth = nullptr;
    const FogProperty* fog = nullptr;
    const SourceTexture* picture = nullptr; // Of pictures, the first one.

    // The file of the first picture, as the model has it; empty when there is none, or when it is in the model itself.
    Text Picture() const { return picture ? picture->file : Text(); }
    // How it goes on beyond its edge, across and down: over again, or with its last points.
    bool RepeatsAcross() const { return !Base() || (Base()->clamp & 2) != 0; }
    bool RepeatsDown() const { return !Base() || (Base()->clamp & 1) != 0; }
    bool BothSides() const { return stencil && stencil->faces == 3; }
    // Whether the colours of the corners, when there are any, are the colour of the surface.
    bool TakesCornerColours() const { return !colours || colours->vertexMode == 2; }

private:
    const Texture* Base() const { return pictures ? pictures->slots[TexturingProperty::Base] : nullptr; }
};

// ---- Which shapes, and where ----

struct PlacedShape
{
    const Shape* shape = nullptr;    // Never null, as the next.
    const ShapeData* data = nullptr; // StripsData or TrianglesData, with at least one corner.
    // From the space of the shape to that of the model: turn * p * scale + move.
    Transform place;
    Look look;
};

struct ShapesWanted
{
    bool hidden = false;    // Also those that are hidden, or stand under something hidden.
    bool forEditor = false; // Also what stands under a node EditorMarker in a model that says it has one.
    bool collision = false; // Also what stands under a RootCollisionNode.
};

// In the order of the file, all roots after each other. Particles and lines are not in it.
std::vector<PlacedShape> ShapesOf(const Model& model, const ShapesWanted& wanted = {});

// The first node or shape with exactly this name, and where it stands in the model. Null without one.
const Placed* FindPlaced(const Model& model, Text name, Transform& place);
// Where all of them stand, in the order of the file. A bowl with three candles has three nodes for a flame, with one
// name.
std::vector<Transform> PlacesOf(const Model& model, Text name);

// ---- What a model says of itself ----

// The number BSX of its root, bits put together; 0 without one. Those that are known here:
enum ModelMark : std::uint32_t
{
    MARK_MOVES = 0x1,         // Something in it moves by itself. Without it a flame stands still.
    MARK_FLAMES = 0x10,       // The game hangs flames on its nodes FlameNode0 and so on.
    MARK_EDITOR_MARKER = 0x20 // What stands under a node EditorMarker is for the editor.
};
std::uint32_t MarksOf(const Model& model);

// ---- What the graphics card wants ----

// The way to the right and to the bottom of the picture, on the surface at each corner: where the place in the picture
// grows across and down. The bump pictures of the game count with these: their red goes with `right`, and their green
// with `down`.
struct Directions
{
    std::vector<Vec3> right, down;
    bool fromFile = false; // Otherwise they were worked out here.
};
// From the extra data of the shape or, when that is not there or has another length, from its corners. False when there
// is nothing to work them out from: a list is missing, or a triangle leads past the last corner.
bool WaysOf(const Model& model, const PlacedShape& shape, Directions& ways);

// All triangles as one strip or one list. A shape with one strip keeps it, and `own` stays empty.
struct Corners
{
    const std::uint16_t* numbers = nullptr;
    std::size_t count = 0;
    bool strip = false;
    std::vector<Triangle> own; // What `numbers` points at, if it is not in the model. So do not copy this struct.

    Corners() = default;
    Corners(Corners&&) = default;
    Corners& operator=(Corners&&) = default;
};
Corners CornersOf(const ShapeData& data);

// The file beside a picture that has the same name with something behind it: "a\b.dds" and "_n" give "a\b_n.dds".
// "_n" is the bump picture and "_g" the glow picture. Nothing for an empty name.
std::string BesideOf(Text picture, Text ending);

} // namespace septim::models

#endif
