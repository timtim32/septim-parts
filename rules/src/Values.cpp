#include "septim/rules/Values.h"

#include "Sums.h"

namespace septim::rules
{
namespace
{
// Somebody of level 1 has nothing from his level.
float LevelsMore(int level) { return AtLeast(static_cast<float>(level) - 1, 0); }
// 6.5 becomes 6, and 7.5 becomes 8.
int ToNearest(float x) { return Whole(x - std::remainder(x, 1.0f)); }
} // namespace

float Now(const Layers& value) { return Out(value.base + value.magic + value.scripts + value.wounds); }
int WholeNow(const Layers& value, bool player)
{
    if (player)
        return Whole(Now(value));
    return Whole(Cut(value.base + value.scripts + value.wounds) + value.magic);
}
void Wound(Layers& value, float change, const WoundCase& on)
{
    if ((on.farAway && !on.pool) || (on.godMode && on.pool && change < 0))
        return;
    value.wounds = Out(std::min(Out(value.wounds + Out(change)), 0.0f));
}
void Spend(Layers& value, float cost)
{
    const float left = Now(value);
    if (left > 0 && cost > 0)
        value.wounds = Out(value.wounds - std::min(cost, left));
}

float PlayerHealth(float endurance, float stored, const Settings& settings)
{
    return Out(settings.values.playerHealth * Cut(endurance) + stored);
}
float PlayerMagicka(float intelligence, float multiplier, const Settings& settings)
{
    const ValueSettings& s = settings.values;
    if (multiplier == 0)
        multiplier = s.magickaMultiplier;
    return Out((1 + s.playerMagicka) * Cut(intelligence) * multiplier / 10);
}
float MostFatigue(float strength, float willpower, float agility, float endurance)
{
    return Out(strength + willpower + agility + endurance);
}

int HealthByLevel(int strength, int endurance, int level, bool enduranceIsMain, ClassKind kind,
                  const Settings& settings)
{
    const ValueSettings& s = settings.values;
    const float has = LevelsMore(level);
    const float perLevel = s.healthPerLevel + (enduranceIsMain ? 1.0f : 0.0f) +
                           (kind == ClassKind::Combat  ? 1.0f
                            : kind == ClassKind::Magic ? -1.0f
                                                       : 0.0f);
    float health =
        Cut((static_cast<float>(strength) + static_cast<float>(endurance)) * s.healthOfAttributes) + has * perLevel;
    if (has < s.lowLevel)
        health *= s.lowLevelHealth + (1 - s.lowLevelHealth) * Part(has, s.lowLevel);
    return Whole(health);
}
int MagickaByLevel(int intelligence, const Settings& settings)
{
    return Whole(static_cast<float>(intelligence) * (1 + settings.values.othersMagicka));
}
int AttributeByLevel(const AttributeCase& of, const Settings& settings)
{
    const ValueSettings& s = settings.values;
    const float level = LevelsMore(of.level);
    return ToNearest(Held(static_cast<float>(of.ofRace) + (of.first ? s.firstAttribute : 0) +
                              (of.second ? s.secondAttribute : 0) + level * static_cast<float>(of.mainSkills) +
                              s.attributeOfOtherSkill * level * static_cast<float>(of.otherSkills),
                          0, 100));
}
int SkillByLevel(int level, bool mainSkill, bool ownSpecialization, int ofRace, const Settings& settings)
{
    const ValueSettings& s = settings.values;
    const float has = LevelsMore(level);
    float skill = mainSkill ? has + s.mainSkill : s.otherSkillOfLevel * has + s.otherSkill;
    if (ownSpecialization)
        skill += s.ownSkill + s.ownSkillOfLevel * has;
    return ToNearest(Held(skill + static_cast<float>(ofRace), 0, 100));
}

float FatigueBack(int endurance, const Settings& settings)
{
    return Out(settings.values.fatigueBack + settings.values.fatigueBackEndurance * static_cast<float>(endurance));
}
float MagickaBack(int willpower, float mostMagicka, bool casts, bool stunted, const Settings& settings)
{
    if (casts || stunted)
        return 0;
    return Out((settings.values.magickaBack + settings.values.magickaBackWillpower * static_cast<float>(willpower)) *
               mostMagicka / 100);
}
Restored AfterHours(Passing how, float hours, const Settings& settings)
{
    const ValueSettings& s = settings.values;
    const float whole = AtLeast(Cut(hours), 0);
    return {whole >= 1, Out(whole * (how == Passing::Rest ? s.secondsOfRest : s.secondsOfJourney))};
}
float RunningCost(Step athletics, float load, const Settings& settings)
{
    const ValueSettings& s = settings.values;
    return Out((s.run + s.runLoad * load) * s.runOfStep[static_cast<int>(athletics)]);
}
float DrawnBowCost(Step marksman, const Settings& settings)
{
    return marksman == Step::Novice ? Out(settings.values.drawnBow) : 0;
}

float TiredFactor(float fatigue, float base, const Settings& settings)
{
    // Who never had any is not tired.
    const float share = base > 0 ? Out(fatigue / base) : 1;
    return Out(settings.values.tired - settings.values.tiredShare * (1 - share));
}
} // namespace septim::rules
