#include "septim/scene/Sight.h"

#include "Walk.h"

namespace septim
{
namespace scene
{
void SightList::Clear() noexcept
{
    shapes.RemoveAll();
    bones.RemoveAll();
    notes.RemoveAll();
}

void Sight::Fade(float solid) noexcept { Now().solid *= solid; }
void Sight::KeepOrder() noexcept { Now().keepsOrder = true; }
void Sight::Say(const Shared& what, int value) noexcept { list.notes.Add({list.shapes.Size(), &what, value}); }

void Sight::Turn(const core::Matrix& inWorld) noexcept
{
    Step& step = Now();
    const Placement& is = step.thing->WorldPlace();
    step.thing->ReplaceWorldPlace({inWorld, is.move, is.size});
    step.isTurned = true;
}

void Sight::Pick(std::uint32_t child, float solid) noexcept
{
    Now().isPicked = true;
    list.picks.Add({child, solid});
}

// Puts a step for the thing on the pile, when there may be something to see.
void Sight::Enter(Thing& thing, std::uint32_t used, float solid, bool keepsOrder) noexcept
{
    if (thing.IsHidden() || !core::InSight(eye.planes, thing.WorldBall(), used) ||
        (thing.WorldBall().radius == 0 && thing.Draws() == nullptr))
        return;
    list.steps.Add(
        {&thing, used, solid, 0, list.picks.Size(), thing.Shown(), keepsOrder, false, false, thing.ShowsOne()});
    if (Watcher* const watcher = thing.Watches())
        if (!watcher->Before(thing, *this))
        {
            Leave();
            return;
        }
    const Drawn* const drawn = thing.Draws();
    if (drawn == nullptr)
        return;
    const core::Set<Link>& bones = thing.Bones();
    list.shapes.Add({&thing, drawn, thing.WorldPlace(), thing.WorldBall(), Now().solid, list.bones.Size(), bones.Size(),
                     Now().keepsOrder});
    for (const Link& link : bones)
    {
        const Thing* const bone = link.Get();
        list.bones.Add(bone != nullptr ? bone->WorldPlace() : thing.WorldPlace());
    }
}

void Sight::Leave() noexcept
{
    while (list.picks.Size() > Now().picks)
        list.picks.RemoveAt(list.picks.Size() - 1);
    list.steps.RemoveAt(list.steps.Size() - 1);
}

// The next one of the step on top of the pile, with its places as they must be. Null when all have been.
Thing* Sight::NextChild(float& solid) noexcept
{
    Step& step = Now();
    Thing* child = nullptr;
    solid = step.solid;
    if (step.isPicked)
        while (child == nullptr && step.picks + step.next < list.picks.Size())
        {
            const SightList::Pick& pick = list.picks[step.picks + step.next++];
            child = step.thing->Child(pick.child);
            solid = step.solid * pick.solid;
        }
    else if (step.thing->ShowsOne())
        child = step.next++ == 0 ? step.thing->Child(step.thing->Shown()) : nullptr;
    else if ((child = ChildFrom(*step.thing, step.next)) != nullptr)
        step.next = child->Number() + 1;
    if (child != nullptr && (step.isTurned || (step.wasOneChild && child->Number() != step.shown)))
        Update(*child, eye.pass);
    return child;
}

void Sight::Walk(Thing& top) noexcept
{
    const std::uint32_t bottom = list.steps.Size();
    Enter(top, eye.planes.used, 1, false);
    while (list.steps.Size() > bottom)
    {
        const std::uint32_t used = Now().used;
        const bool keepsOrder = Now().keepsOrder;
        float solid;
        if (Thing* const child = NextChild(solid))
        {
            Enter(*child, used, solid, keepsOrder);
            continue;
        }
        Thing& thing = *Now().thing;
        if (Watcher* const watcher = thing.Watches())
            watcher->After(thing, *this);
        Leave();
    }
}

void See(Thing& top, const Eye& eye, SightList& list) noexcept { Sight(eye, list).Walk(top); }
} // namespace scene
} // namespace septim
