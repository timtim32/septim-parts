#include "septim/scene/Copy.h"

#include "Walk.h"

#include <algorithm>
#include <functional>

namespace septim
{
namespace scene
{
Thing* Copies::Of(const Thing* ofModel) const noexcept { return static_cast<Thing*>(Find(things, ofModel)); }
Mover* Copies::Of(const Mover* ofModel) const noexcept { return static_cast<Mover*>(Find(movers, ofModel)); }

void Copies::Follow(Link& link) const
{
    if (Thing* const mine = Of(link.Get()))
        link = Link(*mine);
}

// By address, so that finding is quick however large the model is.
void Copies::Sort(Pairs& pairs)
{
    if (pairs.Size() > 0)
        std::sort(&pairs[0], &pairs[0] + pairs.Size(),
                  [](const Pair& a, const Pair& b) { return std::less<const void*>()(a.from, b.from); });
}

void* Copies::Find(const Pairs& pairs, const void* from) noexcept
{
    const Pair* const at =
        std::lower_bound(pairs.begin(), pairs.end(), from,
                         [](const Pair& a, const void* b) { return std::less<const void*>()(a.from, b); });
    return at != pairs.end() && at->from == from ? at->to : nullptr;
}

void Copies::Hang(Thing& parent, std::uint32_t at, Held<Thing> child) noexcept { parent.PutAt(at, std::move(child)); }

void Copies::FollowInside(Thing& thing) const
{
    for (std::uint32_t i = 0; i < thing.bones.Size(); ++i)
        Follow(thing.bones[i]);
    if (thing.watcher)
        thing.watcher->Follow(*this);
}

// Without its children, but with room for them.
Held<Thing> Copies::CopyOne(const Thing& from)
{
    Held<Thing> r = Thing::Make();
    r->place = from.place;
    r->own = from.own;
    r->from = from.from;
    r->isAroundPlace = from.isAroundPlace;
    r->name = from.name;
    r->drawn = from.drawn;
    r->pulls = from.pulls;
    r->bones = from.bones;
    r->watcher = from.watcher ? from.watcher->Copy() : nullptr;
    r->shown = from.shown;
    r->Put(from.marks & (Thing::HIDDEN | Thing::ONE_CHILD));
    r->Put(Thing::PLACE_OLD | Thing::BALL_OLD);
    r->MakeRow(from.row.Size());
    for (const Thing::Kept& kept : from.extras)
    {
        Held<Extra> own = kept.extra->Copy();
        r->extras.Add({kept.name, own ? std::move(own) : kept.extra});
    }
    for (const Thing::Working& working : from.movers)
        if (Held<Mover> own = working.mover->Copy())
        {
            movers.Add({working.mover.Get(), own.Get()});
            r->Add(std::move(own));
        }
    things.Add({&from, r.Get()});
    return r;
}

Held<Thing> Copy(const Thing& model)
{
    Copies copies;
    Held<Thing> top = copies.CopyOne(model);
    // Side by side through both.
    const Thing* from = &model;
    Thing* to = top.Get();
    const Thing* child = ChildFrom(model, 0);
    while (true)
    {
        if (child != nullptr)
        {
            Held<Thing> own = copies.CopyOne(*child);
            Thing* const next = own.Get();
            Copies::Hang(*to, child->Number(), std::move(own));
            from = child;
            to = next;
            child = ChildFrom(*from, 0);
            continue;
        }
        if (from == &model)
            break;
        child = ChildFrom(*from->Parent(), from->Number() + 1);
        from = from->Parent();
        to = to->Parent();
    }
    // Now everything has its copy, so what pointed inside the model can point inside the copy.
    Copies::Sort(copies.things);
    Copies::Sort(copies.movers);
    for (Thing* t = top.Get(); t != nullptr; t = NextOf(*t, *top))
    {
        copies.FollowInside(*t);
        for (std::uint32_t i = 0; i < t->Movers(); ++i)
            t->MoverAt(i).Follow(copies);
    }
    return top;
}
} // namespace scene
} // namespace septim
