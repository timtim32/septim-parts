// The numbers that the rules count with. Every one can be handed in: the game has a name for most of them, and a mod
// may change each. The values here are those that the game wrote out itself. [measured]
//
//     Settings settings;
//     for (const auto& [name, value] : playersFiles)
//         Set(settings, name, value); // False for a name that these rules do not use.
#ifndef SEPTIM_RULES_SETTINGS_H
#define SEPTIM_RULES_SETTINGS_H

#include <array>
#include <cstddef>
#include <string_view>

namespace septim::rules
{
struct WalkSettings
{
    float leastWeight = 0, mostWeight = 150;        // Of what one wears, as far as it slows a person down.
    float drawnWeapon = 0.4f, noDrawnWeapon = 0.3f; // How much the weight hinders.
    float emptyHands = 1.1f;
    float slowest = 90, fastest = 130; // With speed 0 and 100.
    float sneaking = 0.6f;
    float running = 3, runningAthletics = 1;
    float creatureSlowest = 5, creatureFastest = 300;
    float flyingSlowest = 5, flyingFastest = 300;
    float swimSlowly = 0.5f, swimSlowlyAthletics = 0.02f;
    float swimFast = 0.5f, swimFastAthletics = 0.1f;
    float farthest = 2;                                    // How much faster the farthest ones go.
    float heavyArmourExpert = 0.5f, heavyArmourMaster = 0; // Which part of its weight still counts.
    float lightArmourExpert = 0;
    float loadOfStrength = 5;

    float lowestJump = 64, highestJump = 164;
    float jumpCost = 30, jumpCostLoad = 0, jumpCostExpert = 0.5f;
    float steering = 0, steeringAcrobatics = 0.3f;

    float fallingSpeed = 600; // From here on the time of a fall counts.
    float fallTime = 0.2f;    // Less than this does nothing.
    float fallDamage = 0, fallDamageTime = 80;
    float fallSkill = 1.25f, fallSkillAcrobatics = -0.01f;
    float fallRider = 0;

    float breath = 4, breathEndurance = 0.3f;
    float drowning = 0.2f; // Of the base health, each second.

    // The page gives no name of the game for these.
    float leastAsked = 1;                      // Slower than this is standing still.
    float followNear = 150, followSlower = 50; // Behind somebody.
    float jumpAfterGround = 0.05f;             // Seconds.
    float underWater = 0.875f;                 // Of the height.
    float surfaceBefore = 1;                   // Seconds of breath to spare.
};

struct StepSettings
{
    float apprentice = 25, journeyman = 50, expert = 75, master = 100;
    float luck = 0.4f, luckBase = -20;
};

struct ValueSettings
{
    float playerHealth = 2, playerMagicka = 1;
    float healthOfAttributes = 0.5f, healthPerLevel = 4; // Of others, by their level.
    float lowLevel = 4, lowLevelHealth = 0.4f;
    float othersMagicka = 1.5f;
    float firstAttribute = 5, secondAttribute = 5;
    float fatigueBack = 10, fatigueBackEndurance = 0;
    float magickaBack = 0.75f, magickaBackWillpower = 0.02f;
    float run = 8, runLoad = 0;
    std::array<float, 5> runOfStep{{1, 0.75f, 0.5f, 0.25f, 0}};
    float drawnBow = 15;
    float tired = 1, tiredShare = 0.5f;

    // The page gives no name of the game for these.
    float magickaMultiplier = 10; // When there is none.
    float attributeOfOtherSkill = 0.2f;
    float mainSkill = 25, otherSkill = 5, otherSkillOfLevel = 0.1f;
    float ownSkill = 5, ownSkillOfLevel = 0.5f;       // In the specialization of the class.
    float secondsOfRest = 3600, secondsOfJourney = 2; // Of an hour.
};

struct SkillSettings
{
    float use = 0.35f, useCurve = 1.5f;
    float useOwn = 0.75f, useMain = 0.75f, useOther = 1.25f;
    float training = 10, trainings = 5;
    float stepsForLevel = 10;
    std::array<float, 10> moreForSteps{{2, 2, 2, 2, 3, 3, 3, 4, 4, 5}}; // For 1 to 10 steps.
    float healthOfLevel = 0.1f;

    // The page gives no name of the game for this.
    float most = 100; // Growing stops here.
};

struct PriceSettings
{
    float buy = 300, buySkill = 9.9f;
    float sell = -20, sellSkill = 5;
    float liking = 1.5f;
    float goldForMaster = 500;
    float haggleMost = 40, haggleCurve = 1, haggle = 0.55f, haggleLiking = 0.5f;
    float likingOfRefusal = -1, likingOfDeal = 0.01f;
    float charge = 0.4f, enchantment = 0.4f, scroll = 0.5f;
    float repair = 0.9f, recharge = 1;
    float hammerArmorer = 1, hammerStrength = 0.1f;
    float hammerBreaks = 30, hammerBreaksSkill = -0.2f, hammerBreaksApprentice = 0.5f;

    // The page gives no name of the game for these.
    float skillFrom = 200;
    float likingMiddle = 50, haggleMiddle = 10;
    float noStrength = 5;        // Of an effect without one.
    float mostCondition = 1.25f; // By an expert.
};

struct StealthSettings
{
    std::array<float, 4> lockLevels{{7, 20, 40, 80}}; // The highest number with 1, 2, 3 and 4 tumblers.
    float lockNeedsKey = 99;                          // Above this.
    float lock = 45, lockSecurity = 0.3f, lockOffset = -4;
    float pocketThief = 40, pocketThiefSkill = 0.6f;
    float pocketVictim = 0, pocketVictimSkill = -0.6f;
    float pocketValue = 0, pocketValueMore = -0.1f;
    float pocketLeast = 5, pocketMost = 85;

    float reach = 1500, reachOutside = 2;
    float steps = 14, stepsBoots = 1, stepsRunning = 1.3f;
    float soundOfFight = 25, sound = 1.6f, soundThroughWalls = 1;
    float lightLess = -5, light = 1.4f, nightEye = 3, lightOfSleep = -10, lightInWater = 0.5f;
    float skill = 0.5f;
    float seen = -25, seenAttack = 100;
    float theft = 1, theftLasts = 1.2f; // The weight of what he has just stolen, and for how many seconds.

    // The page gives no name of the game for these.
    float seenInvisible = -100;
    float theftNear = 900;
};

struct LikingSettings
{
    float personality = 1.5f, personalityBase = 0;
    float othersPersonality = 0.5f, othersPersonalityBase = 0;
    float fame = 0.3f, fameMost = 20;
    float infamyResponsibility = 0.02f, infamy = -0.3f, infamyMost = 20;
    float bountyResponsibility = 0.02f, bountyBase = -1, bounty = -0.003f, bountyMost = 20;
    float race = 1;
    float groupBase = 1, group = 1;
    float weaponDrawn = -10, ill = -10;

    float talkCurve = 1.3f, talk = 0.3f;
    float loves = 100, likes = 50, dislikes = -50, hates = -150, hatesExpert = -100;

    float bribeLevel = 0.1f, bribeSpeechcraft = 0.03f, bribeCostCurve = 1.5f, bribeMost = 10000;
    float bribeScale = 1, bribeCurve = 0.75f;

    float alarm = 2;
    float stealGold = 0.5f, stealLiking = -0.5f;
    float pocketGold = 25, pocketLiking = -25;
    float trespassGold = 5, trespassLiking = -20;
    float attackGold = 40, attackLiking = -10;
    float horseGold = 250;
    float murderGold = 1000, murderLiking = -50;

    float fightBase = -55, fightAggression = 1;
    float fightLikingBase = 50, fightLiking = -1;
    float fightDistanceBase = 1, fightDistance = -0.005f;
    float fightFriendBase = -25, fightFriend = 1;

    // The page gives no name of the game for these.
    float bribeOfMaster = 0.5f;
};

struct BlowSettings
{
    float weapon = 0.5f, condition = 0.5f, conditionMore = 0.5f;
    float skill = 0.2f, skillMore = 1.5f;
    float strength = 0.75f, strengthMore = 0.5f;
    float power = 2.5f, powerStanding = 3, powerSideways = 2.5f, powerBack = 2.5f, powerForward = 2.5f;

    float handStrength = 0, handStrengthMore = 0.75f;
    float handSkill = 0, handSkillMore = 1;
    float handLeast = 1, handMost = 15;
    float handFatigue = 1, handFatigueMore = 0.5f;

    float armour = 0.35f, armourMost = 1;
    float armourCondition = 0, armourConditionMore = 1;
    float ratingMost = 85;
    float lightMaster = 1.5f, lightMasterFrom = 5;

    float block = 0, blockSkill = 1, blockWeapon = 0.5f, blockHands = 0.25f, blockMost = 0.75f;
    float blockCostSkill = 20, blockCostSkillMore = 0, blockCost = 0, blockCostShare = 1;

    float sneakNovice = 4, sneakApprentice = 6, sneakBowNovice = 2, sneakBowApprentice = 3;
    float weaponWear = 0.06f, armourWear = 9;
    float difficulty = 5;
    std::array<float, 6> pieces{{10, 25, 15, 10, 10, 30}}; // Of 100, in the order of Piece.
    float wearNovice = 1.5f, wearJourneyman = 0.5f;        // Of light armour.
    float heavyWearNovice = 1.5f, heavyWearJourneyman = 0.5f;

    float stagger = 0, staggerDamage = 0.3f, staggerAgility = 0, staggerAgilityMore = 1, staggerMost = 0.3f;
    float thrownDown = 5, stiff = 5;
    float push = 50, pushDamage = 10, pushAgility = 1, pushAgilityMore = -0.008f, pushMost = 512, pushTime = 1;

    float reach = 128, reachHands = 0.6f;
    float effort = 7, effortWeight = 0.1f, effortPower = 5, effortShot = 5;
    float arrowSpeed = 1500, arrowWeak = 0.01f;
    float arrowFalls = 0.3f, arrowFallsSkill = 0.002f, arrowFallsWeak = 1.75f;
};

struct Settings
{
    WalkSettings walk;
    StepSettings steps;
    ValueSettings values;
    SkillSettings skills;
    PriceSettings prices;
    StealthSettings stealth;
    LikingSettings liking;
    BlowSettings blows;
};

// One setting with a name in the game.
struct Setting
{
    enum class Kind : unsigned char
    {
        Number,
        WholeNumber, // What is behind the point is thrown away when it is set.
    };
    const char* name;
    Kind kind;
    float& (*of)(Settings& settings);
};

// All of them, `count` long. The value of the page is the one in a new Settings.
const Setting* AllSettings(std::size_t& count);

// Capitals do not matter. False when there is none of that name, or the value is not a finite number: then nothing
// changes.
bool Set(Settings& settings, std::string_view name, float value);
// 0 when there is none of that name.
float Get(const Settings& settings, std::string_view name);

} // namespace septim::rules

#endif
