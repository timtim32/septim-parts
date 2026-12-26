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
#include "septim/scene/Text.h"

#include <cstdint>

namespace septim
{
namespace scene
{
using core::Ball;
using core::NOWHERE;
using core::Placement;

class Thing;
class Copies;
class Sight;

struct Pass
{
    float time = 0;    // At 0 nothing is left out.
    bool moves = true; // Whether Mover::Move is called.
};

// Works out the world places and the balls of a thing and all below it, and the balls of all above. It asks for no
// memory. Inside a pass a mover may call it for another branch; for a thing that is being passed over it does nothing.
void Update(Thing& top, const Pass& pass) noexcept;

// Takes part in the pass over one thing. It may change any place, hang things, and take out things, also the children
// of its own thing. It cannot take out what is being passed over: its own thing and all above that.
class Mover : public Shared
{
public:
    // True leaves out the thing and all below it. Not asked at time 0.
    virtual bool LeavesOut(const Thing&, const Pass&) noexcept { return false; }
    // Before the world place is worked out. True: it wants a turn in the next pass too. After false it is not asked
    // again until somebody calls Thing::Wake. The time is that of the pass: it may be 0, stand still or go back.
    virtual bool Move(Thing&, const Pass&) noexcept { return false; }
    // After it, and before the children: the moment for ReplaceWorldPlace and SetWorldBall. Also in a pass without
    // moves. True as above.
    virtual bool Placed(Thing&, const Pass&) noexcept { return false; }
    // True for one that has to look for itself whether there is work: it gets a turn in every pass.
    virtual bool AsksAlways() const noexcept { return false; }

    // One of its own for a copy of the model, in the same state. It may still point at things of the model. Null: the
    // copy goes without. Several threads may ask at once.
    virtual Held<Mover> Copy() const = 0;
    // For the new one, when the whole branch has been copied: the moment to point inside the copy.
    virtual void Follow(const Copies&) {}
};

// Has a turn when somebody looks at its thing: see Sight.h. It may change places, the child that is shown and what is
// hidden, and it must not take out things.
class Watcher : public Shared
{
public:
    // Before the thing and its children are seen. False: they are not.
    virtual bool Before(Thing&, Sight&) noexcept { return true; }
    // When all of them have been, if Before said yes. Only Sight::Say has a meaning here.
    virtual void After(Thing&, Sight&) noexcept {}

    // As those of a mover.
    virtual Held<Watcher> Copy() const = 0;
    virtual void Follow(const Copies&) {}
};

// What a shape is drawn from: corners, triangles and all else that no copy changes. The part only holds it.
class Drawn : public Shared
{
};

// What a program wants to keep with a thing, by name.
class Extra : public Shared
{
public:
    // One of its own for a copy of the model, or null when the copy shares this one.
    virtual Held<Extra> Copy() const = 0;
};

// How much each bone pulls at the corners of a bent shape. All copies of a model share it.
class Pulls : public Shared
{
public:
    // For each bone the ball around what it pulls, in the space of the bone. Radius 0: it does not count.
    core::Set<Ball> balls;
};

// Points at a thing without holding it: null when that thing has ended. It belongs to the thread of that thing.
class Link
{
public:
    Link() noexcept = default;
    explicit Link(Thing& to);
    Thing* Get() const noexcept { return mark ? mark->thing : nullptr; }

private:
    friend class Thing;
    class Mark final : public Shared
    {
    public:
        explicit Mark(Thing* to) noexcept : thing(to) {}
        Thing* thing;
    };
    Held<Mark> mark;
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
    // For a body of the physics, in Mover::Placed. When any number of the turn is more than 0.001 off, or one of the
    // move more than 0.01, both are replaced and the answer is yes. Otherwise the thing keeps the place that was
    // worked out, so it does not shiver with the body. The size stays.
    bool FollowBody(const core::Matrix& turn, const core::Point3& move) noexcept;

    // Where the ball comes from. A thing with children has it from them, whatever is said here: a ball that is set by
    // hand lasts until the next pass. The parents follow in the next pass.
    void SetBall(const Ball& own) noexcept;     // In the space of the thing. It goes along with the thing.
    void SetWorldBall(const Ball& to) noexcept; // As it is, until another one is set.
    // For what turns to the camera: the ball of the children is made larger, around the place of the thing itself, so
    // that it holds them however they are turned.
    void SetBallAroundPlace(bool to) noexcept;

    // Empty when it has none. No name and an empty one are the same.
    const char* Name() const noexcept { return name ? name->Get() : ""; }
    void SetName(const char* to) { SetName(Text::Make(to)); }
    void SetName(Held<const Text> to) noexcept { name = std::move(to); }
    const Text* NameText() const noexcept { return name.Get(); }

    // A thing with something to draw is a shape, and any other one a group.
    const Drawn* Draws() const noexcept { return drawn.Get(); }
    void SetDrawn(Held<const Drawn> to) noexcept;

    Watcher* Watches() const noexcept { return watcher.Get(); }
    void SetWatcher(Held<Watcher> to) noexcept { watcher = std::move(to); }

    // What bends the shape. Its ball is then that of the balls of `pulls`, each where its bone stands in the world,
    // joined in this order. A bone that comes later in the walk counts there with its place of the pass before. No
    // bones: not bent any more.
    void SetBones(Held<const Pulls> pulls, core::Set<Link> bones);
    const core::Set<Link>& Bones() const noexcept { return bones; }
    const Pulls* BonePulls() const noexcept { return pulls.Get(); }

    // False, and nothing changes: there is one of that name already, or no name.
    bool AddExtra(const char* name, Held<Extra> extra);
    Extra* FindExtra(const char* name) const noexcept; // To the letter.
    Held<Extra> RemoveExtra(const char* name) noexcept;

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
    bool ShowsOne() const noexcept { return Has(ONE_CHILD); }
    std::uint32_t Shown() const noexcept { return shown; } // NOWHERE: none, or all.
    bool Shows(std::uint32_t at) const noexcept { return !Has(ONE_CHILD) || at == shown; }

    void Add(Held<Mover> mover) noexcept;
    void Remove(const Mover& mover) noexcept;
    std::uint32_t Movers() const noexcept { return movers.Size(); }
    Mover& MoverAt(std::uint32_t at) const noexcept { return *movers[at].mover; }
    // It, or all of them, get a turn in the next pass, whatever they said before. In a pass: in this one, when it did
    // not come by yet.
    void Wake(const Mover& mover) noexcept;
    void Wake() noexcept;
    // Whether a pass has anything to do here or below.
    bool Waits() const noexcept;

    void Hold() noexcept { holders.Add(); }
    void LetGo() noexcept;

private:
    friend class Link;
    friend class Copies;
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
    enum class From : std::uint8_t // For a thing without children.
    {
        Own,
        World
    };
    struct Kept
    {
        Held<const Text> name;
        Held<Extra> extra;
    };
    struct Working
    {
        Held<Mover> mover;
        bool isAwake;
    };

    Thing() = default;
    ~Thing();

    bool Has(std::uint8_t mark) const noexcept { return (marks & mark) != 0; }
    void Put(std::uint8_t mark) noexcept { marks = static_cast<std::uint8_t>(marks | mark); }
    void Drop(std::uint8_t mark) noexcept { marks = static_cast<std::uint8_t>(marks & ~mark); }

    bool ChildWaits(std::uint32_t at) const noexcept;
    void SetChildWaits(std::uint32_t at, bool to) noexcept;
    std::uint32_t NextThatWaits(std::uint32_t from) const noexcept;
    void TellParents() noexcept;
    void MakeRow(std::uint32_t size) noexcept;
    void MoveChildren() noexcept;
    bool CanTake(const Held<Thing>& child) const noexcept;
    std::uint32_t PutAt(std::uint32_t at, Held<Thing> child) noexcept;
    template <typename Ask> void EachMover(Ask ask) noexcept;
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
    Held<const Text> name;
    Held<const Drawn> drawn;
    Held<Watcher> watcher;
    Held<const Pulls> pulls;
    core::Set<Link> bones;
    core::Set<Kept> extras;
    Held<Link::Mark> links; // Of the links to this thing, from the first one on.
    core::Array<Held<Thing>> row;
    core::Set<std::uint64_t> waiting; // A bit for each number of the row.
    core::Set<Working> movers;
    std::uint32_t waitingBelow = 0; // Bits that are on.
    std::uint32_t shown = NOWHERE;
    std::uint32_t next = 0; // During a pass: the first number that was not looked at.
    std::uint8_t marks = PLACE_OLD;
    From from = From::Own;
    bool isAroundPlace = false;
};
} // namespace scene
} // namespace septim

#endif
