#include "septim/rules/Prices.h"

#include "Sums.h"

namespace septim::rules
{
namespace
{
float SkillRoot(float mercantile, const PriceSettings& s) { return Root(s.skillFrom - Cut(mercantile)); }
// In steps of ten above or below `middle`.
float Tens(int liking, float middle) { return Cut((static_cast<float>(liking) - middle) / 10); }
float Haggled(float haggle, const PriceSettings& s) { return Held(haggle, 0, s.haggleMost); }
} // namespace

int BuyingPrice(const Deal& deal, const Settings& settings)
{
    const PriceSettings& s = settings.prices;
    if (deal.byMaster)
        return WholeUp(deal.value);
    const float share =
        s.buy - s.buySkill * SkillRoot(deal.traderMercantile, s) - s.liking * Tens(deal.liking, s.likingMiddle);
    return WholeUp(AtLeast((share - Haggled(deal.haggle, s)) * deal.value / 100, deal.value));
}
int SellingPrice(const Sale& sale, const Settings& settings)
{
    const PriceSettings& s = settings.prices;
    const Deal& deal = sale.deal;
    float price = deal.value;
    if (!deal.byMaster)
    {
        const float share =
            s.sellSkill * SkillRoot(deal.traderMercantile, s) + s.sell + s.liking * Tens(deal.liking, s.likingMiddle);
        price = (share + Haggled(deal.haggle, s)) * deal.value / 100;
        if (sale.byNovice)
            price *= sale.condition;
    }
    const int most = std::min(WholeUp(deal.value), sale.gold);
    return std::max(std::min(WholeUp(price), most), 0);
}
int TraderGold(int gold, bool byMaster, const Settings& settings)
{
    return byMaster ? Whole(static_cast<float>(gold) + settings.prices.goldForMaster) : gold;
}
bool TakesOffer(float mercantile, float traderMercantile, int liking, float haggle, const Settings& settings)
{
    const PriceSettings& s = settings.prices;
    haggle = Haggled(haggle, s);
    if (haggle == 0)
        return true;
    const float skills = Power((Cut(mercantile) - Cut(traderMercantile) + 100) / 10, s.haggleCurve);
    return skills - s.haggle * haggle + s.haggleLiking * Tens(liking, s.haggleMiddle) >= 0;
}
float LikingAfterDeal(int price, const Settings& settings)
{
    return Out(settings.prices.likingOfDeal * static_cast<float>(price));
}
float LikingAfterRefusal(const Settings& settings) { return Out(settings.prices.likingOfRefusal); }

float ValueCharged(float value, float charge, float costOfEnchantment, const Settings& settings)
{
    if (value == 0)
        return 0;
    return Out(value + settings.prices.charge * charge + settings.prices.enchantment * costOfEnchantment);
}
float ValueAlwaysOn(float value, const std::vector<WornEffect>& effects, const Settings& settings)
{
    if (value == 0)
        return 0;
    for (const WornEffect& effect : effects)
        value += effect.trade * (effect.strength == 0 ? settings.prices.noStrength : effect.strength);
    return Out(value);
}
float ValueOfScroll(float value, float costOfSpell, const Settings& settings)
{
    return value == 0 ? 0 : Out(value + settings.prices.scroll * costOfSpell);
}

int RepairPrice(float value, float condition, const Settings& settings)
{
    return Whole(AtLeast((1 - condition) * value * settings.prices.repair, 0));
}
int RechargePrice(float lostCharge, const Settings& settings)
{
    return Whole(AtLeast(lostCharge * settings.prices.recharge, 0));
}
int HammerGives(int armorer, int strength, const Settings& settings)
{
    const PriceSettings& s = settings.prices;
    return Whole(static_cast<float>(armorer) * s.hammerArmorer + static_cast<float>(strength) * s.hammerStrength);
}
float MostCondition(Step armorer, const Settings& settings)
{
    return armorer >= Step::Expert ? Out(settings.prices.mostCondition) : 1;
}
float HammerBreaks(float armorer, Step step, const Settings& settings)
{
    const PriceSettings& s = settings.prices;
    if (step == Step::Master)
        return 0;
    const float chance = s.hammerBreaks + s.hammerBreaksSkill * armorer;
    return Held(step >= Step::Apprentice ? chance * s.hammerBreaksApprentice : chance, 0, 100);
}
bool MayRepairMagic(Step armorer) { return armorer >= Step::Journeyman; }
} // namespace septim::rules
