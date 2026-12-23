// Which track moves which bone of a skeleton. Made once for an animation and a skeleton, shared by everyone who has
// that skeleton, and made again when equipment brings other bones.
#ifndef SEPTIM_ANIMATION_BINDING_H
#define SEPTIM_ANIMATION_BINDING_H

#include "septim/animation/Animation.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace septim::animation
{
// What a Player gives its answers for, in this order.
struct Layout
{
    std::vector<std::string> bones;
    std::vector<Target> values; // Face shapes, colours, visibility and so on.
};

struct Binding
{
    std::shared_ptr<const Animation> animation;
    std::vector<std::int32_t> trackOfBone;  // For each bone of the layout its track, or -1.
    std::vector<std::int32_t> trackOfValue; // The same for the values.
};

// A track whose bone or value is not in the layout is left out quietly. Gives nothing without an animation or without
// memory.
std::shared_ptr<const Binding> Bind(std::shared_ptr<const Animation> animation, const Layout& layout) noexcept;
} // namespace septim::animation

#endif
