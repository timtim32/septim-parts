#include "Check.h"
#include "Exact.h"
#include "septim/particles/Timeline.h"

#include <cmath>
#include <limits>
#include <memory>
#include <string>

using namespace septim::particles;

namespace
{
std::shared_ptr<const Timeline> Made(const Births& births)
{
    std::string error;
    return Timeline::Make(births, error);
}

Births Fixed(float aSecond, double round)
{
    Births b;
    b.aSecond = {{0, aSecond}};
    b.end = round;
    return b;
}
} // namespace

TEST_CASE("exact: sine, cosine and fading are those of the standard library, but for the last digits")
{
    for (int i = -4000; i <= 4000; ++i)
    {
        const double a = i * 0.01237;
        const detail::SinCos sc = detail::SinCosOf(a);
        CHECK(std::fabs(sc.sin - std::sin(a)) < 1e-15);
        CHECK(std::fabs(sc.cos - std::cos(a)) < 1e-15);
        const double x = std::fabs(a);
        CHECK(std::fabs(detail::Fading(x) / std::exp(-x) - 1) < 1e-11);
    }
    const double none = std::numeric_limits<double>::quiet_NaN();
    CHECK_EQ(detail::SinCosOf(none).cos, 1);
    CHECK_EQ(detail::SinCosOf(1e30).sin, 0);
    CHECK_EQ(detail::Fading(none), 0);
    CHECK_EQ(detail::Fading(1e30), 0);
    CHECK_EQ(detail::Fading(0), 1);
    CHECK_EQ(detail::Fading(-5), 1);
}

TEST_CASE("timeline: particle n is born n / rate after the begin of the round")
{
    const auto t = Made(Fixed(7.3f, 2));
    REQUIRE(t);
    CHECK_EQ(t->BornInRound(), 14); // Of 14.6: the rest of a round is lost.
    for (int n = 1; n <= 14; ++n)
        CHECK(std::fabs(t->MomentOf(n) - n / 7.3) < 1e-6);
    CHECK_EQ(t->BornUntil(0), 0);
    CHECK_EQ(t->BornUntil(0.13), 0);
    CHECK_EQ(t->BornUntil(0.14), 1);
    CHECK_EQ(t->BornUntil(-3), 0);
    CHECK_EQ(t->BornUntil(9), 14);
}

TEST_CASE("timeline: a candle gives one particle in each round of 0.3 seconds")
{
    Births b = Fixed(5, 0.3);
    b.birthSwitch = {{0, 1}, {0.3, 0}};
    const auto t = Made(b);
    REQUIRE(t);
    CHECK_EQ(t->BornInRound(), 1);
    CHECK(std::fabs(t->MomentOf(1) - 0.2) < 1e-9);
    CHECK(t->Repeats());
    CHECK(std::fabs(t->Wrap(1024.25) - std::fmod(1024.25, 0.3)) < 1e-9);
}

TEST_CASE("timeline: the number in a round is rounded down, unless it is a whole number but for the last digits")
{
    // 8.9999991 and 29.9999995.
    CHECK_EQ(Made(Fixed(2.6999998092651367f, 3.3333332538604736))->BornInRound(), 8);
    Births b = Fixed(224.99998474121094f, 1);
    b.birthSwitch = {{0, 1}, {0.13333334028720856, 0}};
    const auto spray = Made(b);
    CHECK_EQ(spray->BornInRound(), 30);
    // The last one is born when the switch goes off, and not later.
    CHECK(spray->MomentOf(30) <= 0.13333334028720856 && spray->MomentOf(30) > 0.1333);
    CHECK_EQ(spray->BornUntil(0.1333), 29);
    CHECK_EQ(spray->BornUntil(0.13333334028720856), 30);
    CHECK_EQ(spray->BornUntil(0.5), 30);
    CHECK_EQ(spray->BornUntil(1), 30);
    for (const double whole : {10.0, 25.0, 64.0, 900.0})
    {
        CHECK_EQ(Made(Fixed(1, whole * (1 - 2.4e-8)))->BornInRound(), whole);
        CHECK_EQ(Made(Fixed(1, whole * (1 - 5e-8)))->BornInRound(), whole - 1);
        // Each comes once in every round, also when it is told in small steps.
        const auto t = Made(Fixed(1, whole * (1 - 2.4e-8)));
        CHECK_EQ(t->BornUntil(t->End()), whole);
        CHECK(t->MomentOf(whole) <= t->End());
    }
    CHECK_EQ(Made(Fixed(20, 1))->BornInRound(), 20);
    CHECK_EQ(Made(Fixed(640, 0.10000000149011612))->BornInRound(), 64);
}

TEST_CASE("timeline: five bursts of the game, with the births that were counted")
{
    struct Burst
    {
        float aSecond;
        double on, off, births;
    };
    // The numbers of the files are 32-bit ones.
    const Burst bursts[] = {{224.999985f, 0, 0.0666666701f, 15},
                            {3.21428561f, 0.333333343f, 5, 14},
                            {60, 0.333333343f, 1, 39},
                            {96.7741928f, 0.800000191f, 1.83333349f, 99},
                            {599.999695f, 5.33333349f, 5.66666698f, 200}};
    for (const Burst& burst : bursts)
    {
        Births b = Fixed(burst.aSecond, 6);
        b.birthSwitch = {{0, 0}, {burst.on, 1}, {burst.off, 0}};
        const auto t = Made(b);
        REQUIRE(t);
        CHECK_EQ(t->BornInRound(), burst.births);
        CHECK_EQ(t->BornUntil(burst.on), 0);
        CHECK_EQ(t->BornUntil(burst.off), burst.births);
        CHECK(t->MomentOf(burst.births) <= burst.off);
    }
}

TEST_CASE("timeline: as many as are asked for, or no more than a limit")
{
    Births b = Fixed(1e7f, 1);
    CHECK_EQ(Made(b)->BornInRound(), 1e7);
    b.mostASecond = 900;
    CHECK_EQ(Made(b)->BornInRound(), 900);
    b.aSecond = {{0, 1e30f}};
    CHECK_EQ(Made(b)->BornInRound(), 900);
    // From 0 to 1800: along the line up to the middle, then 900.
    b.aSecond = {{0, 0}, {1, 1800}};
    CHECK_EQ(Made(b)->BornInRound(), 675);
    CHECK_EQ(Made(b)->BornUntil(0.5), 225);
    CHECK(std::fabs(Made(b)->MomentOf(225 + 90) - 0.6) < 1e-9);
    // From far below 0 to far above: what lies between counts.
    b.aSecond = {{0, -9e8f}, {1, 9e8f}};
    CHECK_EQ(Made(b)->BornInRound(), 449); // The rise takes a hair of the half second.
    b.mostASecond = std::numeric_limits<float>::quiet_NaN();
    std::string error;
    CHECK(!Timeline::Make(b, error) && !error.empty());
    b = Fixed(20, 1);
    b.mostASecond = -5; // No limit.
    CHECK_EQ(Made(b)->BornInRound(), 20);
}

TEST_CASE("timeline: only what the switch lets through is born")
{
    Births b = Fixed(20, 1);
    b.birthSwitch = {{0, 0}, {0.25, 1}, {0.5, 0}, {1, 0}};
    const auto t = Made(b);
    REQUIRE(t);
    CHECK_EQ(t->BornInRound(), 5);
    CHECK_EQ(t->BornUntil(0.25), 0);
    CHECK(std::fabs(t->MomentOf(1) - 0.3) < 1e-9);
    CHECK(std::fabs(t->MomentOf(5) - 0.5) < 1e-9);
    b.birthSwitch = {{0, 0}};
    CHECK_EQ(Made(b)->BornInRound(), 0);
    CHECK(!Made(b)->Repeats());
}

TEST_CASE("timeline: along a line the surface under it counts, and only above 0")
{
    Births b = Fixed(0, 1);
    b.aSecond = {{0, 0}, {1, 40}};
    const auto up = Made(b);
    REQUIRE(up);
    CHECK_EQ(up->BornInRound(), 20);
    CHECK(std::fabs(up->MomentOf(5) - 0.5) < 1e-9); // 20 t^2 = 5
    b.aSecond = {{0, -40}, {1, 40}};
    const auto across = Made(b);
    REQUIRE(across);
    CHECK_EQ(across->BornInRound(), 10);
    CHECK_EQ(across->BornUntil(0.5), 0);
    b.aSecond = {{0, 40}, {1, -40}};
    CHECK_EQ(Made(b)->BornInRound(), 10);
    CHECK_EQ(Made(b)->BornUntil(0.5), 10);
    CHECK_EQ(Made(Fixed(-20, 1))->BornInRound(), 0);
    // Every particle has its own moment, in order, and counting up to it finds it.
    double last = 0;
    for (int n = 1; n <= 20; ++n)
    {
        const double m = up->MomentOf(n);
        CHECK(m > last);
        CHECK(up->BornUntil(m) >= n);
        CHECK(up->BornUntil(m - 1e-3) < n);
        last = m;
    }
}

TEST_CASE("timeline: births that climb to the last moment of a long round are all born")
{
    // A flash that the description names: nothing until 5.3 s, and from there up to 120 a second at the very end. The
    // moments are 32-bit numbers, and with those the surface is 1.999998.
    Births b;
    b.aSecond = {{0, 0}, {5.30000019f, 0}, {5.33333349f, 120}};
    b.end = 5.33333349f;
    b.once = true;
    const auto t = Made(b);
    REQUIRE(t);
    CHECK_EQ(t->BornInRound(), 2);
    CHECK_EQ(t->BornUntil(5.3), 0);
    CHECK_EQ(t->BornUntil(5.33), 1);
    CHECK_EQ(t->BornUntil(t->End()), 2);
    CHECK(t->MomentOf(1) > 5.32 && t->MomentOf(1) < 5.33);
    CHECK(t->MomentOf(2) > 5.333 && t->MomentOf(2) <= t->End());
    // Only what the rounding of the moments explains: here a thousandth of a birth is missing.
    b.aSecond.back().value = 119.94f;
    CHECK_EQ(Made(b)->BornInRound(), 1);
    // And births that do not change stay as they were counted: 1.999998 of them are 1.
    b.aSecond = {{0, 60}};
    b.birthSwitch = {{0, 0}, {5.30000019f, 1}};
    CHECK_EQ(Made(b)->BornInRound(), 1);
}

TEST_CASE("timeline: what makes no sense gives an error")
{
    const float none = std::numeric_limits<float>::quiet_NaN();
    const double endless = std::numeric_limits<double>::infinity();
    std::string error;
    const auto bad = [&](const Births& b)
    {
        error.clear();
        return !Timeline::Make(b, error) && !error.empty();
    };
    CHECK(bad(Fixed(none, 1)));
    CHECK(bad(Fixed(20, 0)));
    CHECK(bad(Fixed(20, -1)));
    CHECK(bad(Fixed(20, 1e-9)));
    CHECK(bad(Fixed(20, endless)));
    Births b = Fixed(20, 1);
    b.aSecond = {{1, 1}, {0, 1}};
    CHECK(bad(b));
    b.aSecond = {{0, 20}};
    b.birthSwitch = {{static_cast<double>(none), 1}};
    CHECK(bad(b));
    // No births at all, or a burst without a length, is no error.
    CHECK(Made(Births()) && Made(Births())->BornInRound() == 0);
    b = Fixed(20, 0);
    b.once = true;
    CHECK(Made(b) && Made(b)->BornInRound() == 0);
    // Several values at the same moment: a jump.
    b = Fixed(20, 1);
    b.aSecond = {{0, 10}, {0.5, 10}, {0.5, 30}, {1, 30}};
    CHECK_EQ(Made(b)->BornInRound(), 20);
}
