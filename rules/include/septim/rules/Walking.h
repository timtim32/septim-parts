// How fast somebody goes, how much he may carry, how high he jumps, what a fall does, and how long he has breath.
// 70 units are a metre. Speeds are units a second and are not rounded. Values are those now, unless it says base.
#ifndef SEPTIM_RULES_WALKING_H
#define SEPTIM_RULES_WALKING_H

#include "septim/rules/Steps.h"

namespace septim::rules
{
// ---- What one wears and carries ----

enum class Armour : unsigned char
{
    None, // Clothes, weapons and all else.
    Light,
    Heavy,
};
// What a worn thing weighs for who walks in it. The step is that of the base skill with this kind of armour.
float WornWeightOf(float weight, Armour kind, Step step, const Settings& settings);

// `worn`: the sum of the above, without arrows. `load` is the value load now and `carried` the weight of all that is
// carried: what is between them comes from magic, and counts as worn.
float WornWeight(float worn, float load, float carried);

float MostLoad(int strength, const Settings& settings);
// Then every speed is 0 and he cannot jump. Somebody other than the player strikes no power blow then.
bool IsTooHeavy(float load, int strength, const Settings& settings);
// For anyone but the player the weight of things counts only up to what he may carry.
float LoadOfOthers(float thingsWeigh, int strength, const Settings& settings);

// ---- Speed ----

struct Walker
{
    int speed = 50;     // 100 is no limit.
    int athletics = 0;  // Neither here.
    float worn = 0;     // From WornWeight.
    bool drawn = false; // The weapon.
    bool sneaks = false;
};
float WalkingSpeed(const Walker& walker, const Settings& settings);
float RunningSpeed(const Walker& walker, const Settings& settings);
// A creature, a horse too, has one number. That it runs faster than it walks comes from its animations.
float CreatureSpeed(int speed, float worn, const Settings& settings);

// In the water. Only for sums, such as how far somebody comes with his breath: what is seen goes at the speed on land.
// So a bonus for swimming changes nothing that one sees: a fault that stays. [measured] `bonus`: of magic, in percent.
float SwimmingSpeed(const Walker& walker, float bonus, bool fast, const Settings& settings);

// In the air. Also only for sums. A fault of the old game that stays: the worn weight is not made a share first, so 2.5
// is enough to stand still.
float FlyingSpeed(int speed, float worn, const Settings& settings);

// Somebody who follows another one, not the player.
float FollowingSpeed(float own, float inFront, float distance, const Settings& settings);

// Somebody who is not near the player always walks.
float FarAwaySpeed(float walking, bool farthest, const Settings& settings);

// How fast an animation is played, and how fast he then goes. `ownForward` is the own speed of the animation forward:
// for a person that of walking or of running, for a creature always that of walking. `own` is the own speed of the
// animation that is played, such as the one sideways, or the running one of a creature.
float AnimationRate(float asked, float ownForward, const Settings& settings);
float SpeedInSight(float asked, float ownForward, float own, const Settings& settings);

// ---- Jumping ----

float JumpHeight(int acrobatics, const Settings& settings);
// Upward, at the start.
float JumpSpeed(float height, float gravity);
// In fatigue. The step is that of the base skill, `load` the share of what he may carry.
float JumpCost(Step acrobatics, float load, const Settings& settings);
// How much of the speed the wanted direction takes over in each 1/60 s in the air, 0 to 1.
float JumpSteering(int acrobatics, const Settings& settings);

struct JumpWish
{
    int acrobatics = 0;       // Now.
    Step step = Step::Novice; // Of the base skill.
    bool rides = false, tooHeavy = false;
    bool inPowerBlow = false, inDodge = false, inBlow = false;
    bool blocks = false;   // Holds the block up.
    bool onWater = false;  // At the surface.
    float sinceGround = 0; // Seconds without anything under him.
};
enum class Leap : unsigned char
{
    None,
    Jump,
    Dodge,
};
// What comes of it when the player asks for a jump.
Leap LeapOf(const JumpWish& wish, const Settings& settings);

// ---- Falling ----

// `seconds`: how long he fell at Settings::walk.fallingSpeed or faster with nothing under him, as `walking` gives it.
// A fault of the old game that stays: acrobatics is made a share twice, so that 100 of it take off 0.8 percent.
// [measured]
// Not for who flies, sits, lies or falls into water. On a horse it is the horse's, with the acrobatics of the rider.
float FallDamage(float seconds, int acrobatics, const Settings& settings);
// Of what the horse gets.
float FallDamageOfRider(float damage, const Settings& settings);
// Those seconds for a fall from rest, for who does not have them from `walking`.
float FallSeconds(float height, float gravity, const Settings& settings);

// ---- Breath ----

float BreathSeconds(int endurance, const Settings& settings);
// `water` stands this high over his feet.
bool IsUnderWater(float water, float height, const Settings& settings);
// Health a second, when the breath is gone.
float DrowningDamage(float baseHealth, const Settings& settings);
// Anyone but the player goes up in time.
bool MustSurface(float breathLeft, float wayUp, float swimmingSpeed, const Settings& settings);

} // namespace septim::rules

#endif
