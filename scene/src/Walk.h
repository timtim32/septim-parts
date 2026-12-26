// The order of a branch: a thing, then its children by number, each with all below it. Without calls in calls and
// without writing anything, so any depth is fine and several threads may walk one branch.
#ifndef SEPTIM_SCENE_WALK_H
#define SEPTIM_SCENE_WALK_H

#include "septim/scene/Thing.h"

namespace septim
{
namespace scene
{
// The first child from this number on, or null.
inline Thing* ChildFrom(const Thing& thing, std::uint32_t at) noexcept
{
    for (; at < thing.Children(); ++at)
        if (Thing* const child = thing.Child(at))
            return child;
    return nullptr;
}

// What comes after all of `thing`. Null at the end of `top`.
inline Thing* AfterAllOf(const Thing& thing, const Thing& top) noexcept
{
    for (const Thing* t = &thing; t != &top; t = t->Parent())
        if (Thing* const next = ChildFrom(*t->Parent(), t->Number() + 1))
            return next;
    return nullptr;
}

inline Thing* NextOf(const Thing& thing, const Thing& top) noexcept
{
    Thing* const child = ChildFrom(thing, 0);
    return child != nullptr ? child : AfterAllOf(thing, top);
}
} // namespace scene
} // namespace septim

#endif
