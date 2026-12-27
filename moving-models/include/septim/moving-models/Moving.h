// From the animations in a model file to those of `animation`: what moves in a model, by which name, and which node or
// surface it belongs to. Made once for each model, and shared by all things with that model.
//
//     Report report;
//     const std::shared_ptr<const MovingModel> door = MovingOf(*model, report);
//     animation::Thing thing(door->named); // Not when `named` is null.
//     thing.Play("Open");
//     // Each picture:
//     if (thing.Step(clock))
//         const std::vector<core::Placement> places = PlacesOf(*door, &thing); // One for each node of door->tree.
//
// What cannot be used is counted by its kind in the report, and never left out in silence.
#ifndef SEPTIM_MOVING_MODELS_MOVING_H
#define SEPTIM_MOVING_MODELS_MOVING_H

#include "septim/animation/Animation.h"
#include "septim/animation/Binding.h"
#include "septim/animation/Movers.h"
#include "septim/animation/Shapes.h"
#include "septim/animation/Thing.h"
#include "septim/core/Placement.h"
#include "septim/models/Model.h"
#include "septim/models/Nodes.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace septim::moving_models
{
// ---- What was not taken ----

struct LeftOut
{
    enum class Why : std::uint8_t
    {
        HoldsNoValue, // It has nothing that `animation` could play: it only says how something else is done.
        NotTaken,     // It has a value, but this part or `animation` cannot take it yet.
        NotThere,     // It steers something that the model or the skeleton does not have.
    };
    std::string kind; // As the file names it, such as "NiLookAtInterpolator".
    Why why = Why::NotTaken;
    std::uint32_t count = 0;
};

struct Report
{
    std::vector<LeftOut> leftOut;    // One for each kind and reason, sorted.
    std::vector<std::string> faults; // What is damaged, in words. That track, mover or animation is not there.

    void Add(std::string_view kind, LeftOut::Why why, std::uint32_t count = 1);
    // Nothing that has a value was left out, and nothing is damaged.
    bool IsWhole() const;
};

// ---- What a value steers ----

enum class Steers : std::uint8_t
{
    Shown,        // Yes or no: whether the node is seen, with all that hangs on it.
    SeeThrough,   // A number: how solid the surface is.
    Colour,       // Of the surface: `which` is a ColourPart. See animation::ColourOf.
    PicturePlace, // A number: `which` is an animation::PicturePlace::Part, of the picture `slot`.
    Picture,      // A number: which of `pictures` is shown in `slot`. See animation::PictureOf.
    ShapeShare,   // A number: how much of the shape `which` of the surface counts. See SurfaceShapes.
    Particles,    // For the part `particles`: `controller` and the names in the target say what it is.
};

enum ColourPart : std::uint32_t
{
    COLOUR_AMBIENT,
    COLOUR_DIFFUSE,
    COLOUR_SPECULAR,
    COLOUR_GLOW,
};

struct Steered
{
    animation::Target target; // By these names the animations find it.
    std::uint32_t node = 0;   // In the tree: the node or shape that has it.
    Steers steers = Steers::Shown;
    std::uint32_t which = 0;
    std::uint32_t slot = 0;                          // As in TexturingProperty::slots.
    std::vector<std::string> pictures;               // The files, as the model has them.
    models::Kind controller = models::Kind::Unknown; // Which kind of block changes it.
    // The property, or the node or shape itself. Several shapes can have one property: compare this with PlacedShape.
    // It only counts as long as the model is there; all else in here is a copy.
    const models::Named* on = nullptr;
};

// ---- What moves in a model ----

constexpr std::uint32_t NO_VALUE = 0xFFFFFFFF;

struct MovingModel
{
    models::Tree tree;
    // The bones are the nodes of the tree, in the same order, and the values are those of `values`. The first node with
    // a name has that name here. A later one, and one without a name, has something behind it, so that no two are
    // equal.
    animation::Layout layout;
    std::vector<Steered> values;

    // Those with a name, such as "Open". Null without any.
    std::shared_ptr<const animation::NamedAnimations> named;

    // What moves by itself. Null without any.
    std::shared_ptr<const animation::MoverList> movers;
    struct Moved
    {
        std::uint32_t node = models::NO_NODE; // Its place, or
        std::uint32_t value = NO_VALUE;       // one of `values`.
    };
    std::vector<Moved> moved; // For each of `movers`.
};

// Never null, also for a model in which nothing moves: then it is only the tree. Null without memory.
std::shared_ptr<const MovingModel> MovingOf(const models::Model& model, Report& report) noexcept;

// Where all nodes stand in the model now, with what moves by itself and on top of that the named animations. Either may
// be null. With both null it is the model at rest.
std::vector<core::Placement> PlacesOf(const MovingModel& moving, const animation::Thing* thing,
                                      const animation::Movers* movers = nullptr);
// The same with the pose of a person or creature: one for each node, as Player::Poses gives them.
std::vector<core::Placement> PlacesOf(const MovingModel& moving, const animation::Pose* poses);

// Whether each node is seen now, with all that is above it. `values` are those that Thing::Values or Player::Values
// gave, one for each of MovingModel::values, or null.
std::vector<bool> SeenOf(const MovingModel& moving, const animation::Value* values,
                         const animation::Movers* movers = nullptr);

// Part of the way from one place to another that is near it, such as between two steps of a fixed length.
core::Placement Between(const core::Placement& from, const core::Placement& to, float share);

core::Placement PlacementOf(const models::Transform& from);

// ---- Persons and creatures ----

// All animations in a file, mostly one in a file of its own (.kf). They find their bones by name: give each one to
// animation::Bind with the layout of the skeleton. One that is damaged is not there, with a fault in the report.
std::vector<std::shared_ptr<const animation::Animation>> AnimationsOf(const models::Model& file,
                                                                      Report& report) noexcept;

// Counts the tracks of an animation for which the layout has no bone and no value.
void CountMissing(const animation::Animation& animation, const animation::Layout& layout, Report& report);

// The shapes of a surface that ShapeShare counts for. Null when it has none, or when they are damaged.
std::shared_ptr<const animation::Shapes> SurfaceShapes(const models::Model& model, const models::Shape& shape,
                                                       Report& report) noexcept;

} // namespace septim::moving_models

#endif
