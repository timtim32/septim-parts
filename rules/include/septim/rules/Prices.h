// What things cost, haggling, and repairing.
#ifndef SEPTIM_RULES_PRICES_H
#define SEPTIM_RULES_PRICES_H

#include "septim/rules/Steps.h"

#include <vector>

namespace septim::rules
{
struct Deal
{
    float value = 0;
    float traderMercantile = 50; // Lucky. It is cut here.
    int liking = 50;             // 0 to 100. Buying: how much the trader likes the player. Selling: see there.
    float haggle = 0;            // In percent, from the slider.
    bool byMaster = false;       // The player is a master of mercantile: everything goes at its value.
};
// What the player pays. Never less than the value. His own mercantile is not in it: see TakesOffer.
int BuyingPrice(const Deal& deal, const Settings& settings);

struct Sale
{
    // A fault of the old game that stays: Deal::liking is how much the trader likes himself, so being liked does not
    // help.
    Deal deal;
    float condition = 1; // Of the thing. Only counts while the player is a novice.
    bool byNovice = false;
    int gold = 2147483647; // What the trader has.
};
// What the player gets. Never more than the value, nor than the trader has.
int SellingPrice(const Sale& sale, const Settings& settings);

// Of a trader. A master gets more to deal with.
int TraderGold(int gold, bool byMaster, const Settings& settings);

// Whether the trader agrees to `haggle` percent. No chance is in it. Both skills are lucky, and cut here.
bool TakesOffer(float mercantile, float traderMercantile, int liking, float haggle, const Settings& settings);
// How much more he likes the player after a deal, or after an offer that he refused. A fault of the old game that
// stays: a better price was meant to teach more, but the haggle counts as 0 for that. So here is nothing to ask.
float LikingAfterDeal(int price, const Settings& settings);
float LikingAfterRefusal(const Settings& settings);

// ---- The value of a thing with magic in it ----
// They are not cut: only the price is, at the end. A thing of value 0 stays 0.

float ValueCharged(float value, float charge, float costOfEnchantment, const Settings& settings);
struct WornEffect
{
    float trade = 0;    // Its number for trade.
    float strength = 0; // 0 when it has none.
};
float ValueAlwaysOn(float value, const std::vector<WornEffect>& effects, const Settings& settings);
float ValueOfScroll(float value, float costOfSpell, const Settings& settings);

// ---- Repairing ----

// By a smith. `condition`: the share that is left, 0 to 1.
int RepairPrice(float value, float condition, const Settings& settings);
int RechargePrice(float lostCharge, const Settings& settings);
// By oneself. How much condition one hammer gives.
int HammerGives(int armorer, int strength, const Settings& settings);
// Up to this share of the full condition.
float MostCondition(Step armorer, const Settings& settings);
// The chance that the hammer breaks, in percent. `armorer` is lucky.
float HammerBreaks(float armorer, Step step, const Settings& settings);
// A thing with magic in it.
bool MayRepairMagic(Step armorer);

} // namespace septim::rules

#endif
