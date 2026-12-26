// The tree that the game world hangs in: things under things, each with a place and a ball.
//
// A branch belongs to one thread at a time: whatever hangs together may be used by one thread, or be read by several
// while nobody changes it. BEHAVIOUR.md says how a pass finds its work.
#ifndef SEPTIM_SCENE_THING_H
#define SEPTIM_SCENE_THING_H

#include "septim/core/Array.h"
#include "septim/core/Set.h"
#include "septim/core/Shapes.h"
#include "septim/scene/Held.h"

#include <cstdint>

namespace septim
{
namespace scene
{
using core::Ball;
using core::NOWHERE;
using core::Placement;

class Thing;

struct Pass
{
    float time = 0;    // At 0 nothing is left out.
    bool moves = true; // Whether Mover::Move is called.
};

// Works out the world places and the balls of a thing and all below it, and the balls of all above. It asks for no
// memory. Inside a pass a mover may call it for another branch; for a thing that is being passed over it does nothing.
void Update(Thing& top, const Pass& pass) noexcept;

// Takes part in the pass over one thing. It may change any place, and hang things. It cannot take out what is being
// passed over: its own thing and all above that.
class Mover
{
public:
    Mover() = default;
    Mover(const Mover&) = delete;
    Mover& operator=(const Mover&) = delete;
    virtual ~Mover() = default;

    // True leaves out the thing and all below it. Not asked at time 0.
    virtual bool LeavesOut(const Thing&, const Pass&) noexcept { return false; }
    // Before the world place is worked out. True: it wants a turn in the next pass too.
    virtual bool Move(Thing&, const Pass&) noexcept { return false; }
    // After it, and before the children: the moment for ReplaceWorldPlace and SetWorldBall. Also in a pass without
    // moves. True as above.
    virtual bool Placed(Thing&, const Pass&) noexcept { return false; }

    void Hold() noexcept { holders.Add(); }
    void LetGo() noexcept
    {
        if (holders.Drop())
            delete this;
    }

private:
    Holders holders;
};

class Thing final
{
public:
    static Held<Thing> Make();
    Thing(const Thing&) = delete;
    Thing& operator=(const Thing&) = delete;

    // Under the parent. A change shows in the world place after the next pass. The size is made positive.
    const Placement& Place() const noexcept { return place; }
    void SetPlace(const Placement& to) noexcept;

    // As the last pass left them.
    const Placement& WorldPlace() const noexcept { return world; }
    const Ball& WorldBall() const noexcept { return ball; }

    // Holds until the next pass over this thing. The children follow when a pass comes by them.
    void ReplaceWorldPlace(const Placement& to) noexcept;

    // Where the ball comes from; as it is made, from the children. The parents follow in the next pass.
    void SetBall(const Ball& own) noexcept;     // In the space of the thing. It goes along with the thing.
    void SetWorldBall(const Ball& to) noexcept; // As it is, until another one is set.
    void SetBallFromChildren() noexcept;

    bool IsHidden() const noexcept { return (marks & HIDDEN) != 0; }
    void SetHidden(bool to) noexcept // Changes no ball and no place.
    {
        if (to)
            Put(HIDDEN);
        else
            Drop(HIDDEN);
    }

    Thing* Parent() const noexcept { return parent; }
    std::uint32_t Number() const noexcept { return parent != nullptr ? number : NOWHERE; } // Under its parent.
    // One more than the highest number in use, holes included.
    std::uint32_t Children() const noexcept { return row.Size(); }
    // Null for a hole and past the end.
    Thing* Child(std::uint32_t at) const noexcept { return at < row.Size() ? row[at].Get() : nullptr; }

    // Each gives the number, and takes the child out from where it hung. NOWHERE, and nothing changes: there is no
    // child, it is this thing or one above it, or it or what stands at that number is being passed over.
    std::uint32_t Hang(Held<Thing> child) noexcept; // At the end.
    std::uint32_t HangInFirstHole(Held<Thing> child) noexcept;
    std::uint32_t HangAt(std::uint32_t at, Held<Thing> child) noexcept; // What is there is taken out.
    // Null when nothing is there, or when it is being passed over.
    Held<Thing> TakeOut(std::uint32_t at) noexcept;
    // Out of its parent.
    Held<Thing> TakeOut() noexcept { return parent != nullptr ? parent->TakeOut(number) : Held<Thing>(this); }
    void CloseHoles() noexcept; // Numbers change.

    // Only this child gets a pass and gives the ball. NOWHERE, or a hole: none.
    void ShowOnly(std::uint32_t at) noexcept;
    void ShowAll() noexcept;

    void Add(Held<Mover> mover) noexcept;
    void Remove(const Mover& mover) noexcept;
    std::uint32_t Movers() const noexcept { return movers.Size(); }
    Mover& MoverAt(std::uint32_t at) const noexcept { return *movers[at]; }
    // The movers get a turn in the next pass, whatever they said before.
    void Wake() noexcept;
    // Whether a pass has anything to do here or below.
    bool Waits() const noexcept;

    void Hold() noexcept { holders.Add(); }
    void LetGo() noexcept;

private:
    friend void Update(Thing& top, const Pass& pass) noexcept;

    enum Mark : std::uint8_t
    {
        PLACE_OLD = 1, // The world place has to be worked out.
        BALL_OLD = 2,  // The ball has to be made.
        BALL_NEWS = 4, // The parent does not know this ball yet.
        AWAKE = 8,     // A mover wants a turn.
        HIDDEN = 16,
        PASSING = 32,    // A pass is here or below.
        PLACING = 64,    // The world place is not final yet, so the children wait.
        ONE_CHILD = 128, // Only the child `shown`.
    };
    enum class From : std::uint8_t
    {
        Children,
        Own,
        World
    };

    Thing() = default;
    ~Thing() = default;

    bool Has(std::uint8_t mark) const noexcept { return (marks & mark) != 0; }
    void Put(std::uint8_t mark) noexcept { marks = static_cast<std::uint8_t>(marks | mark); }
    void Drop(std::uint8_t mark) noexcept { marks = static_cast<std::uint8_t>(marks & ~mark); }

    bool ChildWaits(std::uint32_t at) const noexcept;
    void SetChildWaits(std::uint32_t at, bool to) noexcept;
    std::uint32_t NextThatWaits(std::uint32_t from) const noexcept;
    void TellParents() noexcept;
    void MoveChildren() noexcept;
    bool CanTake(const Held<Thing>& child) const noexcept;
    std::uint32_t PutAt(std::uint32_t at, Held<Thing> child) noexcept;
    bool Begin(const Pass& pass) noexcept;
    void MakeBall() noexcept;
    void End() noexcept;

    Placement place{core::Identity(), {0, 0, 0}, 1};
    Placement world{core::Identity(), {0, 0, 0}, 1};
    Ball ball{{0, 0, 0}, 0};
    Ball own{{0, 0, 0}, 0};
    Holders holders;
    std::uint32_t number = 0;
    Thing* parent = nullptr; // While a thing ends: the next one that ends.
    core::Array<Held<Thing>> row;
    core::Set<std::uint64_t> waiting; // A bit for each number of the row.
    core::Set<Held<Mover>> movers;
    std::uint32_t waitingBelow = 0; // Bits that are on.
    std::uint32_t shown = NOWHERE;
    std::uint32_t next = 0; // During a pass: the first number that was not looked at.
    std::uint8_t marks = PLACE_OLD;
    From from = From::Children;
};
} // namespace scene
} // namespace septim

#endif
