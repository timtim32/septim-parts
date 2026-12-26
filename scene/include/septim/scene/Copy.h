// Copies of a branch, for a model that stands in the world many times.
#ifndef SEPTIM_SCENE_COPY_H
#define SEPTIM_SCENE_COPY_H

#include "septim/scene/Thing.h"

namespace septim
{
namespace scene
{
// A copy of a thing and all below it, that hangs nowhere. It has things, own places, numbers, holes, movers, bones and
// extra data of its own, and shares names, what is drawn and how much bones pull. It has no place and no ball in the
// world before its first pass, and all its movers get a turn in that one.
//
// Nothing changes in the model. So several threads may copy one at the same time, as long as nobody changes it.
Held<Thing> Copy(const Thing& model);

// Which thing of the copy stands for which one of the model.
class Copies
{
public:
    // Null for what is not in the model.
    Thing* Of(const Thing* ofModel) const noexcept;
    Mover* Of(const Mover* ofModel) const noexcept;
    // When it points inside the model, it points at the same thing of the copy afterwards. Otherwise it stays.
    void Follow(Link& link) const;

private:
    friend Held<Thing> Copy(const Thing& model);
    struct Pair
    {
        const void* from;
        void* to;
    };
    using Pairs = core::Set<Pair>;

    Copies() = default;
    Held<Thing> CopyOne(const Thing& from);
    static void Hang(Thing& parent, std::uint32_t at, Held<Thing> child) noexcept;
    void FollowInside(Thing& thing) const;
    static void Sort(Pairs& pairs);
    static void* Find(const Pairs& pairs, const void* from) noexcept;

    Pairs things, movers;
};
} // namespace scene
} // namespace septim

#endif
