#include "septim/rules/Blows.h"

#include "Sums.h"

namespace septim::rules
{
float PowerOf(BlowKind kind, Step now, bool sneaks, const Settings& settings)
{
    const BlowSettings& s = settings.blows;
    if (kind == BlowKind::Normal || sneaks)
        return 1;
    if (kind == BlowKind::PowerStanding && now >= Step::Apprentice)
        return Out(s.powerStanding);
    if (kind == BlowKind::PowerSideways && now >= Step::Journeyman)
        return Out(s.powerSideways);
    if (kind == BlowKind::PowerBack && now >= Step::Expert)
        return Out(s.powerBack);
    if (kind == BlowKind::PowerForward && now == Step::Master)
        return Out(s.powerForward);
    return Out(s.power);
}
float WeaponDamage(const WeaponUse& use, const Settings& settings)
{
    const BlowSettings& s = settings.blows;
    const float strength = Held(static_cast<float>(use.strength), 0, 100);
    return Out(AtLeast(static_cast<float>(use.damage) * s.weapon * (s.condition + s.conditionMore * use.condition) *
                           (s.skill + s.skillMore * Cut(use.skill) / 100) *
                           (s.strength + s.strengthMore * strength / 100) * use.tired * use.power,
                       0));
}
float BowDamage(const WeaponUse& bow, const WeaponUse& arrow, float draw, const Settings& settings)
{
    return Out((WeaponDamage(bow, settings) + WeaponDamage(arrow, settings)) * Held(draw, 0, 1));
}
HandDamage HandsDamage(float lucky, int strength, float tired, float power, bool otherLiesStunned,
                       const Settings& settings)
{
    const BlowSettings& s = settings.blows;
    const float x = Held((s.handStrength + s.handStrengthMore * static_cast<float>(strength) / 100) *
                             (s.handSkill + s.handSkillMore * lucky / 100) * tired,
                         0, 1);
    const float health = s.handLeast + (s.handMost - s.handLeast) * x;
    const float fatigue = otherLiesStunned ? 0 : s.handFatigue + s.handFatigueMore * health;
    return {Out(health * power), Out(fatigue * power)};
}
int CreatureDamage(int damage, float tired) { return Whole(static_cast<float>(damage) * tired); }

int ArmourOf(int number, float lucky, float condition, const Settings& settings)
{
    const BlowSettings& s = settings.blows;
    const float counts = Cut(static_cast<float>(number) / 100);
    const float skilled = std::floor(Out(counts * (s.armour + (s.armourMost - s.armour) * lucky / 100)));
    return WholeUp(AtLeast(skilled, 1) * (s.armourCondition + s.armourConditionMore * condition));
}
float ArmourRating(float pieces, float magic, bool creature, bool lightMaster, const Settings& settings)
{
    const BlowSettings& s = settings.blows;
    if (creature)
        pieces = 0;
    else if (lightMaster)
        pieces *= s.lightMaster;
    return Out(std::min(Out(pieces + magic), s.ratingMost));
}

float BlockShare(float lucky, float tired, BlockWith with, const Settings& settings)
{
    const BlowSettings& s = settings.blows;
    const float part = with == BlockWith::Shield ? 1 : with == BlockWith::Weapon ? s.blockWeapon : s.blockHands;
    return Held((s.block + s.blockSkill * lucky / 100) * tired * part, 0, s.blockMost);
}
float BlockCost(int block, Step step, float share, const Settings& settings)
{
    const BlowSettings& s = settings.blows;
    if (step != Step::Novice)
        return 0;
    return Out((s.blockCostSkill + s.blockCostSkillMore * static_cast<float>(block)) +
               (s.blockCost + s.blockCostShare * share));
}

BlowOutcome Hit(const Strike& strike, const Defence& defence, const Settings& settings)
{
    const BlowSettings& s = settings.blows;
    const bool hands = strike.with == With::Hands;
    BlowOutcome out;
    // Resistance to normal weapons.
    const bool passes = strike.passesResistance || (hands && strike.step >= Step::Journeyman);
    if (!passes && defence.resistsWeapons >= 100)
        return out;
    out.passed = true;
    float damage = AtLeast(strike.damage, 0);
    // The sneak attack.
    const bool unseen = strike.unseen && !strike.byCreature;
    if (unseen && (hands || strike.with == With::OneHanded))
        damage *= strike.step == Step::Novice ? s.sneakNovice : s.sneakApprentice;
    else if (unseen && strike.with == With::Bow)
        damage *= strike.step == Step::Novice ? s.sneakBowNovice : s.sneakBowApprentice;
    const bool passesAll = unseen && strike.step == Step::Master;
    if (!passes)
        damage *= 1 - defence.resistsWeapons / 100;
    damage = Out(AtLeast(damage, 0));
    out.beforeArmour = damage;
    if (!hands)
        out.weaponWear = Out(s.weaponWear * static_cast<float>(strike.weaponDamage));

    // From here on `through` is also the share that the fatigue of bare hands gets.
    float through = 1;
    if (strike.with != With::Bow)
    {
        const float share = Held(defence.reflects, 0, 100) / 100;
        out.reflected = Out(damage * share);
        through *= 1 - share;
    }
    const float blocked = passesAll ? 0 : Held(defence.blocks, 0, 1);
    if (!passesAll)
    {
        const float armour = Held(defence.armour, 0, 100) / 100;
        if (!hands)
        {
            out.armourWear = damage * through * armour * s.armourWear;
            // A fault of the old game that stays: after a block this is times what was blocked, not times what got
            // through. The better the block, the more the armour wears.
            if (blocked > 0)
                out.armourWear *= blocked;
            out.armourWear = Out(out.armourWear);
        }
        through *= 1 - armour;
        if (defence.blockStep < Step::Journeyman)
            out.blockWear = Out(damage * through * blocked);
        through *= 1 - blocked;
    }
    out.damage = Out(damage * through);
    out.fatigue = hands ? Out(strike.fatigue * through) : 0;
    return out;
}

float DifficultyFactor(float slider, const Settings& settings)
{
    slider = Held(slider, -1, 1);
    const float times = 1 + settings.blows.difficulty * std::fabs(slider);
    return slider < 0 ? Part(1, times) : Out(times);
}
float WithDifficulty(float damage, Hurt who, float slider, const Settings& settings)
{
    const float factor = DifficultyFactor(slider, settings);
    return who == Hurt::Player ? Out(damage * factor) : who == Hurt::ByPlayer ? Part(damage, factor) : Out(damage);
}

std::optional<Piece> HitPiece(const std::array<bool, PIECES>& worn, int dice, const Settings& settings)
{
    const auto& chances = settings.blows.pieces;
    std::size_t piece = 0;
    for (float upTo = chances[0]; piece + 1 < PIECES && !(static_cast<float>(dice) < upTo); upTo += chances[piece])
        ++piece;
    // The page speaks of seven tries. After six it has been everywhere.
    for (std::size_t i = 0; i < PIECES; ++i)
        if (const std::size_t next = (piece + i) % PIECES; worn[next])
            return static_cast<Piece>(next);
    return std::nullopt;
}
bool IsLightMaster(Step lightArmour, const std::array<bool, PIECES>& light, const std::array<bool, PIECES>& heavy,
                   const Settings& settings)
{
    float covers = 0;
    for (std::size_t i = 0; i < PIECES; ++i)
    {
        if (heavy[i])
            return false;
        covers += light[i] ? settings.blows.pieces[i] : 0;
    }
    return lightArmour == Step::Master && covers >= settings.blows.lightMasterFrom;
}
float WearOfArmour(Step step, bool heavy, const Settings& settings)
{
    const BlowSettings& s = settings.blows;
    if (step == Step::Novice)
        return Out(heavy ? s.heavyWearNovice : s.wearNovice);
    return step == Step::Apprentice ? 1 : Out(heavy ? s.heavyWearJourneyman : s.wearJourneyman);
}
bool ShieldWearsAsPiece(bool attackerBlocks, Step attackerBlock)
{
    return attackerBlocks && attackerBlock < Step::Journeyman;
}

float StaggerChance(float damage, float agility, float tired, const Settings& settings)
{
    const BlowSettings& s = settings.blows;
    const float pushes = s.stagger + s.staggerDamage * Cut(damage);
    const float stands = (s.staggerAgility + s.staggerAgilityMore * agility) * tired;
    if (!(pushes > 0))
        return 0;
    return stands > 0 ? Held(pushes / stands, 0, s.staggerMost) : Held(s.staggerMost, 0, 1);
}
bool Staggers(float chance, int dice) { return static_cast<float>(dice) / 100 <= chance; }

Special SpecialOf(bool arrow, BlowKind kind, Step step, int dice, const Settings& settings)
{
    const float number = static_cast<float>(dice);
    if (step == Step::Master && (arrow || kind == BlowKind::PowerForward) && number < settings.blows.stiff)
        return Special::Stiff;
    if (step >= Step::Expert && (arrow || kind == BlowKind::PowerBack) && number < settings.blows.thrownDown)
        return Special::ThrownDown;
    return Special::None;
}
float Push(float damage, float agility, float tired, const Settings& settings)
{
    const BlowSettings& s = settings.blows;
    const float share = s.pushAgility + s.pushAgilityMore * Part(agility, tired);
    return Held((s.push + s.pushDamage * Cut(damage)) * share, 0, s.pushMost);
}

float Reach(With with, float reach, float size, const Settings& settings)
{
    return Out(settings.blows.reach * (with == With::Hands ? settings.blows.reachHands : reach) * size);
}
float Effort(With with, float weight, bool powerBlow, bool creature, const Settings& settings)
{
    const BlowSettings& s = settings.blows;
    if (with == With::Staff)
        return 0;
    if (with == With::Bow)
        return Out(s.effortShot);
    const float effort = s.effort + s.effortWeight * (with == With::Hands ? 0 : weight);
    return Out(powerBlow && !creature ? effort * s.effortPower : effort);
}
float ArrowSpeed(float speed, float draw, const Settings& settings)
{
    draw = Held(draw, 0, 1);
    return Out(settings.blows.arrowSpeed * speed * (draw + (1 - draw) * settings.blows.arrowWeak));
}
float ArrowGravity(float luckyMarksman, float draw, const Settings& settings)
{
    const BlowSettings& s = settings.blows;
    draw = Held(draw, 0, 1);
    return Out(AtLeast((s.arrowFalls - s.arrowFallsSkill * luckyMarksman) * draw + s.arrowFallsWeak * (1 - draw), 0));
}
} // namespace septim::rules
