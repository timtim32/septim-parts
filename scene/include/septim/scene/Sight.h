// What a camera sees of a tree, as a list of plain numbers for the one who draws.
#ifndef SEPTIM_SCENE_SIGHT_H
#define SEPTIM_SCENE_SIGHT_H

#include "septim/scene/Thing.h"

namespace septim
{
namespace scene
{
struct Eye
{
    Placement place;         // Of the camera.
    core::ViewPlanes planes; // core::PlanesOf, or others.
    Pass pass;               // The last one. A child that is chosen only now is updated with it.
};

struct Seen
{
    const Thing* thing; // To know which one. Whoever draws later must not look into it.
    const Drawn* drawn; // Lives as long as the thing draws it.
    Placement place;    // In the world, as the ball.
    Ball ball;
    float solid;             // 1: wholly there. 0: faded away.
    std::uint32_t firstBone; // In SightList::bones. The bones of the shape stand there in their order.
    std::uint32_t bones;
    bool keepsOrder; // Not to be sorted.
};

// What a watcher says to the one who draws.
struct Note
{
    std::uint32_t before; // The shape in the list that it comes before. It may be one past the end.
    const Shared* what;
    int value;
};

// Belongs to the caller. When it is emptied and filled again it asks for no memory, unless there is more to see.
class SightList
{
public:
    core::Set<Seen> shapes; // In the order of the walk.
    core::Set<Placement> bones;
    core::Set<Note> notes; // In order.
    void Clear() noexcept;

private:
    friend class Sight;
    struct Step
    {
        Thing* thing;
        std::uint32_t used;
        float solid;
        std::uint32_t next;  // A number of a child, or a place in `picks`.
        std::uint32_t picks; // Where those of this thing begin.
        std::uint32_t shown; // In the last pass.
        bool keepsOrder, isPicked, isTurned, wasOneChild;
    };
    struct Pick
    {
        std::uint32_t child;
        float solid;
    };
    core::Set<Step> steps;
    core::Set<Pick> picks;
};

// Puts what the eye sees of a branch at the end of the list. What hangs above `top` is not looked at. Things may change
// on the way, by watchers and by what these choose. So the tree belongs to the thread that walks.
//
// 1. Hidden: nothing of it or below it.
// 2. The ball is outside the planes: the same.
// 3. A thing that draws nothing and has a ball of radius 0: the same.
// 4. Its watcher, if any, has its turn.
// 5. When it draws something it goes in the list. Then its children, by number.
void See(Thing& top, const Eye& eye, SightList& list) noexcept;

// The walk, for a watcher that has its turn. All of it counts for the thing of the watcher and all below it.
class Sight
{
public:
    const Eye& Of() const noexcept { return eye; }
    // How much is left of it. It comes on top of what those above it say.
    void Fade(float solid) noexcept;
    void KeepOrder() noexcept;
    // Comes in the list between what was seen before and what is seen next.
    void Say(const Shared& what, int value) noexcept;
    // Turns the thing in the world, with all below it, until the next pass.
    void Turn(const core::Matrix& inWorld) noexcept;
    // Instead of all children by number: only those that are said, in the order in which they are said. Whether a pass
    // comes by a child is another matter: Thing::ShowOnly. One that the last pass did not come by is updated first.
    void Pick(std::uint32_t child, float solid = 1) noexcept;

private:
    friend void See(Thing& top, const Eye& eye, SightList& list) noexcept;
    using Step = SightList::Step;
    Sight(const Eye& e, SightList& l) noexcept : eye(e), list(l) {}
    void Walk(Thing& top) noexcept;
    void Enter(Thing& thing, std::uint32_t used, float solid, bool keepsOrder) noexcept;
    void Leave() noexcept;
    Thing* NextChild(float& solid) noexcept;
    Step& Now() noexcept { return list.steps[list.steps.Size() - 1]; }

    const Eye& eye;
    SightList& list;
};
} // namespace scene
} // namespace septim

#endif
