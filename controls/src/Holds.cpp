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
    if (!mayStrike)
    {
        *this = {};
        return now;
    }
    // Let go; also when he pressed again within the same picture.
    if (!use.down || (use.letGo && use.pressed))
    {
        if (drawn)
            now.does = use.letGo ? Does::LetsGo : Does::TakesArrowOff;
        else if (use.dropped && runs && strike && settings.strikeRunsOn == 0)
            now.does = Does::StopsStrike;
        if (use.dropped)
            kept = false;
        drawn = runs = strike = afterOut = false;
    }
    if (he.weapon != Weapon::Out)
    {
        kept = drawn = runs = strike = false;
        if (use.pressed)
        {
            if (he.weapon == Weapon::Away)
                now.does = Does::TakesOut;
            afterOut = true;
        }
        return now;
    }

    const bool begins = kept && !he.striking;
    if (begins || (use.pressed && !drawn && now.does == Does::Nothing))
    {
        if (!begins && (he.striking || strike))
            kept = !he.sneaks;
        else
        {
            kept = begins && use.pressed && !he.sneaks;
            afterOut = false;
            if (he.kind != WeaponKind::Bow)
                now.does = Does::Strikes;
            else if (use.down)
            {
                now.does = Does::Draws;
                drawn = true;
            }
            strike = runs = use.down && he.kind == WeaponKind::Hand;
            held = 0;
            now.waits = strike && settings.strikeRunsOn == 0;
            return now;
        }
    }
    else if (use.pressed && !drawn && !he.sneaks) // He let an arrow go and pressed again within this picture.
        kept = true;

    if (afterOut && !runs)
    {
        runs = true; // From the picture on in which the weapon is out.
        held = 0;
    }
    else if (runs)
    {
        held += Seconds(seconds);
        if (held > settings.strongStrikeAfter)
        {
            if (StrongStrikeAllowed(he, settings))
                now.does = Does::StrikesHard;
            runs = strike = afterOut = false;
        }
    }
    now.waits = runs && strike && settings.strikeRunsOn == 0;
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
