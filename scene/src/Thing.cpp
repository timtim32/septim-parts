#include "septim/scene/Thing.h"

#include <cmath>

namespace septim
{
namespace scene
{
namespace
{
constexpr std::uint32_t BITS = 64;

// The number of the lowest bit that is on. There must be one.
std::uint32_t Lowest(std::uint64_t bits)
{
    std::uint32_t n = 0;
    for (std::uint32_t half = BITS / 2; half > 0; half /= 2)
        if ((bits & ((std::uint64_t{1} << half) - 1)) == 0)
        {
            bits >>= half;
            n += half;
        }
    return n;
}

bool operator==(const Ball& a, const Ball& b) { return a.middle == b.middle && a.radius == b.radius; }
} // namespace

Held<Thing> Thing::Make() { return Held<Thing>(new Thing()); }

// One after another, without calls in calls: things that end stand in a row by way of `parent`.
void Thing::LetGo() noexcept
{
    if (!holders.Drop())
        return;
    Thing* ending = this;
    while (ending != nullptr)
    {
        Thing* const thing = ending;
        ending = thing->parent;
        while (thing->row.Size() > 0)
        {
            Held<Thing> held = thing->row.RemoveEnd();
            Thing* const child = held.Release();
            if (child == nullptr)
                continue;
            child->parent = nullptr;
            child->Put(PLACE_OLD);
            if (child->holders.Drop())
            {
                child->parent = ending;
                ending = child;
            }
        }
        delete thing;
    }
}

// Who waits.

bool Thing::Waits() const noexcept
{
    return Has(PLACE_OLD | BALL_OLD | BALL_NEWS | AWAKE) || (Has(ONE_CHILD) ? ChildWaits(shown) : waitingBelow > 0);
}

bool Thing::ChildWaits(std::uint32_t at) const noexcept
{
    return at < row.Size() && (waiting[at / BITS] >> (at % BITS) & 1) != 0;
}

void Thing::SetChildWaits(std::uint32_t at, bool to) noexcept
{
    std::uint64_t& bits = waiting[at / BITS];
    const std::uint64_t bit = std::uint64_t{1} << (at % BITS);
    if (((bits & bit) != 0) == to)
        return;
    bits ^= bit;
    waitingBelow += to ? 1U : ~0U;
}

std::uint32_t Thing::NextThatWaits(std::uint32_t at) const noexcept
{
    if (Has(ONE_CHILD))
        return at <= shown && ChildWaits(shown) ? shown : NOWHERE;
    if (waitingBelow == 0 || at >= row.Size())
        return NOWHERE;
    std::uint32_t word = at / BITS;
    std::uint64_t bits = waiting[word] & (~std::uint64_t{0} << (at % BITS));
    while (bits == 0)
    {
        if (++word * BITS >= row.Size())
            return NOWHERE;
        bits = waiting[word];
    }
    return word * BITS + Lowest(bits);
}

// Where a bit is on, everything above knows already. A child that is not shown does not make its parent wait.
void Thing::TellParents() noexcept
{
    for (Thing* t = this; t->parent != nullptr && t->Waits(); t = t->parent)
    {
        if (t->parent->ChildWaits(t->number))
            return;
        t->parent->SetChildWaits(t->number, true);
    }
}

void Thing::MoveChildren() noexcept
{
    for (std::uint32_t i = 0; i < row.Size(); ++i)
        if (Thing* const child = row[i].Get())
        {
            child->Put(PLACE_OLD);
            SetChildWaits(i, true);
        }
    if (from == From::Own)
        Put(BALL_OLD);
}

// Places and balls.

void Thing::SetPlace(const Placement& to) noexcept
{
    Placement good = to;
    good.size = std::fabs(good.size);
    if (good == place)
        return;
    place = good;
    Put(PLACE_OLD);
    TellParents();
}

void Thing::ReplaceWorldPlace(const Placement& to) noexcept
{
    if (to != world)
    {
        world = to;
        if (!Has(PLACING))
            MoveChildren();
    }
    Put(PLACE_OLD);
    TellParents();
}

void Thing::SetBall(const Ball& to) noexcept
{
    if (from == From::Own && own == to)
        return;
    from = From::Own;
    own = to;
    Put(BALL_OLD);
    TellParents();
}

void Thing::SetWorldBall(const Ball& to) noexcept
{
    from = From::World;
    if (ball == to)
        return;
    ball = to;
    Put(BALL_NEWS);
    TellParents();
}

void Thing::SetBallFromChildren() noexcept
{
    if (from == From::Children)
        return;
    from = From::Children;
    Put(BALL_OLD);
    TellParents();
}

void Thing::MakeBall() noexcept
{
    Drop(BALL_OLD);
    Ball made{ball.middle, 0};
    if (from == From::World)
        return;
    if (from == From::Own)
        made = world * own;
    else if (Has(ONE_CHILD))
    {
        const Thing* const child = Child(shown);
        if (child == nullptr)
            return;
        made = child->ball;
    }
    else
        for (const Held<Thing>& child : row)
            if (child && child->ball.radius != 0)
                made = made.radius != 0 ? core::Join(made, child->ball) : child->ball;
    if (made == ball)
        return;
    ball = made;
    Put(BALL_NEWS);
}

// Children.

bool Thing::CanTake(const Held<Thing>& child) const noexcept
{
    if (!child || child->Has(PASSING))
        return false;
    for (const Thing* t = this; t != nullptr; t = t->parent)
        if (t == child.Get())
            return false;
    return true;
}

// The child hangs nowhere, and the place is empty.
std::uint32_t Thing::PutAt(std::uint32_t at, Held<Thing> child) noexcept
{
    Thing& t = *child;
    row.SetAtGrow(at, std::move(child));
    while (waiting.Size() * std::uint64_t{BITS} < row.Size())
        waiting.Add(0);
    t.parent = this;
    t.number = at;
    t.Put(PLACE_OLD);
    SetChildWaits(at, true);
    Put(BALL_OLD);
    TellParents();
    return at;
}

std::uint32_t Thing::Hang(Held<Thing> child) noexcept
{
    if (!CanTake(child))
        return NOWHERE;
    child->TakeOut();
    return PutAt(row.Size(), std::move(child));
}

std::uint32_t Thing::HangInFirstHole(Held<Thing> child) noexcept
{
    if (!CanTake(child))
        return NOWHERE;
    child->TakeOut();
    return PutAt(row.Filled() < row.Size() ? row.Find(Held<Thing>()) : row.Size(), std::move(child));
}

std::uint32_t Thing::HangAt(std::uint32_t at, Held<Thing> child) noexcept
{
    const Thing* const there = Child(at);
    if (at == NOWHERE || !CanTake(child) || (there != nullptr && there->Has(PASSING)))
        return NOWHERE;
    if (there == child.Get())
        return at;
    child->TakeOut();
    TakeOut(at);
    return PutAt(at, std::move(child));
}

Held<Thing> Thing::TakeOut(std::uint32_t at) noexcept
{
    Thing* const child = Child(at);
    if (child == nullptr || child->Has(PASSING))
        return {};
    SetChildWaits(at, false);
    child->parent = nullptr;
    child->Put(PLACE_OLD);
    Put(BALL_OLD);
    TellParents();
    return row.RemoveAt(at);
}

void Thing::CloseHoles() noexcept
{
    if (row.Filled() == row.Size())
        return;
    // Each bit goes along with its child. The new number is never above the old one.
    std::uint32_t to = 0;
    for (std::uint32_t i = 0; i < row.Size(); ++i)
        if (Thing* const child = row[i].Get())
        {
            const bool waits = ChildWaits(i);
            SetChildWaits(i, false);
            SetChildWaits(to, waits);
            if (i == shown)
                shown = to;
            child->number = to++;
        }
    row.Compact();
    Put(BALL_OLD);
    TellParents();
}

void Thing::ShowOnly(std::uint32_t at) noexcept
{
    if (Has(ONE_CHILD) && shown == at)
        return;
    shown = at;
    Put(ONE_CHILD | BALL_OLD);
    TellParents();
}

void Thing::ShowAll() noexcept
{
    if (!Has(ONE_CHILD))
        return;
    shown = NOWHERE;
    Drop(ONE_CHILD);
    Put(BALL_OLD);
    TellParents();
}

// Movers.

void Thing::Add(Held<Mover> mover) noexcept
{
    if (!mover)
        return;
    movers.Add(std::move(mover));
    Wake();
}

void Thing::Remove(const Mover& mover) noexcept
{
    for (std::uint32_t i = 0; i < movers.Size(); ++i)
        if (movers[i].Get() == &mover)
        {
            const Held<Mover> old = movers.RemoveAtInOrder(i);
            return;
        }
}

void Thing::Wake() noexcept
{
    Put(AWAKE);
    TellParents();
}

// The pass.

// All that comes before the children. False when the branch is left out.
bool Thing::Begin(const Pass& pass) noexcept
{
    // A mover may add and remove movers, also itself.
    const auto each = [this](auto&& ask)
    {
        for (std::uint32_t i = 0; i < movers.Size();)
        {
            const Held<Mover> mover = movers[i];
            ask(*mover);
            if (i < movers.Size() && movers[i] == mover)
                ++i;
        }
    };
    if (pass.time != 0)
    {
        bool isOut = false;
        each([&](Mover& m) { isOut = isOut || m.LeavesOut(*this, pass); });
        if (isOut)
            return false;
    }
    Put(PASSING);
    next = 0;
    if (pass.moves && Has(AWAKE))
    {
        Drop(AWAKE);
        bool again = false;
        each([&](Mover& m) { again = m.Move(*this, pass) || again; });
        if (again)
            Put(AWAKE);
    }
    const Placement before = world;
    if (Has(PLACE_OLD))
    {
        Drop(PLACE_OLD);
        const Placement now = parent != nullptr ? parent->world * place : place;
        if (now != world)
            world = now;
    }
    if (movers.Size() > 0)
    {
        Put(PLACING);
        bool again = false;
        each([&](Mover& m) { again = m.Placed(*this, pass) || again; });
        Drop(PLACING);
        if (again)
            Put(AWAKE);
    }
    if (world != before)
        MoveChildren();
    return true;
}

void Update(Thing& top, const Pass& pass) noexcept
{
    if (top.Has(Thing::PASSING))
        return;
    const Held<Thing> held(&top); // A mover may let go of it.
    if (top.Waits() && top.Begin(pass))
        for (Thing* t = &top;;)
        {
            const std::uint32_t at = t->NextThatWaits(t->next);
            if (at != NOWHERE)
            {
                t->next = at + 1;
                Thing& child = *t->row[at];
                if (child.Begin(pass))
                    t = &child;
                continue;
            }
            if (t->Has(Thing::BALL_OLD))
                t->MakeBall();
            t->Drop(Thing::PASSING);
            if (t == &top)
                break;
            Thing& parent = *t->parent;
            if (t->Has(Thing::BALL_NEWS))
                parent.Put(Thing::BALL_OLD);
            t->Drop(Thing::BALL_NEWS);
            parent.SetChildWaits(t->number, t->Waits());
            t = &parent;
        }
    // The balls above. What is being passed over does this by itself when it is ready.
    for (Thing* t = &top; !t->Has(Thing::PASSING); t = t->parent)
    {
        if (t->Has(Thing::BALL_OLD) && t != &top)
            t->MakeBall();
        const bool hasNews = t->Has(Thing::BALL_NEWS);
        t->Drop(Thing::BALL_NEWS);
        if (t->parent == nullptr)
            break;
        if (hasNews)
            t->parent->Put(Thing::BALL_OLD);
        t->parent->SetChildWaits(t->number, t->Waits());
    }
}
} // namespace scene
} // namespace septim
