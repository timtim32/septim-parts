#include "septim/controls/Holds.h"

#include "Sums.h"

namespace septim::controls
{
bool StrongStrikeAllowed(const Striker& he, const Settings& settings) noexcept
{
    return he.kind == WeaponKind::Hand && !he.tooHeavy && !he.swims &&
           (!he.inAir || he.acrobatics >= settings.strongFromAir);
}

StrikeNow StrikeKey::Go(const Answer& use, const Striker& he, bool mayStrike, double seconds,
                        const Settings& settings) noexcept
{
    StrikeNow now;
    released = stopped && (released || use.letGo || use.pressed); // A new press: he let go when nobody asked.
    if (!mayStrike)
    {
        const bool again = drawn || stopped, free = released || use.letGo;
        *this = {};
        stopped = again;
        released = free;
        return now;
    }
    // Let go; also when he pressed again within the same picture.
    if (!use.down || (use.letGo && use.pressed))
    {
        if (drawn)
        {
            now.does = use.letGo ? Does::LetsGo : Does::TakesArrowOff;
            stopped = !use.letGo;
        }
        else if (use.dropped && waits)
            now.does = Does::StopsStrike;
        if (use.dropped)
            next = Next::None;
        drawn = runs = waits = holdsOn = false;
    }
    if (stopped)
    {
        if (!released || he.striking)
            return now;
        stopped = released = false;
    }
    if (he.weapon != Weapon::Out)
    {
        next = Next::None;
        drawn = runs = waits = false;
        holdsOn = use.down;
        if (use.pressed && he.weapon == Weapon::Away)
            now.does = Does::TakesOut;
        return now;
    }
    if (drawn || now.does != Does::Nothing)
        return now;
    if (he.kind == WeaponKind::Bow) // It asks whether he holds, whenever he pressed. A tap in between is lost.
    {
        next = Next::None;
        runs = waits = holdsOn = false;
        if (use.down && !he.striking && he.arrows)
        {
            now.does = Does::Draws;
            drawn = true;
        }
        return now;
    }

    bool inPlace = false, onceMore = false;
    if (use.pressed)
    {
        runs = waits = holdsOn = false;
        onceMore = next != Next::None && !he.striking && !he.sneaks; // The kept one begins now, so this one is kept.
        if (next == Next::None && !(he.striking && he.sneaks))
            next = Next::Ordinary;
    }
    else if (holdsOn && !he.striking)
    {
        holdsOn = false;
        runs = true;
        held = 0;
    }
    else if (runs)
    {
        held += Seconds(seconds);
        waits = waits && held < settings.strikeWaits;
        if (held > settings.strongStrikeAfter)
        {
            runs = waits = false;
            if (StrongStrikeAllowed(he, settings))
            {
                next = Next::Strong;
                inPlace = settings.strikeRunsOn != 0 && !he.pastHit;
            }
        }
    }

    if (next != Next::None && (!he.striking || inPlace))
    {
        const bool strong = next == Next::Strong;
        next = onceMore ? Next::Ordinary : Next::None;
        if (!strong)
        {
            now.does = Does::Strikes;
            runs = use.down && he.kind == WeaponKind::Hand;
            held = 0;
            waits = runs && settings.strikeWaits > 0;
        }
        else if (StrongStrikeAllowed(he, settings))
        {
            now.does = Does::StrikesHard;
            holdsOn = use.down && !onceMore;
        }
    }
    waits = waits && settings.strikeRunsOn == 0;
    now.waits = waits;
    return now;
}

ViewKey::Outcome ViewKey::Go(const Answer& view, double seconds, const Settings& settings) noexcept
{
    const auto isLong = [&] { return held >= settings.aroundAfter; };
    Outcome now;
    if (down && (!view.down || (view.letGo && view.pressed)))
    {
        now.otherView = view.letGo && !isLong();
        down = false;
    }
    if (view.pressed && !down)
    {
        down = view.down;
        held = 0;
    }
    else if (down)
        held += Seconds(seconds);
    now.around = down && isLong();
    return now;
}

bool CastKey::Go(const Answer& cast, bool can) noexcept
{
    if (!cast.down || cast.pressed)
        waits = false;
    return cast.down && !waits && can;
}

bool ZoomKey::Go(const Answer& block, bool arrowOnString) noexcept
{
    zooms = arrowOnString && block.down && (zooms || block.pressed);
    return zooms;
}

bool SneakKey::Go(const Answer& sneak, bool horse, bool paralysed, bool heldByScript) noexcept
{
    const bool back = sneak.takenBack && turned;
    if (!sneak.down)
        turned = false;
    if (!sneak.pressed)
        return back;
    turned = !horse && !paralysed && !heldByScript;
    return turned != back; // Both at once: he stays as he is.
}

QuickNow QuickKeys(const Controls& controls, const Now& now) noexcept
{
    QuickNow quick;
    for (int i = 0; i < 8; ++i)
    {
        const Answer one = AskNow(controls, static_cast<Action>(QUICK_1 + i), now);
        if (one.down && quick.shows < 0)
            quick.shows = i;
        if (one.letGo && quick.uses < 0)
            quick.uses = i;
    }
    return quick;
}
} // namespace septim::controls
