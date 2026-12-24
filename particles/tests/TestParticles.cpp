#include "Check.h"
#include "CountMemory.h"
#include "Made.h"
#include "Random.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

using namespace made;

namespace
{
bool Near(double a, double b, double within) { return std::fabs(a - b) <= within; }

bool Finite(const Drawn& d)
{
    float all[9];
    std::memcpy(all, &d, sizeof(all));
    return std::all_of(all, all + 9, [](float v) { return std::isfinite(v); });
}

std::vector<Drawn> All(const Copy& copy, std::size_t system = 0)
{
    std::vector<Drawn> all(copy.Living(system));
    copy.Write(system, all.data());
    return all;
}

std::uint64_t Digest(const std::vector<Drawn>& all)
{
    std::uint64_t h = 1469598103934665603ULL; // FNV-1a.
    for (const Drawn& d : all)
    {
        std::uint32_t bits[9];
        std::memcpy(bits, &d, sizeof(bits));
        for (const std::uint32_t b : bits)
            h = (h ^ b) * 1099511628211ULL;
    }
    return h;
}
} // namespace

TEST_CASE("particles: each is born at its own moment and flies from there, at any frame rate")
{
    for (const int rate : {30, 60, 144})
    {
        auto copy = CopyOf({Plain()});
        REQUIRE(copy);
        Run(*copy, 0.5, rate);
        CHECK(copy->Living(0) == 10 || copy->Living(0) == 9); // The tenth comes at 0.5 to the digit.
        for (std::size_t i = 0; i < copy->Living(0); ++i)
        {
            const Particle p = copy->Look(0, i);
            const double age = 0.5 - 0.05 * static_cast<double>(i + 1);
            CHECK(Near(p.age, age, 1e-5));
            CHECK(Near(p.place[2], 100 * age, 1e-3));
            CHECK_EQ(p.velocity.z, 100);
            CHECK_EQ(p.halfSide, 10);
        }
        Run(*copy, 3.51, rate);
        CHECK(copy->Living(0) >= 39 && copy->Living(0) <= 41); // One is born and one ends just here.
    }
}

TEST_CASE("particles: a pull along an axis gives 1.6 times its strength, at every length of step")
{
    for (const int rate : {4, 60, 144})
    {
        SystemDescription s = Plain();
        Rule pull{Pull{{1, 0, 0}, 0, false}, {}};
        pull.start.strength = 100;
        s.rules.insert(s.rules.begin() + 1, pull);
        auto copy = CopyOf({s});
        REQUIRE(copy);
        Run(*copy, 1, rate);
        const Particle p = copy->Look(0, 0);
        CHECK(Near(p.age, 0.95, 1e-5));
        CHECK(Near(p.velocity.x, 160 * 0.95, 1e-2));
        CHECK(Near(p.place[0], 80 * 0.95 * 0.95 + 160 * 0.95 / 120, 1e-2)); // Half a step ahead.
        CHECK(Near(p.place[2], 95, 1e-2));
    }
}

TEST_CASE("particles: decay weakens a pull by e to the power of the distance times it")
{
    // Heavy enough that it does not move away: one step of a hundredth of a second.
    for (const bool toward : {false, true})
    {
        SystemDescription s = Plain();
        s.births.aSecond = {{0, 500}};
        s.source.numbers.speed = 0;
        Rule pull{Pull{{0, 0, 1}, 0.02f, toward}, {}};
        pull.start.strength = 1;
        pull.start.place.at[0] = 30;
        pull.start.place.at[2] = 40;
        s.rules.push_back(pull);
        auto copy = CopyOf({s});
        REQUIRE(copy);
        copy->Step(For(0.01));
        const Particle p = copy->Look(0, 0); // 0.008 s old.
        const double speed = 1.6 * 0.008 * std::exp(-0.02 * (toward ? 50 : 40));
        CHECK(Near(p.velocity.z, speed * (toward ? 0.8 : 1), 1e-6));
        CHECK(Near(p.velocity.x, speed * (toward ? 0.6 : 0), 1e-6));
    }
}

TEST_CASE("particles: the frame rate does not show, also with a pull toward a node")
{
    auto a = CopyOf({Lively()}), b = CopyOf({Lively()}), c = CopyOf({Lively()});
    REQUIRE(a && b && c);
    Run(*a, 1.5, 30);
    Run(*b, 1.5, 60);
    Run(*c, 1.5, 144);
    REQUIRE(a->Living(0) == b->Living(0) && b->Living(0) == c->Living(0));
    CHECK(b->Living(0) > 15);
    for (std::size_t i = 0; i < b->Living(0); ++i)
    {
        const Particle p = a->Look(0, i), q = b->Look(0, i), r = c->Look(0, i);
        CHECK_EQ(p.life, q.life);
        CHECK_EQ(p.life, r.life);
        for (int k = 0; k < 3; ++k)
        {
            CHECK(Near(p.place[k], q.place[k], 1));
            CHECK(Near(r.place[k], q.place[k], 1));
        }
        CHECK(Near(p.colour.a, q.colour.a, 1e-4));
        CHECK(Near(r.halfSide, q.halfSide, 1e-3));
        CHECK(Near(r.angle, q.angle, 1e-3));
    }
}

TEST_CASE("particles: a step of a second goes where sixty short ones go")
{
    SystemDescription s = Lively();
    s.births.once = true;
    s.source.numbers.life = 5;
    auto one = CopyOf({s}), many = CopyOf({s});
    REQUIRE(one && many);
    Run(*one, 1, 1);
    Run(*one, 1, 1);
    Run(*many, 2, 60);
    REQUIRE(one->Living(0) == many->Living(0) && one->Living(0) > 15);
    for (std::size_t i = 0; i < one->Living(0); ++i)
        for (int k = 0; k < 3; ++k)
            CHECK(Near(one->Look(0, i).place[k], many->Look(0, i).place[k], 2));
}

TEST_CASE("particles: what they start with lies between the ends that were measured")
{
    SystemDescription s = Plain();
    s.room = 20000;
    s.births.aSecond = {{0, 900}};
    s.births.birthSwitch.clear();
    s.births.end = 30;
    s.births.once = true;
    s.source.shape = Cylinder{20, 40};
    s.source.numbers = {100, 40, 0.5f, 0.2f, 1, 0.3f, 10, 4, 40, 1};
    s.rules.push_back({Turn{2, 0.5f, 1, 0.25f, true}, {}});
    auto copy = CopyOf({s});
    REQUIRE(copy);
    for (int i = 0; i < 25; ++i)
        copy->Step(For(1));
    REQUIRE(copy->Living(0) > 19000);
    const auto check = [&](double middle, double spread, auto value)
    {
        double least = 1e30, most = -1e30, sum = 0;
        for (std::size_t i = 0; i < copy->Living(0); ++i)
        {
            const double v = value(copy->Look(0, i));
            least = std::min(least, v);
            most = std::max(most, v);
            sum += v;
        }
        CHECK(Near(least, middle - spread, spread * 0.02));
        CHECK(Near(most, middle + spread, spread * 0.02));
        CHECK(Near(sum / static_cast<double>(copy->Living(0)), middle, spread * 0.05));
    };
    const auto length = [](const Vec3& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); };
    check(100, 20, [&](const Particle& p) { return length(p.velocity); });
    check(10, 4, [](const Particle& p) { return p.halfSide; });
    check(40, 0.5, [](const Particle& p) { return p.life; });
    check(0.5, 0.2, [&](const Particle& p) { return std::acos(p.velocity.z / length(p.velocity)); });
    check(1, 0.3, [](const Particle& p) { return std::atan2(p.velocity.y, p.velocity.x); });
    check(2, 0.5, [](const Particle& p) { return std::fabs(p.turning); });
    // Where they were born: back along the way they came.
    const auto born = [](const Particle& p, int k)
    {
        const float v[3] = {p.velocity.x, p.velocity.y, p.velocity.z};
        return p.place[k] - v[k] * static_cast<double>(p.age);
    };
    check(0, 20, [&](const Particle& p) { return born(p, 2); });
    check(10, 10, [&](const Particle& p) { return std::hypot(born(p, 0), born(p, 1)); });
    std::size_t back = 0;
    for (std::size_t i = 0; i < copy->Living(0); ++i)
        back += copy->Look(0, i).turning < 0 ? 1U : 0U;
    CHECK(Near(static_cast<double>(back) / static_cast<double>(copy->Living(0)), 0.5, 0.02));
}

TEST_CASE("particles: colour runs over the part of the life, size in seconds")
{
    SystemDescription s = Plain();
    s.rules.push_back({ColourOverLife{{{0.25f, {1, 0, 0, 1}}, {0.75f, {0, 1, 0, 0.5f}}}}, {}});
    s.rules.push_back({GrowAndShrink{0.5f, 1}, {}});
    auto copy = CopyOf({s});
    REQUIRE(copy);
    Run(*copy, 2, 60);
    for (std::size_t i = 0; i < copy->Living(0); ++i)
    {
        const Particle p = copy->Look(0, i);
        const double part = std::clamp((p.age / 2 - 0.25) / 0.5, 0.0, 1.0);
        CHECK(Near(p.colour.r, 1 - part, 1e-5));
        CHECK(Near(p.colour.g, part, 1e-5));
        CHECK(Near(p.colour.a, 1 - part / 2, 1e-5));
        CHECK(Near(p.halfSide, 10 * std::max(0.001, std::min({1.0, p.age / 0.5, 2.0 - p.age})), 1e-4));
    }
}

TEST_CASE("particles: a model of twice the size takes path and picture along, not the life")
{
    for (const bool stays : {true, false})
    {
        SystemDescription s = Lively();
        s.staysInWorld = stays;
        auto one = CopyOf({s}), two = CopyOf({s});
        REQUIRE(one && two);
        StepInput large = For(1.0 / 60);
        large.model.scale = 2;
        for (int i = 0; i < 60; ++i)
        {
            one->Step(For(1.0 / 60));
            two->Step(large);
        }
        REQUIRE(one->Living(0) == two->Living(0));
        for (std::size_t i = 0; i < one->Living(0); ++i)
        {
            const Particle p = one->Look(0, i), q = two->Look(0, i);
            CHECK_EQ(p.life, q.life);
            CHECK(Near(q.halfSide, 2 * p.halfSide, 1e-4));
            CHECK(Near(q.velocity.z, 2 * p.velocity.z, 0.1));
            for (int k = 0; k < 3; ++k)
                CHECK(Near(q.place[k], 2 * p.place[k], 0.1));
        }
    }
}

TEST_CASE("particles: they stay in the world or move with the model, and are born along its way")
{
    for (const bool stays : {true, false})
    {
        SystemDescription s = Plain();
        s.staysInWorld = stays;
        auto copy = CopyOf({s});
        REQUIRE(copy);
        StepInput input = For(0.5);
        copy->Step(For(0));
        input.model.at[0] = 50; // 100 a second.
        copy->Step(input);
        for (std::size_t i = 0; i < copy->Living(0); ++i)
        {
            const Particle p = copy->Look(0, i);
            CHECK(Near(p.place[0], stays ? 100 * (0.5 - p.age) : 50, 1e-3));
            CHECK(Near(p.place[2], 100 * p.age, 1e-3));
        }
        // Turned on its side, only what moves along turns too.
        const float side[9] = {1, 0, 0, 0, 0, -1, 0, 1, 0};
        input.seconds = 0;
        std::copy(side, side + 9, input.model.turned);
        const Particle before = copy->Look(0, 0);
        copy->Step(input);
        const Particle after = copy->Look(0, 0);
        CHECK(Near(after.place[2], stays ? before.place[2] : 0, 1e-3));
        CHECK(Near(after.place[1], stays ? 0 : -before.place[2], 1e-3));
    }
}

TEST_CASE("particles: far from the middle of the world a slow flame still moves")
{
    SystemDescription s = Plain();
    s.source.numbers.speed = 1.2f;
    auto copy = CopyOf({s});
    REQUIRE(copy);
    StepInput input = For(1.0 / 144);
    input.model.at[2] = 200000;
    for (int i = 0; i < 144; ++i)
        copy->Step(input);
    const Particle p = copy->Look(0, 0);
    CHECK(Near(p.place[2] - 200000, 1.2 * p.age, 1e-4));
    std::vector<Drawn> drawn(copy->Living(0));
    const double origin[3] = {0, 0, 200000};
    copy->Write(0, drawn.data(), origin);
    CHECK(Near(drawn[0].place[2], 1.2 * p.age, 1e-4));

    // And one that is left behind by a fast ball stays where it was.
    s = Plain();
    s.source.numbers.life = 60;
    auto ball = CopyOf({s});
    REQUIRE(ball);
    ball->Step(For(0.06));
    for (int i = 1; i <= 100; ++i)
    {
        input.seconds = 0.01;
        input.model.at[2] = 0;
        input.model.at[0] = 1000.0 * i;
        ball->Step(input);
    }
    CHECK(Near(ball->Look(0, 0).place[0], 0, 0.01));
    CHECK(Near(ball->Look(0, 0).place[2], 101, 0.05));
}

TEST_CASE("particles: a full system waits until one ends, however many are asked for")
{
    for (const float rate : {200.0f, 1e7f, 1e30f})
    {
        SystemDescription s = Plain();
        s.room = 10;
        s.births.aSecond = {{0, rate}};
        auto copy = CopyOf({s});
        REQUIRE(copy);
        Run(*copy, 1.9, 60);
        CHECK_EQ(copy->Living(0), 10U);
        CHECK(copy->Look(0, 9).age > 1.8); // The first ten are still there.
        Run(*copy, 0.2, 60);
        CHECK_EQ(copy->Living(0), 10U);
        CHECK(copy->Look(0, 9).age < 0.2);
        // And so on. Between a life and the next a place is empty for a moment.
        int most = 0, full = 0;
        for (int i = 0; i < 600; ++i)
        {
            copy->Step(For(0.1));
            most = std::max(most, static_cast<int>(copy->Living(0)));
            full += copy->Living(0) == 10 ? 1 : 0;
        }
        CHECK_EQ(most, 10);
        CHECK(full > 500);
    }
}

TEST_CASE("particles: a place that comes free within a step is taken from then on, not earlier")
{
    SystemDescription s = Plain();
    s.room = 1;
    s.births.aSecond = {{0, 100}};
    s.births.birthSwitch.clear();
    s.source.numbers.life = 1;
    auto copy = CopyOf({s});
    REQUIRE(copy);
    copy->Step(For(0.9));
    REQUIRE(copy->Living(0) == 1);
    CHECK(Near(copy->Look(0, 0).age, 0.89, 1e-5));
    copy->Step(For(0.5)); // The first ends at 1.01.
    REQUIRE(copy->Living(0) == 1);
    CHECK(Near(copy->Look(0, 0).age, 0.385, 0.0051));
    // It stays empty for half a step of 1/60 s.
    s.births.aSecond = {{0, 1000}};
    auto dense = CopyOf({s});
    REQUIRE(dense);
    dense->Step(For(0.9));
    dense->Step(For(0.5)); // The first ends at 1.001, so the next comes at 1.01.
    REQUIRE(dense->Living(0) == 1);
    CHECK(Near(dense->Look(0, 0).age, 0.39, 0.0006));
}

TEST_CASE("particles: a full system keeps the time of its births at every frame rate")
{
    // Room for 10 with a life of half a second and 29 births a second: 10 of 14.5 fit. A place is empty from the end of
    // a life to the first birth half a step of 1/60 s later or more, so for 0.0172 s. The frame rates are odd ones, so
    // that the looks do not fall on the same moments of every round.
    for (const double rate : {10.3, 29.7, 60.1, 143.3})
    {
        SystemDescription s = Plain();
        s.room = 10;
        s.births.aSecond = {{0, 29}};
        s.source.numbers.life = 0.5f;
        auto copy = CopyOf({s});
        REQUIRE(copy);
        double sum = 0;
        const int steps = static_cast<int>(60 * rate);
        for (int i = 0; i < steps; ++i)
        {
            copy->Step(For(1 / rate));
            sum += static_cast<double>(copy->Living(0));
        }
        CHECK(Near(sum / steps, 9.6, 0.15));
    }
}

TEST_CASE("particles: a limit of births gives the same number at every frame rate")
{
    for (const int rate : {30, 60, 144})
    {
        SystemDescription s = Plain();
        s.room = 2000;
        s.births.aSecond = {{0, 1200}};
        s.births.birthSwitch.clear();
        auto all = CopyOf({s});
        s.births.mostASecond = 900;
        auto some = CopyOf({s});
        REQUIRE(all && some);
        Run(*all, 0.5, rate);
        Run(*some, 0.5, rate);
        CHECK(Near(static_cast<double>(all->Living(0)), 600, 1));
        CHECK(Near(static_cast<double>(some->Living(0)), 450, 1));
        CHECK(Near(some->Look(0, 0).age, 0.5 - 1.0 / 900, 1e-4));
    }
}

TEST_CASE("particles: gaps, menus and a clock that goes back")
{
    const auto started = [](bool once)
    {
        SystemDescription s = Plain();
        s.births.once = once;
        auto copy = CopyOf({s});
        if (copy)
            Run(*copy, 1.5, 60);
        return copy;
    };
    // Longer than a life, with births that repeat: as if no time had passed.
    auto flame = started(false);
    REQUIRE(flame);
    const std::size_t living = flame->Living(0);
    const Particle before = flame->Look(0, 0);
    flame->Step(For(30));
    CHECK_EQ(flame->Living(0), living);
    CHECK_EQ(flame->Look(0, 0).age, before.age);
    CHECK_EQ(flame->Look(0, 0).place[2], before.place[2]);
    // Shorter: older and further, and births as if it had run on.
    flame->Step(For(1));
    CHECK(flame->Living(0) >= 39 && flame->Living(0) <= 41);
    double youngest = 1;
    for (std::size_t i = 0; i < flame->Living(0); ++i)
        youngest = std::min<double>(youngest, flame->Look(0, i).age);
    CHECK(youngest < 0.051);
    // A menu.
    const std::uint64_t still = Digest(All(*flame));
    flame->Step(For(0));
    CHECK_EQ(Digest(All(*flame)), still);
    // The clock goes back.
    flame->Step(For(-1));
    CHECK_EQ(flame->Living(0), 0U); // And births go on from a second earlier, here at the same place in the round.
    Run(*flame, 0.51, 60);
    CHECK_EQ(flame->Living(0), 10U);
    // Births go on from the earlier moment: of a burst of 20 in a second, those after 0.3 s come again.
    SystemDescription once = Plain();
    once.births.once = true;
    auto back = CopyOf({once});
    REQUIRE(back);
    Run(*back, 0.61, 100);
    back->Step(For(-0.3));
    CHECK_EQ(back->Living(0), 0U);
    Run(*back, 1, 100);
    CHECK_EQ(back->Living(0), 14U);
    // Longer than the life, but not than the longest that chance may give, is a gap too.
    SystemDescription varied = Plain();
    varied.source.numbers.lifeVariation = 2;
    auto uneven = CopyOf({varied});
    REQUIRE(uneven);
    Run(*uneven, 1.5, 60);
    const std::uint64_t held = Digest(All(*uneven));
    uneven->Step(For(2.5));
    CHECK_EQ(Digest(All(*uneven)), held);
    // Births that do not repeat: time goes on.
    auto burst = started(true);
    REQUIRE(burst);
    CHECK_EQ(burst->Living(0), 20U);
    burst->Step(For(30));
    CHECK_EQ(burst->Living(0), 0U);
    // After a load: twenty steps of 15 seconds.
    auto loaded = started(false);
    REQUIRE(loaded);
    for (int i = 0; i < 20; ++i)
        loaded->Step(For(15));
    CHECK_EQ(loaded->Living(0), living);
}

TEST_CASE("particles: from the start, stopping, and another timeline")
{
    auto copy = CopyOf({Plain()});
    REQUIRE(copy);
    Run(*copy, 1.28, 100);
    copy->Reset();
    CHECK_EQ(copy->Living(0), 0U);
    CHECK(!copy->BoundsOf(0));
    Run(*copy, 0.51, 100);
    REQUIRE(copy->Living(0) == 10);
    CHECK(Near(copy->Look(0, 0).age, 0.49, 1e-5)); // At 1.3 s, as if nothing had happened.
    copy->Stop(0);
    Run(*copy, 1, 60);
    CHECK_EQ(copy->Living(0), 10U);
    Run(*copy, 1.1, 60);
    CHECK_EQ(copy->Living(0), 0U);

    std::string error;
    Births births;
    births.aSecond = {{0, 100}};
    births.once = true;
    const auto burst = Timeline::Make(births, error);
    REQUIRE(burst);
    copy->Play(0, burst, 0.5); // Half of it is over.
    Run(*copy, 1, 60);
    CHECK_EQ(copy->Living(0), 50U);
    copy->Play(0, burst, 0);
    Run(*copy, 0.505, 60);
    copy->Reset(); // Halfway: the other half still comes.
    CHECK_EQ(copy->Living(0), 0U);
    Run(*copy, 1, 60);
    CHECK_EQ(copy->Living(0), 50U);
    copy->Reset(); // It has finished, so it stays silent,
    Run(*copy, 1, 60);
    CHECK_EQ(copy->Living(0), 0U);
    copy->Play(0, burst, 0); // until it is started.
    Run(*copy, 1, 60);
    CHECK(copy->Living(0) == 100 || copy->Living(0) == 99);
}

TEST_CASE("particles: a flash at the very end of its round shows both of its particles, at any frame rate")
{
    SystemDescription flash = Plain();
    flash.births = Births();
    flash.births.aSecond = {{0, 0}, {5.30000019f, 0}, {5.33333349f, 120}};
    flash.births.end = 5.33333349f;
    flash.births.once = true;
    for (const int rate : {24, 30, 60, 144})
    {
        auto copy = CopyOf({flash});
        REQUIRE(copy);
        Run(*copy, 5.25, rate);
        CHECK_EQ(copy->Living(0), 0U);
        Run(*copy, 0.25, rate);
        CHECK_EQ(copy->Living(0), 2U);
    }
}

TEST_CASE("particles: how long an effect lasts")
{
    std::string error;
    Description d;
    d.systems = {Plain(), Plain()};
    CHECK(std::isinf(Effect::Make(d, error)->Length()));
    d.systems[0].births.once = d.systems[1].births.once = true;
    d.systems[1].births.birthSwitch = {{0, 1}, {0.5, 0}};
    d.systems[1].source.numbers.lifeVariation = 0.6f;
    CHECK(Near(Effect::Make(d, error)->Length(), 3, 1e-6));
    d.systems[1].source.numbers.life = 3;
    CHECK(Near(Effect::Make(d, error)->Length(), 0.5 + 3.3, 1e-6));
    CHECK_EQ(Effect::Make(Description(), error)->Length(), 0);
}

TEST_CASE("particles: one copy can be changed without the others")
{
    std::string error;
    Description d;
    d.systems = {Plain()};
    const auto effect = Effect::Make(d, error);
    REQUIRE(effect);
    auto one = Copy::Make(effect, 1, error), two = Copy::Make(effect, 1, error);
    REQUIRE(one && two);
    two->Now(0).speedScale = 0.5f;
    two->Now(0).sizeScale = 3;
    two->Now(0).lifeScale = 2;
    Run(*one, 0.5, 60);
    Run(*two, 0.5, 60);
    CHECK_EQ(one->Look(0, 0).velocity.z, 100);
    CHECK_EQ(two->Look(0, 0).velocity.z, 50);
    CHECK_EQ(two->Look(0, 0).halfSide, 30);
    CHECK_EQ(two->Look(0, 0).life, 4);
    // Rules on and off.
    two->Now(0).rules[1].on = false;
    const Particle before = two->Look(0, 0);
    Run(*two, 0.5, 60);
    CHECK_EQ(two->Look(0, 0).place[2], before.place[2]);
    CHECK_EQ(two->Look(0, 0).velocity.z, 0);
    two->Now(0).rules[0].on = false;
    Run(*two, 20, 60);
    CHECK_EQ(two->Living(0), 200U); // Nothing ends, and no more fit.
}

TEST_CASE("particles: the box holds every picture, however it is turned")
{
    for (const bool stays : {true, false})
    {
        SystemDescription s = Lively();
        s.staysInWorld = stays;
        auto copy = CopyOf({s});
        REQUIRE(copy);
        StepInput input = For(0.1);
        input.model.at[1] = 1000;
        input.model.scale = 3;
        for (int i = 0; i < 30; ++i)
            copy->Step(input);
        const auto box = copy->BoundsOf(0);
        REQUIRE(box);
        double least = 1e30;
        for (std::size_t i = 0; i < copy->Living(0); ++i)
        {
            const Particle p = copy->Look(0, i);
            for (int k = 0; k < 3; ++k)
            {
                CHECK(box->least[k] <= p.place[k] - 1.414 * p.halfSide);
                CHECK(box->most[k] >= p.place[k] + 1.414 * p.halfSide);
            }
            least = std::min(least, p.place[1] - 1.4143 * p.halfSide);
        }
        CHECK(box->least[1] >= least); // And no larger than needed.
    }
}

TEST_CASE("particles: the same seed gives the same bits, on every computer and any number of threads")
{
    const auto digest = [](int threads)
    {
        auto copy = CopyOf({Lively(), Lively(), Plain(), Lively()}, 7);
        if (!copy)
            return std::uint64_t{0};
        std::vector<std::thread> workers;
        for (int t = 0; t < threads; ++t)
            workers.emplace_back(
                [&copy, t, threads]
                {
                    for (std::size_t s = static_cast<std::size_t>(t); s < copy->Systems();
                         s += static_cast<std::size_t>(threads))
                        for (int i = 0; i < 200; ++i)
                            copy->Step(s, For(1.0 / 60));
                });
        for (std::thread& w : workers)
            w.join();
        std::uint64_t all = 0;
        for (std::size_t s = 0; s < copy->Systems(); ++s)
            all = all * 31 + Digest(All(*copy, s));
        return all;
    };
    const std::uint64_t one = digest(1);
    CHECK_EQ(digest(2), one);
    CHECK_EQ(digest(4), one);
    CHECK_EQ(one,
             std::uint64_t{7867152517563818879U}); // Change this number only when the particles are meant to change.
    auto a = CopyOf({Lively()}, 1), b = CopyOf({Lively()}, 2);
    REQUIRE(a && b);
    Run(*a, 1, 60);
    Run(*b, 1, 60);
    CHECK(Digest(All(*a)) != Digest(All(*b)));
}

// A step works out anew only what the game changed. One copy here is told of a wind that no rule asks for, another one
// in every step, so it works out everything each time. Whatever the game does, both must give the same.
TEST_CASE("particles: what stands still is not worked out again, and that never shows")
{
    SystemDescription carried = Lively();
    Rule drag{Drag{{0, 0, 1}, 0.1f, 50, 200}, {}};
    Rule along{Pull{{1, 0, 0}, 0}, {}};
    along.start.strength = 20;
    carried.rules.insert(carried.rules.end() - 1, {drag, along, {SpeedOfCarrier{0.5f}, {}}});
    SystemDescription inside = carried;
    inside.staysInWorld = false;
    SystemDescription few = Plain(); // Empty now and then.
    few.births.aSecond = {{0, 1}};
    few.births.end = 3;
    few.source.numbers.life = 0.5f;
    few.rules.push_back(along);
    SystemDescription lines = Plain();
    lines.source.shape = Lines{{{{0, 0, 0}, {50, 0, 0}}, {{0, 9, 0}, {0, 9, 80}}}};
    const std::vector<SystemDescription> all{carried, inside, few, lines, Plain()};
    auto quick = CopyOf(all, 5), whole = CopyOf(all, 5), left = CopyOf(all, 5);
    REQUIRE(quick && whole && left);

    // What a game may do, each at a step of its own, with rest before and after it.
    const std::vector<std::function<void(Copy&, StepInput&)>> changes{
        [](Copy&, StepInput& input) { input.model.at[0] += 40; },
        [](Copy&, StepInput& input) { input.model.at[1] += 9000; },
        [](Copy&, StepInput& input) { input.model.scale = 1.5f; },
        [](Copy& c, StepInput&) { c.Now(0).place.at[2] += 30; },
        [](Copy& c, StepInput&) { c.Now(1).place.at[2] += 30; },
        [](Copy& c, StepInput&) { c.Now(2).sourcePlace.at[1] -= 12; },
        [](Copy& c, StepInput&) { c.Now(0).rules[4].place.at[0] += 70; },
        [](Copy& c, StepInput&) { c.Now(1).rules[4].strength = -50; },
        [](Copy& c, StepInput&) { c.Now(0).rules[5].on = false; },
        [](Copy& c, StepInput&) { c.Now(2).rules.back().on = false; },
        [](Copy& c, StepInput&) { c.Now(2).rules.back().strength = std::numeric_limits<float>::quiet_NaN(); },
        [](Copy& c, StepInput&) { c.Now(0).rules[5].on = true; },
        [](Copy& c, StepInput&) { c.Now(0).rules.resize(3); },
        [](Copy& c, StepInput&) { c.Now(3).lines[1].to.x += 25; },
        [](Copy& c, StepInput&) { c.Now(4).source.speed = 10; },
        [](Copy& c, StepInput&) { c.Now(4).sizeScale = 3; },
        [](Copy& c, StepInput&) { c.Reset(); },
        [](Copy& c, StepInput&) { c.Play(4, nullptr, 0); },
        [](Copy& c, StepInput&)
        {
            Births births;
            births.aSecond = {{0, 60}};
            std::string error;
            c.Play(4, Timeline::Make(births, error), 0.25);
        },
        [](Copy&, StepInput& input) { input.model.at[2] = std::numeric_limits<double>::quiet_NaN(); },
        [](Copy&, StepInput& input) { input.model = Place(); }};
    StepInput inputs[3];
    const auto step = [&](Copy& copy, StepInput& input, int i)
    {
        const std::size_t change = static_cast<std::size_t>(i / 40);
        if (i % 40 == 20 && &copy != &*left)
            changes[change](copy, input);
        input.seconds = i % 40 == 5 ? 0.3 : i % 40 == 10 ? 0 : i % 400 == 15 ? -0.1 : 1.0 / 60;
        if (&copy == &*whole)
            input.wind.x = i % 2 ? 0.5f : 0.25f;
        copy.Step(input);
    };
    int apart = 0;
    for (int i = 0; i < 40 * static_cast<int>(changes.size()); ++i)
    {
        step(*quick, inputs[0], i);
        step(*whole, inputs[1], i);
        step(*left, inputs[2], i);
        for (std::size_t s = 0; s < all.size(); ++s)
        {
            const std::uint64_t one = Digest(All(*quick, s));
            apart += one != Digest(All(*whole, s)) ? 1 : 0;
            // Each of the changes shows, so this test would see one that is missed. The last places and scales stay.
            if (i == 30 && s == 0)
                CHECK(one != Digest(All(*left, s)));
        }
    }
    CHECK_EQ(apart, 0);
}

TEST_CASE("particles: another timeline from the very moment of the last one counts its own births")
{
    SystemDescription many = Plain();
    many.births.aSecond = {{0, 600}};
    auto copy = CopyOf({many});
    Births births;
    births.aSecond = {{0, 60}};
    births.once = true;
    std::string error;
    const auto calm = Timeline::Make(births, error);
    REQUIRE(copy && calm);
    double moment = 0;
    for (int i = 0; i < 30; ++i, moment += 1.0 / 60)
        copy->Step(For(1.0 / 60));
    copy->Reset();
    copy->Play(0, calm, moment);
    Run(*copy, 1, 60);
    CHECK_EQ(copy->Living(0), 30U);
}

TEST_CASE("particles: a rule by which nobody leaves others changes nothing")
{
    SystemDescription with = Lively();
    with.rules.insert(with.rules.begin() + 1, {LeaveOthers{0, 1, 1, 1, 0, 0, 1, 0}, {}});
    auto a = CopyOf({Lively()}, 3), b = CopyOf({with}, 3);
    REQUIRE(a && b);
    for (int i = 0; i < 300; ++i)
    {
        a->Step(For(i % 40 == 7 ? 0.4 : 1.0 / 60));
        b->Step(For(i % 40 == 7 ? 0.4 : 1.0 / 60));
        CHECK_EQ(Digest(All(*a)), Digest(All(*b)));
    }
}

TEST_CASE("particles: stepping and writing ask for no memory")
{
    SystemDescription full = Lively();
    full.births.aSecond = {{0, 1e6f}};
    auto copy = CopyOf({Lively(), full});
    REQUIRE(copy);
    std::vector<Drawn> drawn(200);
    const long before = MemoryAsked();
    for (int i = 0; i < 500; ++i)
    {
        copy->Step(For(i % 50 == 0 ? 1.0 : 1.0 / 60));
        copy->Write(0, drawn.data());
        copy->Write(1, drawn.data());
        if (i == 300)
            copy->Reset();
    }
    const long asked = MemoryAsked() - before; // Not inside the check, which asks for memory itself.
    CHECK_EQ(asked, 0);
}

TEST_CASE("extremes: a description that cannot be gives an error or stays empty")
{
    const float none = std::numeric_limits<float>::quiet_NaN(), endless = std::numeric_limits<float>::infinity();
    const auto bad = [](auto change)
    {
        SystemDescription s = Lively();
        change(s);
        std::string error;
        Description d;
        d.systems = {s};
        return !Effect::Make(d, error) && !error.empty();
    };
    for (const float v : {none, endless, -endless, 1e30f})
    {
        CHECK(bad([&](SystemDescription& s) { s.source.numbers.speed = v; }));
        CHECK(bad([&](SystemDescription& s) { s.source.numbers.lifeVariation = v; }));
        CHECK(bad([&](SystemDescription& s) { s.source.shape = Cylinder{v, 1}; }));
        CHECK(bad([&](SystemDescription& s) { s.source.shape = Box{1, 1, v}; }));
        CHECK(bad([&](SystemDescription& s) { s.source.colour.a = v; }));
        CHECK(bad([&](SystemDescription& s) { s.place.at[1] = static_cast<double>(v); }));
        CHECK(bad([&](SystemDescription& s) { s.place.turned[4] = v; }));
        CHECK(bad([&](SystemDescription& s) { s.place.scale = v; }));
        for (std::size_t i = 1; i < 5; ++i)
            CHECK(bad([&](SystemDescription& s) { s.rules[i].start.strength = v; }));
        CHECK(bad([&](SystemDescription& s) { s.rules[1].kind = ColourOverLife{{{v, {}}}}; }));
        CHECK(bad([&](SystemDescription& s) { s.rules[1].kind = GrowAndShrink{0, v}; }));
        CHECK(bad([&](SystemDescription& s) { s.rules[1].kind = Turn{0, 0, v, 0, false}; }));
        CHECK(bad([&](SystemDescription& s) { s.rules[1].kind = Pull{{0, v, 0}, 0, false}; }));
    }
    CHECK(bad([](SystemDescription& s) { s.rules[1].kind = ColourOverLife(); }));
    CHECK(bad([](SystemDescription& s) { s.rules[1].kind = ColourOverLife{{{1, {}}, {0, {}}}}; }));
    CHECK(bad([](SystemDescription& s) { s.room = std::numeric_limits<int>::max(); }));
    std::string error;
    Description many;
    many.systems.assign(MOST_SYSTEMS + 1, Plain());
    CHECK(!Effect::Make(many, error) && !error.empty());
    many.systems.assign(11, Plain());
    for (SystemDescription& s : many.systems)
        s.room = MOST_ROOM;
    CHECK(!Effect::Make(many, error) && !error.empty());
    CHECK(!Copy::Make(nullptr, 1, error) && !error.empty());

    // No room, no life, no births, no rules.
    for (int i = 0; i < 5; ++i)
    {
        SystemDescription s = Plain();
        if (i == 0)
            s.room = 0;
        if (i == 1)
            s.room = -5;
        if (i == 2)
            s.source.numbers.life = 0;
        if (i == 3)
            s.source.numbers.life = -1;
        if (i == 4)
            s.births.aSecond.clear();
        auto copy = CopyOf({s});
        REQUIRE(copy);
        Run(*copy, 2, 60);
        copy->Step(For(100));
        CHECK_EQ(copy->Living(0), 0U);
    }
    SystemDescription bare = Plain();
    bare.rules.clear();
    auto copy = CopyOf({bare});
    REQUIRE(copy);
    Run(*copy, 30, 10);
    CHECK_EQ(copy->Living(0), 200U);
    auto nothing = CopyOf({});
    REQUIRE(nothing);
    nothing->Step(For(1));
}

TEST_CASE("extremes: what the game sets to no number goes back to the description")
{
    const float none = std::numeric_limits<float>::quiet_NaN();
    auto spoilt = CopyOf({Lively()}), whole = CopyOf({Lively()});
    REQUIRE(spoilt && whole);
    SystemNow& now = spoilt->Now(0);
    now.place.at[0] = std::numeric_limits<double>::infinity();
    now.sourcePlace.turned[3] = none;
    now.source.life = none;
    now.speedScale = now.sizeScale = now.lifeScale = none;
    now.rules[4].strength = none;
    now.rules[4].place.scale = none;
    Run(*spoilt, 1, 60);
    Run(*whole, 1, 60);
    CHECK_EQ(Digest(All(*spoilt)), Digest(All(*whole)));
    CHECK(whole->Living(0) > 10);
}

TEST_CASE("extremes: whatever the game hands over, the particles stay numbers and within their room")
{
    const double odd[] = {0,
                          -0.0,
                          1,
                          -1,
                          1e-30,
                          1e-7,
                          0.01,
                          0.3,
                          15,
                          1e5,
                          1e9,
                          -1e9,
                          1e30,
                          1e300,
                          std::numeric_limits<double>::quiet_NaN(),
                          std::numeric_limits<double>::infinity(),
                          -std::numeric_limits<double>::infinity()};
    int made = 0;
    for (std::uint64_t round = 0; round < 1500; ++round)
    {
        detail::Random random(99, round);
        const auto any = [&](double usual, double chance)
        {
            const double r = random.Next(), which = random.Next(), sign = random.Next();
            return r < chance ? odd[static_cast<std::size_t>(which * 17)] : usual * (2.2 * sign - 0.2);
        };
        // Often a wild description, always wild steps.
        const double chance = round % 3 == 0 ? 0 : 0.04;
        const auto f = [&](double usual) { return static_cast<float>(any(usual, chance)); };
        SystemDescription s = Lively();
        s.staysInWorld = random.Next() < 0.5;
        s.room = static_cast<int>(random.Next() * 60);
        s.source.numbers = {f(100), f(100), f(3), f(3), f(3), f(3), f(20), f(20), f(1), f(1)};
        s.births.aSecond = {{0, f(100)}, {0.5, f(1000)}};
        s.births.begin = any(0.1, chance);
        s.births.end = s.births.begin + any(1, chance);
        s.births.once = random.Next() < 0.5;
        s.rules[2].kind = GrowAndShrink{f(1), f(1)};
        s.rules[4].kind = Pull{{f(1), f(1), f(1)}, f(0.1), random.Next() < 0.5};
        s.rules[4].start.strength = f(1000);
        s.rules[4].start.place.scale = f(1);
        s.place.scale = f(1);
        auto copy = CopyOf({s}, round);
        if (!copy)
            continue;
        ++made;
        for (int step = 0; step < 60; ++step)
        {
            StepInput input;
            input.seconds = any(0.05, 0.1);
            input.model.at[0] = any(100, 0.02);
            input.model.scale = static_cast<float>(any(1, 0.02));
            input.model.turned[4] = static_cast<float>(any(1, 0.02));
            if (step % 10 == 5)
            {
                copy->Now(0).source.speed = static_cast<float>(any(100, 0.2));
                copy->Now(0).lifeScale = static_cast<float>(any(1, 0.2));
                copy->Now(0).rules[4].place.at[0] = any(100, 0.2);
                copy->Now(0).rules.resize(static_cast<std::size_t>(random.Next() * 9));
            }
            copy->Step(input);
            CHECK(copy->Living(0) <= static_cast<std::size_t>(s.room));
            const std::vector<Drawn> all = All(*copy);
            CHECK(std::all_of(all.begin(), all.end(), Finite));
            const auto box = copy->BoundsOf(0);
            CHECK(box.has_value() == !all.empty());
            CHECK(!box || (std::isfinite(box->least[0]) && box->most[2] >= box->least[2]));
        }
    }
    CHECK(made > 700);
}

TEST_CASE("extremes: rounds of a millisecond, endless steps and lives without end come to an end")
{
    SystemDescription s = Plain();
    s.room = 5;
    s.births.aSecond = {{0, 1e9f}};
    s.births.birthSwitch.clear();
    s.births.end = 0.0011;
    s.source.numbers.life = 60;
    s.source.numbers.lifeVariation = 119.99f;
    auto copy = CopyOf({s});
    REQUIRE(copy);
    for (int i = 0; i < 2000; ++i)
        copy->Step(For(59));
    CHECK(copy->Living(0) <= 5);
    s.source.numbers.life = -1;
    s.source.numbers.lifeVariation = 2.000001f; // Hardly any lives, and those that do end at once.
    auto hopeless = CopyOf({s});
    REQUIRE(hopeless);
    for (int i = 0; i < 2000; ++i)
        hopeless->Step(For(1.0 / 60));
    CHECK_EQ(hopeless->Living(0), 0U);
    s = Lively();
    s.births.once = true;
    s.source.numbers.life = 1e9f;
    auto old = CopyOf({s});
    REQUIRE(old);
    for (int i = 0; i < 100; ++i)
        old->Step(For(1e300));
    CHECK(old->Living(0) <= 20);
}
