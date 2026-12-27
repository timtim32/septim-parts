// Whatever goes in, no crash and a finite number out.
#include "Page.h"

#include "septim/rules/Liking.h"
#include "septim/rules/Prices.h"
#include "septim/rules/Skills.h"
#include "septim/rules/Stealth.h"
#include "septim/rules/Values.h"
#include "septim/rules/Walking.h"

#include <limits>

using namespace septim::rules;

namespace
{
// Numbers that look like chance and are the same on every computer.
struct Odd
{
    std::uint32_t state = 1;
    std::uint32_t Next()
    {
        state = state * 1664525u + 1013904223u;
        return state >> 8;
    }
    float F()
    {
        constexpr float MOST = std::numeric_limits<float>::max(), END = std::numeric_limits<float>::infinity();
        const float odd[] = {0,      -0.0f, 1,      -1,   0.5f,  50,  100,  101,          -100,
                             1e-40f, 1e10f, -1e10f, MOST, -MOST, END, -END, std::nanf("")};
        return odd[Next() % (sizeof(odd) / sizeof(odd[0]))];
    }
    int I()
    {
        const int odd[] = {0, 1, -1, 5, 50, 100, 101, -100, 2147483647, -2147483647 - 1, 100000};
        return odd[Next() % (sizeof(odd) / sizeof(odd[0]))];
    }
    bool B() { return Next() % 2 == 0; }
    Step S() { return static_cast<Step>(Next() % 5); }
    template <class E> E Of(unsigned count) { return static_cast<E>(Next() % count); }
};

unsigned bad = 0;
void Fine(float x) { bad += std::isfinite(x) ? 0u : 1u; }

void AskAll(Odd& o, const Settings& s)
{
    Fine(Lucky(o.I(), o.I(), s));
    StepOf(o.I(), s);
    // Walking.
    Fine(WornWeightOf(o.F(), o.Of<Armour>(3), o.S(), s));
    Fine(WornWeight(o.F(), o.F(), o.F()));
    Fine(MostLoad(o.I(), s));
    IsTooHeavy(o.F(), o.I(), s);
    Fine(LoadOfOthers(o.F(), o.I(), s));
    Walker w;
    w.speed = o.I(), w.athletics = o.I(), w.worn = o.F(), w.drawn = o.B(), w.sneaks = o.B();
    Fine(WalkingSpeed(w, s));
    Fine(RunningSpeed(w, s));
    Fine(CreatureSpeed(o.I(), o.F(), s));
    Fine(SwimmingSpeed(w, o.F(), o.B(), s));
    Fine(FlyingSpeed(o.I(), o.F(), s));
    Fine(FollowingSpeed(o.F(), o.F(), o.F(), s));
    Fine(FarAwaySpeed(o.F(), o.B(), s));
    Fine(AnimationRate(o.F(), o.F(), s));
    Fine(SpeedInSight(o.F(), o.F(), o.F(), s));
    Fine(JumpHeight(o.I(), s));
    Fine(JumpSpeed(o.F(), o.F()));
    Fine(JumpCost(o.S(), o.F(), s));
    Fine(JumpSteering(o.I(), s));
    JumpWish j;
    j.acrobatics = o.I(), j.onWater = o.B(), j.sinceGround = o.F();
    LeapOf(j, s);
    Fine(FallDamage(o.F(), o.I(), s));
    Fine(FallDamageOfRider(o.F(), s));
    Fine(FallSeconds(o.F(), o.F(), s));
    Fine(BreathSeconds(o.I(), s));
    IsUnderWater(o.F(), o.F(), s);
    Fine(DrowningDamage(o.F(), s));
    MustSurface(o.F(), o.F(), o.F(), s);
    // Values.
    Layers l{o.F(), o.F(), o.F(), o.F()};
    Fine(Now(l));
    WholeNow(l, o.B());
    Wound(l, o.F(), {o.B(), o.B(), o.B()});
    Fine(l.wounds == 0 || std::isfinite(l.wounds) ? 0 : Now(l));
    Spend(l, o.F());
    Fine(Now(l));
    Fine(PlayerHealth(o.F(), o.F(), s));
    Fine(PlayerMagicka(o.F(), o.F(), s));
    Fine(MostFatigue(o.F(), o.F(), o.F(), o.F()));
    HealthByLevel(o.I(), o.I(), o.I(), o.B(), o.Of<ClassKind>(3), s);
    MagickaByLevel(o.I(), s);
    AttributeCase a;
    a.ofRace = o.I(), a.level = o.I(), a.mainSkills = o.I(), a.otherSkills = o.I(), a.first = o.B();
    Fine(AttributeByLevel(a, s));
    Fine(SkillByLevel(o.I(), o.B(), o.B(), o.I(), s));
    Fine(FatigueBack(o.I(), s));
    Fine(MagickaBack(o.I(), o.F(), false, false, s));
    Fine(AfterHours(o.Of<Passing>(2), o.F(), s).seconds);
    Fine(RunningCost(o.S(), o.F(), s));
    Fine(DrawnBowCost(o.S(), s));
    Fine(TiredFactor(o.F(), o.F(), s));
    // Skills.
    Fine(UsesNeeded(o.I(), o.B(), o.B(), s));
    Practice p{o.I(), o.F()};
    Use(p, o.F(), o.B(), o.B(), s);
    TrainingPrice(o.I(), s);
    MayTrain(o.I(), o.I(), o.I(), s);
    Rises r;
    for (int i = 0; i < 3; ++i)
        Count(r, o.Next() % 10, o.B(), s);
    TakeLevel(r);
    MoreFor(o.Next(), s);
    AfterRise(o.I(), o.Next(), s);
    Fine(HealthOfLevel(o.F(), o.I(), s));
    // Prices.
    Sale sale;
    sale.deal.value = o.F(), sale.deal.traderMercantile = o.F(), sale.deal.liking = o.I();
    sale.deal.haggle = o.F(), sale.deal.byMaster = o.B(), sale.condition = o.F(), sale.byNovice = o.B(),
    sale.gold = o.I();
    BuyingPrice(sale.deal, s);
    SellingPrice(sale, s);
    TraderGold(o.I(), o.B(), s);
    TakesOffer(o.F(), o.F(), o.I(), o.F(), s);
    Fine(LikingAfterDeal(o.I(), s));
    Fine(LikingAfterRefusal(s));
    Fine(ValueCharged(o.F(), o.F(), o.F(), s));
    Fine(ValueAlwaysOn(o.F(), {{o.F(), o.F()}, {o.F(), o.F()}}, s));
    Fine(ValueOfScroll(o.F(), o.F(), s));
    RepairPrice(o.F(), o.F(), s);
    RechargePrice(o.F(), s);
    HammerGives(o.I(), o.I(), s);
    Fine(MostCondition(o.S(), s));
    Fine(HammerBreaks(o.F(), o.S(), s));
    // Locks, pockets and being seen.
    Tumblers(o.I(), s);
    NeedsKey(o.I(), s);
    Fine(LockChance(o.I(), o.I(), s));
    LockOpens(o.F(), o.I());
    PocketChance(o.F(), o.F(), o.F(), s);
    Look k;
    k.watcherSneak = o.F(), k.watcherBlind = o.F(), k.sneak = o.F(), k.light = o.F(), k.boots = o.F();
    k.chameleon = o.F(), k.distance = o.F(), k.watcherHasNightEye = o.B(), k.moves = o.B(), k.runs = o.B();
    k.sneaks = o.B(), k.attacks = o.B(), k.freeSight = o.B(), k.outside = o.B(), k.watcherSleeps = o.B();
    Seen(k, s);
    // Liking.
    Acquaintance q;
    q.personality = o.I(), q.responsibility = o.I(), q.othersPersonality = o.I(), q.fame = o.F(), q.infamy = o.F();
    q.bounty = o.F(), q.race = o.F(), q.own = o.F(), q.groups = {{o.F(), o.I()}, {o.F(), o.I()}};
    const int liking = LikingOf(q, s);
    bad += liking >= 0 && liking <= 100 ? 0u : 1u;
    MostFromTalking(o.I(), o.I(), o.I(), s);
    Fine(ShareOfTalking(o.Of<Reaction>(4), o.S(), s));
    BribeCost(o.I(), o.I(), o.I(), o.I(), o.B(), s);
    BribeGives(o.I(), o.I(), o.I(), o.I(), s);
    const CrimeCosts costs = CostsOf(o.Of<Crime>(6), o.F(), s);
    Fine(costs.gold);
    Fine(costs.liking);
    RaisesAlarm(o.I(), o.I(), s);
    Fine(LikingOfWitness(o.F(), o.I()));
    Fine(LikingBackWhenPaid(o.F(), o.I(), o.B()));
    WishToFight(o.I(), o.I(), o.F(), o.I(), s);
}
} // namespace

// Many settings are 0 or 1 in the game, where one cannot see whether they are used.
TEST_CASE("rules: settings that do nothing in the game do something when they change")
{
    Settings s;
    s.walk.jumpCostLoad = 10;
    CHECK_LIKE(JumpCost(Step::Novice, 0.5f, s), 35);
    s.walk.fallDamage = 5;
    CHECK_LIKE(FallDamage(0.2f, 0, s), 26.25);
    s.walk.leastWeight = 30;
    Walker walker;
    walker.drawn = true;
    CHECK_LIKE(WalkingSpeed(walker, s), 101.2);
    s.values.fatigueBackEndurance = 0.1f;
    CHECK_LIKE(FatigueBack(50, s), 15);
    s.values.runLoad = 4;
    CHECK_LIKE(RunningCost(Step::Novice, 0.5f, s), 10);
    s.prices.hammerArmorer = 2;
    CHECK_EQ(HammerGives(5, 50, s), 15);
    s.prices.recharge = 2;
    CHECK_EQ(RechargePrice(10, s), 20);
    s.stealth.pocketVictim = 3;
    s.stealth.pocketValue = 4;
    CHECK_EQ(PocketChance(20, 10, 10, s), 52);
    s.stealth.stepsBoots = 2;
    s.stealth.soundThroughWalls = 0.5f;
    Look look;
    look.moves = true;
    look.boots = 9;
    look.freeSight = false;
    CHECK_EQ(Seen(look, s), 1); // Sound 25.6, and 0.6 counts as 1.
    look.freeSight = true;
    CHECK_EQ(Seen(look, s), 26); // 51.2
    s.liking.fightAggression = 2;
    CHECK_EQ(WishToFight(20, 20, 0, {}, s), 15);
    s.liking.fightFriend = 2;
    CHECK_EQ(WishToFight(20, 20, 0, 30, s), 50);
    s.liking.bribe = 2;
    CHECK_EQ(BribeGives(50, 50, 40, 40, s), 32);
    Acquaintance of;
    s.liking.personalityBase = 10;
    s.liking.othersPersonalityBase = 4;
    CHECK_EQ(LikingOf(of, s), 47);
    s.liking.race = 2;
    of.race = 5;
    CHECK_EQ(LikingOf(of, s), 57);
    s.liking.group = 0.5f;
    of.groups = {{10, 1}};
    CHECK_EQ(LikingOf(of, s), 72);
}

TEST_CASE("rules: strange numbers and strange settings give finite numbers")
{
    std::size_t count = 0;
    const Setting* const all = AllSettings(count);
    Odd odd;
    for (int round = 0; round < 20000; ++round)
    {
        Settings settings;
        // None strange, some, or all: also those that Set would refuse.
        if (round % 3 != 0)
            for (std::size_t i = 0; i < count; ++i)
                if (round % 3 == 2 || odd.Next() % 10 == 0)
                    all[i].of(settings) = odd.F();
        AskAll(odd, settings);
        if (bad != 0)
        {
            CHECK_EQ(round, -1);
            return;
        }
    }
    CHECK_EQ(bad, 0u);
}
