#include "septim/rules/Settings.h"

#include <algorithm>
#include <cmath>

namespace septim::rules
{
namespace
{
constexpr auto NUMBER = Setting::Kind::Number;
constexpr auto WHOLE = Setting::Kind::WholeNumber;

#define SETTING(name, kind, member)                                                                                    \
    {                                                                                                                  \
        name, kind, [](Settings& s) -> float& { return s.member; }                                                     \
    }

const Setting ALL[] = {
    // Walking.
    SETTING("fMoveWeightMin", NUMBER, walk.leastWeight),
    SETTING("fMoveWeightMax", NUMBER, walk.mostWeight),
    SETTING("fMoveEncumEffect", NUMBER, walk.drawnWeapon),
    SETTING("fMoveEncumEffectNoWea", NUMBER, walk.noDrawnWeapon),
    SETTING("fMoveNoWeaponMult", NUMBER, walk.emptyHands),
    SETTING("fMoveCharWalkMin", NUMBER, walk.slowest),
    SETTING("fMoveCharWalkMax", NUMBER, walk.fastest),
    SETTING("fMoveSneakMult", NUMBER, walk.sneaking),
    SETTING("fMoveRunMult", NUMBER, walk.running),
    SETTING("fMoveRunAthleticsMult", NUMBER, walk.runningAthletics),
    SETTING("fMoveCreatureWalkMin", NUMBER, walk.creatureSlowest),
    SETTING("fMoveCreatureWalkMax", NUMBER, walk.creatureFastest),
    SETTING("fMoveMinFlySpeed", NUMBER, walk.flyingSlowest),
    SETTING("fMoveMaxFlySpeed", NUMBER, walk.flyingFastest),
    SETTING("fMoveSwimWalkBase", NUMBER, walk.swimSlowly),
    SETTING("fMoveSwimWalkAthleticsMult", NUMBER, walk.swimSlowlyAthletics),
    SETTING("fMoveSwimRunBase", NUMBER, walk.swimFast),
    SETTING("fMoveSwimRunAthleticsMult", NUMBER, walk.swimFastAthletics),
    SETTING("fLowActorSpeedBoost", NUMBER, walk.farthest),
    SETTING("fPerkHeavyArmorExpertSpeedMult", NUMBER, walk.heavyArmourExpert),
    SETTING("fPerkHeavyArmorMasterSpeedMult", NUMBER, walk.heavyArmourMaster),
    SETTING("fPerkLightArmorExpertSpeedMult", NUMBER, walk.lightArmourExpert),
    SETTING("fActorStrengthEncumbranceMult", NUMBER, walk.loadOfStrength),
    SETTING("fJumpHeightMin", NUMBER, walk.lowestJump),
    SETTING("fJumpHeightMax", NUMBER, walk.highestJump),
    SETTING("fFatigueJumpBase", NUMBER, walk.jumpCost),
    SETTING("fFatigueJumpMult", NUMBER, walk.jumpCostLoad),
    SETTING("fPerkJumpFatigueExpertMult", NUMBER, walk.jumpCostExpert),
    SETTING("fJumpMoveBase", NUMBER, walk.steering),
    SETTING("fJumpMoveMult", NUMBER, walk.steeringAcrobatics),
    SETTING("fJumpFallVelocityMin", NUMBER, walk.fallingSpeed),
    SETTING("fJumpFallTimeMin", NUMBER, walk.fallTime),
    SETTING("fJumpFallTimeBase", NUMBER, walk.fallDamage),
    SETTING("fJumpFallTimeMult", NUMBER, walk.fallDamageTime),
    SETTING("fJumpFallSkillBase", NUMBER, walk.fallSkill),
    SETTING("fJumpFallSkillMult", NUMBER, walk.fallSkillAcrobatics),
    SETTING("fJumpFallRiderMult", NUMBER, walk.fallRider),
    SETTING("fActorSwimBreathBase", NUMBER, walk.breath),
    SETTING("fActorSwimBreathMult", NUMBER, walk.breathEndurance),
    SETTING("fActorSwimBreathDamage", NUMBER, walk.drowning),

    // Steps and luck.
    SETTING("iSkillApprenticeMin", WHOLE, steps.apprentice),
    SETTING("iSkillJourneymanMin", WHOLE, steps.journeyman),
    SETTING("iSkillExpertMin", WHOLE, steps.expert),
    SETTING("iSkillMasterMin", WHOLE, steps.master),
    SETTING("fActorLuckSkillMult", NUMBER, steps.luck),
    SETTING("iActorLuckSkillBase", WHOLE, steps.luckBase),

    // Values.
    SETTING("fPCBaseHealthMult", NUMBER, values.playerHealth),
    SETTING("fPCBaseMagickaMult", NUMBER, values.playerMagicka),
    SETTING("fNPCAttributeHealthMult", NUMBER, values.healthOfAttributes),
    SETTING("iNPCBasePerLevelHealthMult", WHOLE, values.healthPerLevel),
    SETTING("iLowLevelNPCMaxLevel", WHOLE, values.lowLevel),
    SETTING("fLowLevelNPCBaseHealthMult", NUMBER, values.lowLevelHealth),
    SETTING("fNPCBaseMagickaMult", NUMBER, values.othersMagicka),
    SETTING("fAttributeClassPrimaryBonus", NUMBER, values.firstAttribute),
    SETTING("fAttributeClassSecondaryBonus", NUMBER, values.secondAttribute),
    SETTING("fFatigueReturnBase", NUMBER, values.fatigueBack),
    SETTING("fFatigueReturnMult", NUMBER, values.fatigueBackEndurance),
    SETTING("fMagickaReturnBase", NUMBER, values.magickaBack),
    SETTING("fMagickaReturnMult", NUMBER, values.magickaBackWillpower),
    SETTING("fFatigueRunBase", NUMBER, values.run),
    SETTING("fFatigueRunMult", NUMBER, values.runLoad),
    SETTING("fPerkAthleticsNoviceFatigueMult", NUMBER, values.runOfStep[0]),
    SETTING("fPerkAthleticsApprenticeFatigueMult", NUMBER, values.runOfStep[1]),
    SETTING("fPerkAthleticsJourneymanFatigueMult", NUMBER, values.runOfStep[2]),
    SETTING("fPerkAthleticsExpertFatigueMult", NUMBER, values.runOfStep[3]),
    SETTING("fPerkAthleticsMasterFatigueMult", NUMBER, values.runOfStep[4]),
    SETTING("fMarksmanFatigueBurnPerSecond", NUMBER, values.drawnBow),
    SETTING("fFatigueBase", NUMBER, values.tired),
    SETTING("fFatigueMult", NUMBER, values.tiredShare),

    // Skills and levels.
    SETTING("fSkillUseFactor", NUMBER, skills.use),
    SETTING("fSkillUseExp", NUMBER, skills.useCurve),
    SETTING("fSkillUseSpecMult", NUMBER, skills.useOwn),
    SETTING("fSkillUseMajorMult", NUMBER, skills.useMain),
    SETTING("fSkillUseMinorMult", NUMBER, skills.useOther),
    SETTING("fTrainingCostMult", NUMBER, skills.training),
    SETTING("iTrainingSkills", WHOLE, skills.trainings),
    SETTING("iLevelUpSkillCount", WHOLE, skills.stepsForLevel),
    SETTING("iLevelUp01Mult", WHOLE, skills.moreForSteps[0]),
    SETTING("iLevelUp02Mult", WHOLE, skills.moreForSteps[1]),
    SETTING("iLevelUp03Mult", WHOLE, skills.moreForSteps[2]),
    SETTING("iLevelUp04Mult", WHOLE, skills.moreForSteps[3]),
    SETTING("iLevelUp05Mult", WHOLE, skills.moreForSteps[4]),
    SETTING("iLevelUp06Mult", WHOLE, skills.moreForSteps[5]),
    SETTING("iLevelUp07Mult", WHOLE, skills.moreForSteps[6]),
    SETTING("iLevelUp08Mult", WHOLE, skills.moreForSteps[7]),
    SETTING("iLevelUp09Mult", WHOLE, skills.moreForSteps[8]),
    SETTING("iLevelUp10Mult", WHOLE, skills.moreForSteps[9]),
    SETTING("fStatsHealthLevelMult", NUMBER, skills.healthOfLevel),

    // Prices.
    SETTING("fBarterBuyBase", NUMBER, prices.buy),
    SETTING("fBarterBuyMult", NUMBER, prices.buySkill),
    SETTING("fBarterSellBase", NUMBER, prices.sell),
    SETTING("fBarterSellMult", NUMBER, prices.sellSkill),
    SETTING("fBarterDispBase", NUMBER, prices.liking),
    SETTING("iPerkExtraBarterGoldMaster", WHOLE, prices.goldForMaster),
    SETTING("fBarterHaggleMax", NUMBER, prices.haggleMost),
    SETTING("fBarterHaggleCurve", NUMBER, prices.haggleCurve),
    SETTING("fBarterHaggleBase", NUMBER, prices.haggle),
    SETTING("fBarterHaggleDispMult", NUMBER, prices.haggleLiking),
    SETTING("iBarterDispositionPenalty", WHOLE, prices.likingOfRefusal),
    SETTING("fBarterDispositionMod", NUMBER, prices.likingOfDeal),
    SETTING("fEnchantmentPointsMult", NUMBER, prices.charge),
    SETTING("fEnchantmentEffectPointsMult", NUMBER, prices.enchantment),
    SETTING("fScrollCostMult", NUMBER, prices.scroll),
    SETTING("fRepairCostMult", NUMBER, prices.repair),
    SETTING("fRechargeGoldMult", NUMBER, prices.recharge),
    SETTING("fRepairArmorerMult", NUMBER, prices.hammerArmorer),
    SETTING("fRepairStrengthMult", NUMBER, prices.hammerStrength),
    SETTING("fRepairSkillBreakBase", NUMBER, prices.hammerBreaks),
    SETTING("fRepairSkillBreakMult", NUMBER, prices.hammerBreaksSkill),
    SETTING("fRepairBreakApprenticeMult", NUMBER, prices.hammerBreaksApprentice),

    // Locks, pockets and being seen.
    SETTING("iLockLevelMaxVeryEasy", WHOLE, stealth.lockLevels[0]),
    SETTING("iLockLevelMaxEasy", WHOLE, stealth.lockLevels[1]),
    SETTING("iLockLevelMaxAverage", WHOLE, stealth.lockLevels[2]),
    SETTING("iLockLevelMaxHard", WHOLE, stealth.lockLevels[3]),
    SETTING("iLockLevelMaxVeryHard", WHOLE, stealth.lockNeedsKey),
    SETTING("fLockPickAutoBase", NUMBER, stealth.lock),
    SETTING("fLockPickAutoDifficulty", NUMBER, stealth.lockSecurity),
    SETTING("fLockPickAutoOffset", NUMBER, stealth.lockOffset),
    SETTING("fPickPocketActorSkillBase", NUMBER, stealth.pocketThief),
    SETTING("fPickPocketActorSkillMult", NUMBER, stealth.pocketThiefSkill),
    SETTING("fPickPocketTargetSkillBase", NUMBER, stealth.pocketVictim),
    SETTING("fPickPocketTargetSkillMult", NUMBER, stealth.pocketVictimSkill),
    SETTING("fPickPocketAmountBase", NUMBER, stealth.pocketValue),
    SETTING("fPickPocketAmountMult", NUMBER, stealth.pocketValueMore),
    SETTING("fPickPocketMinChance", NUMBER, stealth.pocketLeast),
    SETTING("fPickPocketMaxChance", NUMBER, stealth.pocketMost),
    SETTING("fSneakMaxDistance", NUMBER, stealth.reach),
    SETTING("fSneakExteriorDistanceMult", NUMBER, stealth.reachOutside),
    SETTING("fSneakBootWeightBase", NUMBER, stealth.steps),
    SETTING("fSneakBootWeightMult", NUMBER, stealth.stepsBoots),
    SETTING("fSneakRunningMult", NUMBER, stealth.stepsRunning),
    SETTING("fSneakTargetInCombatBonus", NUMBER, stealth.soundOfFight),
    SETTING("fSneakSoundsMult", NUMBER, stealth.sound),
    SETTING("fSneakSoundLosMult", NUMBER, stealth.soundThroughWalls),
    SETTING("fDetectionSneakLightMod", NUMBER, stealth.lightLess),
    SETTING("fSneakLightMult", NUMBER, stealth.light),
    SETTING("fDetectionNightEyeBonus", NUMBER, stealth.nightEye),
    SETTING("fSneakSleepBonus", NUMBER, stealth.lightOfSleep),
    SETTING("fSneakSwimmingLightMult", NUMBER, stealth.lightInWater),
    SETTING("fSneakSkillMult", NUMBER, stealth.skill),
    SETTING("fSneakBaseValue", NUMBER, stealth.seen),
    SETTING("fSneakTargetAttackBonus", NUMBER, stealth.seenAttack),
    SETTING("fObjectWeightPickupDetectionMult", NUMBER, stealth.theft),
    SETTING("fDetectionActionTimer", NUMBER, stealth.theftLasts),

    // Liking.
    SETTING("fDispActorPerMult", NUMBER, liking.personality),
    SETTING("fDispActorPerBase", NUMBER, liking.personalityBase),
    SETTING("fDispTargetPerMult", NUMBER, liking.othersPersonality),
    SETTING("fDispTargetPerBase", NUMBER, liking.othersPersonalityBase),
    SETTING("fDispTargetFameMult", NUMBER, liking.fame),
    SETTING("iDispFameMax", WHOLE, liking.fameMost),
    SETTING("fDispActorInfamyMult", NUMBER, liking.infamyResponsibility),
    SETTING("fDispTargetInfamyMult", NUMBER, liking.infamy),
    SETTING("fDispInfamyMax", NUMBER, liking.infamyMost),
    SETTING("fDispActorBountyMult", NUMBER, liking.bountyResponsibility),
    SETTING("fDispActorBountyBase", NUMBER, liking.bountyBase),
    SETTING("fDispTargetBountyMult", NUMBER, liking.bounty),
    SETTING("iDispBountyMax", WHOLE, liking.bountyMost),
    SETTING("fDispTargetRaceMult", NUMBER, liking.race),
    SETTING("fDispTargetFactionRankBase", NUMBER, liking.groupBase),
    SETTING("fDispTargetFactionMult", NUMBER, liking.group),
    SETTING("fDispTargetWeaponBase", NUMBER, liking.weaponDrawn),
    SETTING("fDispTargetDiseaseBase", NUMBER, liking.ill),
    SETTING("fPersuasionCurve", NUMBER, liking.talkCurve),
    SETTING("fPersuasionMod", NUMBER, liking.talk),
    SETTING("fPersuasionReactionLove", NUMBER, liking.loves),
    SETTING("fPersuasionReactionLike", NUMBER, liking.likes),
    SETTING("fPersuasionReactionDislike", NUMBER, liking.dislikes),
    SETTING("fPersuasionReactionHate", NUMBER, liking.hates),
    SETTING("fPersuasionReactionHatePerk", NUMBER, liking.hatesExpert),
    SETTING("fBribeNPCLevelMult", NUMBER, liking.bribeLevel),
    SETTING("fBribeSpeechcraftMult", NUMBER, liking.bribeSpeechcraft),
    SETTING("fBribeCostCurve", NUMBER, liking.bribeCostCurve),
    SETTING("iBribeAmountMax", WHOLE, liking.bribeMost),
    SETTING("fBribeScale", NUMBER, liking.bribeScale),
    SETTING("fBribeCurve", NUMBER, liking.bribeCurve),
    SETTING("fCrimeAlarmRespMult", NUMBER, liking.alarm),
    SETTING("fCrimeGoldSteal", NUMBER, liking.stealGold),
    SETTING("fCrimeDispSteal", NUMBER, liking.stealLiking),
    SETTING("iCrimeGoldPickpocket", WHOLE, liking.pocketGold),
    SETTING("fCrimeDispPickpocket", NUMBER, liking.pocketLiking),
    SETTING("iCrimeGoldTresspass", WHOLE, liking.trespassGold),
    SETTING("fCrimeDispTresspass", NUMBER, liking.trespassLiking),
    SETTING("iCrimeGoldAttack", WHOLE, liking.attackGold),
    SETTING("fCrimeDispAttack", NUMBER, liking.attackLiking),
    SETTING("iCrimeGoldStealHorse", WHOLE, liking.horseGold),
    SETTING("iCrimeGoldMurder", WHOLE, liking.murderGold),
    SETTING("fCrimeDispMurder", NUMBER, liking.murderLiking),
    SETTING("fFightAggrBase", NUMBER, liking.fightBase),
    SETTING("fFightAggrMult", NUMBER, liking.fightAggression),
    SETTING("fFightDispBase", NUMBER, liking.fightLikingBase),
    SETTING("fFightDispMult", NUMBER, liking.fightLiking),
    SETTING("fFightDistanceBase", NUMBER, liking.fightDistanceBase),
    SETTING("fFightDistanceMult", NUMBER, liking.fightDistance),
    SETTING("fFightFriendDispBase", NUMBER, liking.fightFriendBase),
    SETTING("fFightFriendDispMult", NUMBER, liking.fightFriend),

    // Blows.
    SETTING("fDamageWeaponMult", NUMBER, blows.weapon),
    SETTING("fDamageWeaponConditionBase", NUMBER, blows.condition),
    SETTING("fDamageWeaponConditionMult", NUMBER, blows.conditionMore),
    SETTING("fDamageSkillBase", NUMBER, blows.skill),
    SETTING("fDamageSkillMult", NUMBER, blows.skillMore),
    SETTING("fDamageStrengthBase", NUMBER, blows.strength),
    SETTING("fDamageStrengthMult", NUMBER, blows.strengthMore),
    SETTING("fDamagePowerAttackBonus", NUMBER, blows.power),
    SETTING("fDamagePowerAttackStandBonus", NUMBER, blows.powerStanding),
    SETTING("fDamagePowerAttackSideBonus", NUMBER, blows.powerSideways),
    SETTING("fDamagePowerAttackBackBonus", NUMBER, blows.powerBack),
    SETTING("fDamagePowerAttackForwardBonus", NUMBER, blows.powerForward),
    SETTING("fHandDamageStrengthBase", NUMBER, blows.handStrength),
    SETTING("fHandDamageStrengthMult", NUMBER, blows.handStrengthMore),
    SETTING("fHandDamageSkillBase", NUMBER, blows.handSkill),
    SETTING("fHandDamageSkillMult", NUMBER, blows.handSkillMore),
    SETTING("fHandHealthMin", NUMBER, blows.handLeast),
    SETTING("fHandHealthMax", NUMBER, blows.handMost),
    SETTING("fHandFatigueDamageBase", NUMBER, blows.handFatigue),
    SETTING("fHandFatigueDamageMult", NUMBER, blows.handFatigueMore),
    SETTING("fArmorRatingBase", NUMBER, blows.armour),
    SETTING("fArmorRatingMax", NUMBER, blows.armourMost),
    SETTING("fArmorRatingConditionBase", NUMBER, blows.armourCondition),
    SETTING("fArmorRatingConditionMult", NUMBER, blows.armourConditionMore),
    SETTING("fMaxArmorRating", NUMBER, blows.ratingMost),
    SETTING("fPerkLightArmorMasterRatingMult", NUMBER, blows.lightMaster),
    SETTING("iPerkLightArmorMasterMinSum", WHOLE, blows.lightMasterFrom),
    SETTING("fBlockSkillBase", NUMBER, blows.block),
    SETTING("fBlockSkillMult", NUMBER, blows.blockSkill),
    SETTING("fBlockAmountWeaponMult", NUMBER, blows.blockWeapon),
    SETTING("fBlockAmountHandToHandMult", NUMBER, blows.blockHands),
    SETTING("fBlockMax", NUMBER, blows.blockMost),
    SETTING("fFatigueBlockSkillBase", NUMBER, blows.blockCostSkill),
    SETTING("fFatigueBlockSkillMult", NUMBER, blows.blockCostSkillMore),
    SETTING("fFatigueBlockBase", NUMBER, blows.blockCost),
    SETTING("fFatigueBlockMult", NUMBER, blows.blockCostShare),
    SETTING("fPerkSneakAttackMeleeNoviceMult", NUMBER, blows.sneakNovice),
    SETTING("fPerkSneakAttackMeleeApprenticeMult", NUMBER, blows.sneakApprentice),
    SETTING("fPerkSneakAttackMarksmanNoviceMult", NUMBER, blows.sneakBowNovice),
    SETTING("fPerkSneakAttackMarksmanApprenticeMult", NUMBER, blows.sneakBowApprentice),
    SETTING("fDamageToWeaponPercentage", NUMBER, blows.weaponWear),
    SETTING("fDamageToArmorPercentage", NUMBER, blows.armourWear),
    SETTING("fDifficultyDamageMultiplier", NUMBER, blows.difficulty),
    SETTING("iArmorDamageHelmChance", WHOLE, blows.pieces[0]),
    SETTING("iArmorDamageCuirassChance", WHOLE, blows.pieces[1]),
    SETTING("iArmorDamageGreavesChance", WHOLE, blows.pieces[2]),
    SETTING("iArmorDamageGauntletsChance", WHOLE, blows.pieces[3]),
    SETTING("iArmorDamageBootsChance", WHOLE, blows.pieces[4]),
    SETTING("iArmorDamageShieldChance", WHOLE, blows.pieces[5]),
    SETTING("fPerkLightArmorNoviceDamageMult", NUMBER, blows.wearNovice),
    SETTING("fPerkLightArmorJourneymanDamageMult", NUMBER, blows.wearJourneyman),
    SETTING("fPerkHeavyArmorNoviceDamageMult", NUMBER, blows.heavyWearNovice),
    SETTING("fPerkHeavyArmorJourneymanDamageMult", NUMBER, blows.heavyWearJourneyman),
    SETTING("fKnockdownDamageBase", NUMBER, blows.stagger),
    SETTING("fKnockdownDamageMult", NUMBER, blows.staggerDamage),
    SETTING("fKnockdownAgilBase", NUMBER, blows.staggerAgility),
    SETTING("fKnockdownAgilMult", NUMBER, blows.staggerAgilityMore),
    SETTING("fKnockdownChance", NUMBER, blows.staggerMost),
    SETTING("iPerkMarksmanKnockdownChance", WHOLE, blows.thrownDown),
    SETTING("iPerkMarksmanParalyzeChance", WHOLE, blows.stiff),
    SETTING("fKnockbackDamageBase", NUMBER, blows.push),
    SETTING("fKnockbackDamageMult", NUMBER, blows.pushDamage),
    SETTING("fKnockbackAgilBase", NUMBER, blows.pushAgility),
    SETTING("fKnockbackAgilMult", NUMBER, blows.pushAgilityMore),
    SETTING("fKnockbackForceMax", NUMBER, blows.pushMost),
    SETTING("fKnockbackTime", NUMBER, blows.pushTime),
    SETTING("fCombatDistance", NUMBER, blows.reach),
    SETTING("fHandReachMult", NUMBER, blows.reachHands),
    SETTING("fFatigueAttackWeaponBase", NUMBER, blows.effort),
    SETTING("fFatigueAttackWeaponMult", NUMBER, blows.effortWeight),
    SETTING("fPowerAttackFatiguePenalty", NUMBER, blows.effortPower),
    SETTING("fMarksmanFatigueBurnPerShot", NUMBER, blows.effortShot),
    SETTING("fArrowSpeedMult", NUMBER, blows.arrowSpeed),
    SETTING("fArrowWeakSpeed", NUMBER, blows.arrowWeak),
    SETTING("fArrowGravityBase", NUMBER, blows.arrowFalls),
    SETTING("fArrowGravityMult", NUMBER, blows.arrowFallsSkill),
    SETTING("fArrowWeakGravity", NUMBER, blows.arrowFallsWeak),
};
#undef SETTING

char Small(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

const Setting* Find(std::string_view name)
{
    for (const Setting& one : ALL)
    {
        const std::string_view its = one.name;
        if (its.size() == name.size() &&
            std::equal(its.begin(), its.end(), name.begin(), [](char a, char b) { return Small(a) == Small(b); }))
            return &one;
    }
    return nullptr;
}
} // namespace

const Setting* AllSettings(std::size_t& count)
{
    count = sizeof(ALL) / sizeof(ALL[0]);
    return ALL;
}
bool Set(Settings& settings, std::string_view name, float value)
{
    const Setting* const one = Find(name);
    if (!one || !std::isfinite(value))
        return false;
    one->of(settings) = one->kind == WHOLE ? std::trunc(value) : value;
    return true;
}
float Get(const Settings& settings, std::string_view name)
{
    const Setting* const one = Find(name);
    Settings copy = settings;
    return one ? one->of(copy) : 0;
}
} // namespace septim::rules
