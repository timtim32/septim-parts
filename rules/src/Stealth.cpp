#include "septim/rules/Stealth.h"

#include "Sums.h"

namespace septim::rules
{
int Tumblers(int lock, const Settings& settings)
{
    int tumblers = 1;
    for (const float most : settings.stealth.lockLevels)
        tumblers += static_cast<float>(lock) > most ? 1 : 0;
    return tumblers;
}
bool NeedsKey(int lock, const Settings& settings) { return static_cast<float>(lock) > settings.stealth.lockNeedsKey; }
float LockChance(int security, int tumblersOpen, const Settings& settings)
{
    const StealthSettings& s = settings.stealth;
    const float one = (s.lock + Held(static_cast<float>(security), 0, 100) * s.lockSecurity) / 100;
    return Out(Power(one, static_cast<float>(tumblersOpen)) * 100 + s.lockOffset);
}
bool LockOpens(float chance, int dice) { return static_cast<float>(dice) / 100 < chance; }

int PocketChance(float sneakOfThief, float sneakOfVictim, float value, const Settings& settings)
{
    const StealthSettings& s = settings.stealth;
    const float chance = (s.pocketThief + s.pocketThiefSkill * sneakOfThief) +
                         (s.pocketVictim + s.pocketVictimSkill * sneakOfVictim) +
                         (s.pocketValue + s.pocketValueMore * value);
    return Whole(Held(Cut(chance), s.pocketLeast, s.pocketMost));
}
bool PocketPicked(int chance, int dice) { return dice < chance; }

namespace
{
// Before it is cut, and without a theft.
float Sum(const Look& look, const StealthSettings& s)
{
    if (look.invisible || look.chameleon >= 100)
        return s.seenInvisible;
    const float reach = look.outside ? s.reach * s.reachOutside : s.reach;
    if (!(look.distance <= reach) && !look.attacks)
        return 0;
    // Below 0 from beyond the reach. Then there is neither sound nor light.
    const float share = Out(std::min(Part(reach - look.distance, reach), 1.0f));
    const float near = AtLeast(share, 0);
    const bool sneaks = look.sneaks && !look.fightEachOther;

    float steps = 0;
    if (look.moves && !(sneaks && look.step >= Step::Expert))
    {
        steps = s.steps + s.stepsBoots * (sneaks && look.step >= Step::Journeyman ? 0 : look.boots);
        if (look.runs)
            steps *= s.stepsRunning;
    }
    float sound = (steps + (look.fights ? s.soundOfFight : 0)) * near * s.sound;
    if (!look.freeSight)
        sound *= s.soundThroughWalls;
    if (look.watcherInDeepWater)
        sound = 0;

    float light = 0;
    if (look.watcherSleeps)
        light = s.lightOfSleep;
    else if (look.freeSight)
    {
        const float on = Held(look.watcherHasNightEye ? look.light * s.nightEye : look.light, 0, 100);
        light = AtLeast((on + s.lightLess) * near * (100 - Held(look.watcherBlind, 0, 100)) / 100 *
                            (100 - Held(look.chameleon, 0, 100)) / 100 * s.light,
                        0);
        if (look.watcherInDeepWater)
            light *= s.lightInWater;
    }

    const float skill = (share * Cut(look.watcherSneak) - (sneaks ? Cut(look.sneak) : 0)) * s.skill;
    return s.seen + sound + light + skill + (look.attacks ? s.seenAttack : 0);
}
} // namespace

int Seen(const Look& look, const Settings& settings)
{
    const StealthSettings& s = settings.stealth;
    float seen = Sum(look, s);
    if (look.stole > 0 && look.distance <= s.theftNear)
        seen += s.theft * look.stole;
    return seen > 0 && seen < 1 ? 1 : Whole(seen);
}
} // namespace septim::rules
