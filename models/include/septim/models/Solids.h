// What a model is for the physics: its bodies, where each one hangs, and the pieces that each is made of. All of it is
// in the model already, in the units of the physics and spread over many blocks; this gives it as plain lists in the
// units of the model. Nothing is changed or kept.
//
//     for (const SolidBody& body : SolidsOf(*model, thing.size))
//         Add(thing.place * body.place, body.pieces, body.weight);
#ifndef SEPTIM_MODELS_SOLIDS_H
#define SEPTIM_MODELS_SOLIDS_H

#include "septim/models/Model.h"

#include <vector>

namespace septim::models
{
constexpr float PHYSICS_UNIT = 7; // Units of the model in one of the physics.

struct SolidPiece
{
    enum class Kind : std::uint8_t
    {
        Sphere,
        Box,
        Capsule,
        Hull, // The smallest thing without hollows around some points.
        Mesh, // Triangles.
    };
    Kind kind = Kind::Box;
    std::uint32_t material = 0; // Of the innermost shape that names one.

    // Where it stands in the body: turn * p + move. Never larger or smaller. Hulls and meshes need none.
    Mat3 turn{{1, 0, 0, 0, 1, 0, 0, 0, 1}};
    Vec3 move;

    Vec3 half;                            // Box: from its middle to its sides.
    Vec3 ends[2];                         // Capsule: the middles of its round ends.
    float radius = 0;                     // Sphere, capsule.
    float rounding = 0;                   // Box, hull, mesh: a skin this thick outside the size given.
    std::vector<Vec3> points;             // Hull, mesh.
    std::vector<std::uint32_t> corners;   // Mesh: three numbers of points for each triangle. They all exist.
    std::vector<std::uint32_t> materials; // Mesh: one for each triangle; empty when they are all `material`.
    std::vector<Vec3> fronts;             // Mesh: the way that each triangle faces. Not always of length 1.
};

struct SolidBody
{
    enum class Motion : std::uint8_t
    {
        Still,  // Never moves, also when the file gives it a weight.
        Driven, // Has no weight, but an animation can move it.
        Loose,  // Has a weight, and goes by it.
    };

    const Placed* on = nullptr;         // The node that it moves with. Never null, as the next.
    const WorldObject* block = nullptr; // For what is not here: its joints, and what is raw.
    // Of that node in the model: turn * p + move. The scale is always 1, because the pieces have it already.
    Transform place;
    std::vector<SolidPiece> pieces; // Never empty.
    std::uint32_t leftOut = 0;      // Shapes and triangles that could not be used.

    Motion motion = Motion::Still;
    bool zone = false; // Stops nothing, and only sees who is in it.
    std::uint8_t layer = 0;

    // As the file has them, in the units of the model. They only count for what is loose.
    float weight = 0;
    Vec3 middle;  // Of its weight, in the body.
    Mat3 inertia; // About that middle: weight times square units.
    float damping = 0, spinDamping = 0, topSpeed = 0, topSpin = 0;
    float friction = 0, bounce = 0; // These two always count.
};

// In the order of the tree, all roots after each other: saves of the game count on an order. `size` is that of the
// thing in the world. A body without anything that can be used is left out.
std::vector<SolidBody> SolidsOf(const Model& model, float size = 1);

} // namespace septim::models

#endif
