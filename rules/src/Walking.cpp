#include "septim/rules/Walking.h"

#include "Sums.h"

namespace septim::rules
{
namespace
{
// From `least` at 0 to `most` at 100, and on beyond that.
float Between(float least, float most, int value) { return least + (most - least) * static_cast<float>(value) / 100; }
float NotBelowNothing(int value) { return static_cast<float>(value > 0 ? value : 0); }
} // namespace

float WornWeightOf(float weight, Armour kind, Step step, const Settings& settings)
{
    const WalkSettings& s = settings.walk;
    float share = 1;
    if (kind == Armour::Heavy && step >= Step::Expert)
        share = step == Step::Master ? s.heavyArmourMaster : s.heavyArmourExpert;
    else if (kind == Armour::Light && step >= Step::Expert)
        share = s.lightArmourExpert;
    return Out(weight * share);
}
float WornWeight(float worn, float load, float carried) { return Out(AtLeast(worn + (load - carried), 0)); }

float MostLoad(int strength, const Settings& settings)
{
    return Out(AtLeast(settings.walk.loadOfStrength * static_cast<float>(strength), 0));
}
bool IsTooHeavy(float load, int strength, const Settings& settings) { return Cut(load) > MostLoad(strength, settings); }
float LoadOfOthers(float thingsWeigh, int strength, const Settings& settings)
{
    return Out(std::min(AtLeast(thingsWeigh, 0), MostLoad(strength, settings)));
}

float WalkingSpeed(const Walker& walker, const Settings& settings)
{
    const WalkSettings& s = settings.walk;
    const float worn = Held(walker.worn, s.leastWeight, s.mostWeight);
    const float hindrance = walker.drawn ? s.drawnWeapon : s.noDrawnWeapon;
    float speed = (1 - Part(worn, s.mostWeight) * hindrance) *
                  (s.slowest + (s.fastest - s.slowest) * NotBelowNothing(walker.speed) / 100);
    if (!walker.drawn)
        speed *= s.emptyHands;
    if (walker.sneaks)
        speed *= s.sneaking;
    return Out(AtLeast(speed, 0));
}
float RunningSpeed(const Walker& walker, const Settings& settings)
{
    const WalkSettings& s = settings.walk;
    const float times = s.running + s.runningAthletics * static_cast<float>(walker.athletics) / 100;
    return Out(AtLeast(WalkingSpeed(walker, settings) * times, 0));
}
float CreatureSpeed(int speed, float worn, const Settings& settings)
{
    const WalkSettings& s = settings.walk;
    return Out(AtLeast(
        (1 - Part(worn, s.mostWeight) * s.drawnWeapon) * Between(s.creatureSlowest, s.creatureFastest, speed), 0));
}
float SwimmingSpeed(const Walker& walker, float bonus, bool fast, const Settings& settings)
{
    const WalkSettings& s = settings.walk;
    Walker upright = walker;
    upright.sneaks = false;
    const float onLand = fast ? RunningSpeed(upright, settings) : WalkingSpeed(upright, settings);
    const float share = fast ? s.swimFast : s.swimSlowly;
    const float more = fast ? s.swimFastAthletics : s.swimSlowlyAthletics;
    return Out(AtLeast(onLand * (1 + bonus / 100) * (share + more * static_cast<float>(walker.athletics) / 100), 0));
}
float FlyingSpeed(int speed, float worn, const Settings& settings)
{
    const WalkSettings& s = settings.walk;
    return Out(AtLeast(Between(s.flyingSlowest, s.flyingFastest, speed) * (1 - s.drawnWeapon * worn), 0));
}
float FollowingSpeed(float own, float inFront, float distance, const Settings& settings)
{
    const WalkSettings& s = settings.walk;
    float most = inFront;
    if (distance < s.followNear)
    {
        most = inFront - s.followSlower;
        if (!(most > 0))
            return Out(own);
    }
    return Out(std::min(own, most));
}
float FarAwaySpeed(float walking, bool farthest, const Settings& settings)
{
    return Out(farthest ? walking * settings.walk.farthest : walking);
}

float AnimationRate(float asked, float ownForward, const Settings& settings)
{
    if (!(asked >= settings.walk.leastAsked))
        return 0;
    // One that leads nowhere is played as it is.
    return ownForward > 0 ? Out(asked / ownForward) : 1;
}
float SpeedInSight(float asked, float ownForward, float own, const Settings& settings)
{
    return Out(AnimationRate(asked, ownForward, settings) * own);
}

float JumpHeight(int acrobatics, const Settings& settings)
{
    return Out(Between(settings.walk.lowestJump, settings.walk.highestJump, acrobatics));
}
float JumpSpeed(float height, float gravity) { return Out(Root(2 * gravity * height)); }
float JumpCost(Step acrobatics, float load, const Settings& settings)
{
    const WalkSettings& s = settings.walk;
    const float cost = s.jumpCost + s.jumpCostLoad * load;
    return Out(acrobatics >= Step::Expert ? cost * s.jumpCostExpert : cost);
}
float JumpSteering(int acrobatics, const Settings& settings)
{
    const WalkSettings& s = settings.walk;
    return Held(s.steering + s.steeringAcrobatics * static_cast<float>(acrobatics) / 100, 0, 1);
}
Leap LeapOf(const JumpWish& wish, const Settings& settings)
{
    if (wish.rides || wish.tooHeavy || wish.inPowerBlow || wish.inDodge)
        return Leap::None;
    if (wish.inBlow && wish.step < Step::Apprentice)
        return Leap::None;
    const bool fromWater = wish.onWater && StepOf(wish.acrobatics, settings) == Step::Master;
    if (!fromWater && (wish.onWater || !(wish.sinceGround <= settings.walk.jumpAfterGround)))
        return Leap::None;
    return wish.blocks && wish.step >= Step::Journeyman ? Leap::Dodge : Leap::Jump;
}

float FallDamage(float seconds, int acrobatics, const Settings& settings)
{
    const WalkSettings& s = settings.walk;
    if (!(seconds >= s.fallTime))
        return 0;
    return Out(AtLeast((s.fallDamageTime * seconds + s.fallDamage) *
                           (s.fallSkill + s.fallSkillAcrobatics * static_cast<float>(acrobatics) / 100),
                       0));
}
float FallDamageOfRider(float damage, const Settings& settings) { return Out(damage * settings.walk.fallRider); }
float FallSeconds(float height, float gravity, const Settings& settings)
{
    if (!(gravity > 0) || !(height > 0))
        return 0;
    return Out(AtLeast(Root(2 * height / gravity) - settings.walk.fallingSpeed / gravity, 0));
}

float BreathSeconds(int endurance, const Settings& settings)
{
    return Out(AtLeast(settings.walk.breath + settings.walk.breathEndurance * static_cast<float>(endurance), 0));
}
bool IsUnderWater(float water, float height, const Settings& settings)
{
    return water > settings.walk.underWater * height;
}
float DrowningDamage(float baseHealth, const Settings& settings)
{
    return Out(AtLeast(settings.walk.drowning * baseHealth, 0));
}
bool MustSurface(float breathLeft, float wayUp, float swimmingSpeed, const Settings& settings)
{
    if (!(swimmingSpeed > 0)) // He will not get there, so he had better begin.
        return wayUp > 0;
    return breathLeft < wayUp / swimmingSpeed + settings.walk.surfaceBefore;
}
} // namespace septim::rules
