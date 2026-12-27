#include "Page.h"

#include "septim/rules/Prices.h"

using namespace septim::rules;

namespace
{
Deal Of(float value, float mercantile, int liking, float haggle)
{
    Deal deal;
    deal.value = value;
    deal.traderMercantile = mercantile;
    deal.liking = liking;
    deal.haggle = haggle;
    return deal;
}
int Sold(const Deal& deal, float condition = 1, bool novice = true, int gold = 1000)
{
    Sale sale;
    sale.deal = deal;
    sale.condition = condition;
    sale.byNovice = novice;
    sale.gold = gold;
    return SellingPrice(sale, GAME);
}
} // namespace

TEST_CASE("rules prices: buying")
{
    CHECK_EQ(BuyingPrice(Of(100, 50, 50, 0), GAME), 179);
    CHECK_EQ(BuyingPrice(Of(100, 50, 50, 20), GAME), 159);
    CHECK_EQ(BuyingPrice(Of(100, 80, 75, 0), GAME), 189);
    CHECK_EQ(BuyingPrice(Of(15, 30, 32, 0), GAME), 26);
    CHECK_EQ(BuyingPrice(Of(100, 0, 100, 40), GAME), 113);
    CHECK_EQ(BuyingPrice(Of(100, 50.9f, 50, 0), GAME), 179); // The skill is cut.
    CHECK_EQ(BuyingPrice(Of(100, 51, 50, 0), GAME), 180);
    CHECK_EQ(BuyingPrice(Of(100, 100, 50, 0), GAME), 201); // The root is 10, so nothing is left to round up.
    // Liking goes by steps of ten, toward the middle.
    CHECK_EQ(BuyingPrice(Of(100, 50, 59, 0), GAME), 179);
    CHECK_EQ(BuyingPrice(Of(100, 50, 60, 0), GAME), 178);
    CHECK_EQ(BuyingPrice(Of(100, 50, 41, 0), GAME), 179);
    CHECK_EQ(BuyingPrice(Of(100, 50, 40, 0), GAME), 181);
    CHECK_EQ(BuyingPrice(Of(100, 50, 50, 90), GAME), 139); // The slider ends at 40.
    Deal master = Of(100, 50, 50, 0);
    master.byMaster = true;
    CHECK_EQ(BuyingPrice(master, GAME), 100);
    Settings cheap;
    cheap.prices.buy = 100;
    CHECK_EQ(BuyingPrice(Of(100, 50, 50, 0), cheap), 100); // Never less than the value.
}
TEST_CASE("rules prices: selling")
{
    CHECK_EQ(Sold(Of(100, 50, 50, 0)), 42);
    CHECK_EQ(Sold(Of(100, 50, 50, 20)), 62);
    CHECK_EQ(Sold(Of(100, 80, 75, 0)), 38);
    CHECK_EQ(Sold(Of(100, 50, 50, 0), 0.6f), 25);
    CHECK_EQ(Sold(Of(15, 30, 32, 0)), 7);
    CHECK_EQ(Sold(Of(100, 100, 50, 0)), 30);
    CHECK_EQ(Sold(Of(100, 50, 50, 0), 0.6f, false), 42); // From apprentice on the condition does not count.
    CHECK_EQ(Sold(Of(100, 50, 50, 0), 1, true, 42), 42);
    CHECK_EQ(Sold(Of(100, 50, 50, 0), 1, true, 41), 41);
    Deal master = Of(100, 50, 50, 0);
    master.byMaster = true;
    CHECK_EQ(Sold(master), 100);
    Sale much;
    much.deal = Of(100, 50, 50, 40);
    Settings generous;
    generous.prices.sell = 60;
    CHECK_EQ(SellingPrice(much, generous), 100); // Never more than the value.
    CHECK_EQ(TraderGold(800, false, GAME), 800);
    CHECK_EQ(TraderGold(800, true, GAME), 1300);
}
TEST_CASE("rules prices: haggling")
{
    CHECK(TakesOffer(20, 50, 50, 16, GAME));
    CHECK(!TakesOffer(20, 50, 50, 17, GAME));
    CHECK(TakesOffer(100, 50, 50, 30, GAME));
    CHECK(TakesOffer(5, 95, 90, 9, GAME));
    CHECK(!TakesOffer(5, 95, 90, 10, GAME));
    CHECK(TakesOffer(50, 50, 50, 0, GAME));
    CHECK(TakesOffer(0, 100, 0, 0, GAME)); // No haggle is always taken.
    CHECK(!TakesOffer(0, 100, 0, 1, GAME));
    // 16.36 is the most here. Both skills are cut.
    CHECK(TakesOffer(20, 50, 50, 16.3f, GAME) && !TakesOffer(20, 50, 50, 16.45f, GAME));
    CHECK(!TakesOffer(20.9f, 50, 50, 16.45f, GAME));
    CHECK(TakesOffer(20, 50.9f, 50, 16.3f, GAME));
    Settings half;
    half.prices.haggle = 0.5f;
    CHECK(TakesOffer(20, 50, 50, 18, half)); // Exactly 0 is enough.
    CHECK(!TakesOffer(20, 50, 50, 18.1f, half));
    CHECK(!TakesOffer(20, 50, 49, 16, GAME)); // Steps of ten from 10.
    CHECK_LIKE(LikingAfterDeal(250, GAME), 2.5);
    CHECK_LIKE(LikingAfterRefusal(GAME), -1);
}
TEST_CASE("rules prices: things with magic in them")
{
    CHECK_LIKE(ValueCharged(100, 50, 20, GAME), 128);
    CHECK_LIKE(ValueCharged(0, 50, 20, GAME), 0);
    CHECK_LIKE(ValueAlwaysOn(100, {{2, 10}, {3, 0}}, GAME), 135);
    CHECK_LIKE(ValueAlwaysOn(0, {{2, 10}}, GAME), 0);
    CHECK_LIKE(ValueOfScroll(10, 30, GAME), 25);
    CHECK_LIKE(ValueOfScroll(0, 30, GAME), 0);
}
TEST_CASE("rules prices: repairing")
{
    CHECK_EQ(RepairPrice(100, 0.5f, GAME), 45);
    CHECK_EQ(RepairPrice(103, 0.5f, GAME), 46); // 46.35
    CHECK_EQ(RepairPrice(110, 0.5f, GAME), 49); // 49.5
    CHECK_EQ(RepairPrice(100, 1.25f, GAME), 0);
    CHECK_EQ(RechargePrice(99.9f, GAME), 99);
    CHECK_EQ(RechargePrice(-5, GAME), 0);
    CHECK_EQ(HammerGives(5, 49, GAME), 9);
    CHECK_EQ(HammerGives(5, 50, GAME), 10);
    CHECK_LIKE(MostCondition(Step::Journeyman, GAME), 1);
    CHECK_LIKE(MostCondition(Step::Expert, GAME), 1.25);
    CHECK_LIKE(HammerBreaks(10, Step::Novice, GAME), 28);
    CHECK_LIKE(HammerBreaks(30, Step::Apprentice, GAME), 12);
    CHECK_LIKE(HammerBreaks(100, Step::Expert, GAME), 5);
    CHECK_LIKE(HammerBreaks(100, Step::Master, GAME), 0);
    CHECK_LIKE(HammerBreaks(200, Step::Novice, GAME), 0);
    CHECK(!MayRepairMagic(Step::Apprentice));
    CHECK(MayRepairMagic(Step::Journeyman));
}
