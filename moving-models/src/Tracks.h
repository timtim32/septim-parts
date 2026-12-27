// One value of a model file that changes over time, as a track of `animation`.
#ifndef SEPTIM_MOVING_MODELS_SRC_TRACKS_H
#define SEPTIM_MOVING_MODELS_SRC_TRACKS_H

#include "septim/animation/AnimationData.h"
#include "septim/models/Model.h"

namespace septim::moving_models
{
enum class Taken
{
    Yes,
    NoValue,  // It waits for a named animation, or there is nothing.
    NotTaken, // A kind that this part does not know.
    Damaged,
};

Taken TrackOf(const models::Model& model, const models::Interpolator* from, animation::Track& to);
// The value of a controller that has one. Old files name the keys instead of where the value comes from.
Taken TrackOf(const models::Model& model, const models::SingleController& from, animation::Track& to);

animation::Channel<float> NumbersOf(const models::Keys<1>& from);
animation::Vec3 PointOf(const models::Vec3& from);
} // namespace septim::moving_models

#endif
