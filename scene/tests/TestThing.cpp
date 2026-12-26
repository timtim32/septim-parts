// Places, balls and children, from the rules in scene/BEHAVIOUR.md.
#include "Check.h"
#include "CountMemory.h"

#include "septim/core/List.h"
#include "septim/core/Threads.h"
#include "septim/scene/Thing.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace septim::scene;
using septim::core::AboutZ;
using septim::core::Identity;
using septim::core::Join;
using septim::core::Matrix;
using septim::core::Point3;

namespace
{
Placement At(float x, float y = 0, float z = 0, float size = 1) { return {Identity(), {x, y, z}, size}; }

template <typename T> bool SameBits(const T& a, const T& b) { return std::memcmp(&a, &b, sizeof(T)) == 0; }

Held<Thing> Shape(const Placement& place, float radius)
{
    Held<Thing> r = Thing::Make();
    r->SetPlace(place);
    r->SetBall({{0, 0, 0}, radius});
    return r;
}

// Does what the test says.
struct Told final : Mover
{
    std::function<bool(const Thing&, const Pass&)> leavesOut;
    std::function<bool(Thing&, const Pass&)> move, placed;
    bool asksAlways = false;
    bool LeavesOut(const Thing& t, const Pass& p) noexcept override { return leavesOut && leavesOut(t, p); }
    bool Move(Thing& t, const Pass& p) noexcept override { return move && move(t, p); }
    bool Placed(Thing& t, const Pass& p) noexcept override { return placed && placed(t, p); }
    bool AsksAlways() const noexcept override { return asksAlways; }
};
Told& Tell(Thing& thing)
{
    Held<Told> r(new Told());
    thing.Add(r);
    return *r;
}
} // namespace

TEST_CASE("ball (check 1): a child with radius 0 does not count, a hidden one does")
{
    const Held<Thing> group = Thing::Make();
    const Held<Thing> a = Shape(At(-10), 1), none = Shape(At(500), 0), hidden = Shape(At(10), 1);
    hidden->SetHidden(true);
    group->Hang(a);
    group->Hang(none);
    group->Hang(hidden);
    CHECK_EQ(group->WorldBall().radius, 0.0f); // Hanging alone changes nothing.
    Update(*group, {});
    CHECK_EQ(group->WorldBall().radius, 11.0f);
    CHECK(group->WorldBall().middle == (Point3{0, 0, 0}));

    // Hiding and taking out wait for the pass.
    a->SetHidden(true);
    Update(*group, {});
    CHECK_EQ(group->WorldBall().radius, 11.0f);
    group->TakeOut(2);
    CHECK_EQ(group->WorldBall().radius, 11.0f);
    Update(*group, {});
    CHECK(SameBits(group->WorldBall(), Ball{{-10, 0, 0}, 1})); // The only one is copied.
    // Without any the radius is 0 and the middle stays.
    group->TakeOut(0);
    Update(*group, {});
    CHECK(SameBits(group->WorldBall(), Ball{{-10, 0, 0}, 0}));
}

TEST_CASE("ball: the balls of the children are joined by number, and all above follow")
{
    const Held<Thing> top = Thing::Make(), group = Thing::Make();
    top->Hang(Shape(At(0, 0, 90), 2));
    CHECK_EQ(top->Hang(group), 1U);
    const Ball balls[3] = {{{1, 2, 3}, 4}, {{30, -7, 2}, 1}, {{-5, 60, 8}, 9}};
    for (const Ball& b : balls)
        group->Hang(Shape(At(b.middle.x, b.middle.y, b.middle.z), b.radius));
    Update(*top, {});
    const Ball first = Join(Join(balls[0], balls[1]), balls[2]);
    CHECK(SameBits(group->WorldBall(), first));
    CHECK(SameBits(top->WorldBall(), Join({{0, 0, 90}, 2}, first)));

    // A pass over one leaf.
    REQUIRE(group->Child(1) != nullptr);
    group->Child(1)->SetPlace(At(300));
    Update(*group->Child(1), {});
    const Ball second = Join(Join(balls[0], {{300, 0, 0}, 1}), balls[2]);
    CHECK(SameBits(group->WorldBall(), second));
    CHECK(SameBits(top->WorldBall(), Join({{0, 0, 90}, 2}, second)));
    CHECK(!top->Waits());
}

TEST_CASE("ball: of its own, given in the world, and of the only child that is shown")
{
    const Held<Thing> top = Thing::Make(), thing = Thing::Make();
    top->Hang(thing);
    thing->SetPlace({AboutZ(1), {10, 0, 0}, -3}); // The size is made positive.
    CHECK_EQ(thing->Place().size, 3.0f);
    thing->SetBall({{0, 0, 5}, 2});
    Update(*top, {});
    CHECK(SameBits(thing->WorldBall(), Ball{{10, 0, 15}, 6}));
    thing->SetWorldBall({{7, 7, 7}, 7});
    Update(*top, {});
    CHECK(SameBits(top->WorldBall(), Ball{{7, 7, 7}, 7}));
    // With children the ball is theirs, and one that is set by hand lasts until the next pass.
    thing->Hang(Shape(At(1), 1));
    Update(*top, {});
    const Ball theirs = thing->Child(0)->WorldBall();
    CHECK(SameBits(top->WorldBall(), theirs));
    thing->SetWorldBall({{7, 7, 7}, 70});
    CHECK_EQ(thing->WorldBall().radius, 70.0f);
    Update(*top, {});
    CHECK(SameBits(thing->WorldBall(), theirs) && SameBits(top->WorldBall(), theirs));

    const Held<Thing> near = Shape(At(1), 1), far = Shape(At(2), 2);
    const Held<Thing> one = Thing::Make();
    one->Hang(near);
    one->Hang(far);
    one->ShowOnly(1);
    Update(*one, {});
    CHECK(SameBits(one->WorldBall(), Ball{{2, 0, 0}, 2}));
    CHECK(near->WorldPlace() == At(0)); // It got no pass.
    CHECK(!one->Waits());
    one->SetPlace(At(100));
    Update(*one, {});
    one->ShowOnly(NOWHERE);
    Update(*one, {});
    CHECK(SameBits(one->WorldBall(), Ball{{102, 0, 0}, 2}));
    one->ShowOnly(0); // What it missed is made good now.
    CHECK(one->Waits());
    Update(*one, {});
    CHECK(SameBits(one->WorldBall(), Ball{{101, 0, 0}, 1}));
    near->SetPlace(At(5));
    one->ShowAll();
    Update(*one, {});
    CHECK(SameBits(one->WorldBall(), Join({{105, 0, 0}, 1}, {{102, 0, 0}, 2})));
}

TEST_CASE("place (check 2): old before the pass, new after it")
{
    const Held<Thing> group = Thing::Make(), child = Shape(At(1, 2, 3), 1);
    group->Hang(child);
    CHECK_EQ(child->Number(), 0U);
    Update(*group, {});
    CHECK(child->WorldPlace() == At(1, 2, 3));
    group->SetPlace({AboutZ(septim::core::HALF_PI), {100, 0, 0}, 2});
    CHECK(group->WorldPlace() == At(0));
    CHECK(child->WorldPlace() == At(1, 2, 3));
    CHECK(SameBits(child->WorldBall(), Ball{{1, 2, 3}, 1}));
    Update(*group, {});
    CHECK(group->WorldPlace() == group->Place());
    CHECK(SameBits(child->WorldPlace(), group->Place() * child->Place()));
    CHECK_EQ(child->WorldBall().radius, 2.0f);

    // A pass over the child alone does not work out the place above it.
    group->SetPlace(At(7));
    child->SetPlace(At(0));
    Update(*child, {});
    CHECK(child->WorldPlace().move == (Point3{100, 0, 0}) && group->WorldPlace().move.x == 100);
    Update(*group, {});
    CHECK(child->WorldPlace() == At(7));
}

TEST_CASE("children (check 3): holes, the end, the first hole, a number")
{
    const Held<Thing> group = Thing::Make();
    Held<Thing> t[8];
    for (Held<Thing>& one : t)
        one = Thing::Make();
    CHECK_EQ(group->Hang(t[0]), 0U);
    CHECK_EQ(group->Hang(t[1]), 1U);
    CHECK_EQ(group->Hang(t[2]), 2U);
    CHECK(group->TakeOut(1) == t[1]);
    CHECK(t[1]->Parent() == nullptr && t[1]->Number() == NOWHERE);
    CHECK(group->Child(1) == nullptr && group->Children() == 3 && group->Child(3) == nullptr);
    CHECK(!group->TakeOut(1) && !group->TakeOut(77));
    CHECK_EQ(group->Hang(t[3]), 3U);
    CHECK_EQ(group->HangInFirstHole(t[4]), 1U);
    CHECK_EQ(group->HangInFirstHole(t[5]), 4U); // No hole.
    CHECK(group->TakeOut(4) == t[5]);
    CHECK_EQ(group->Children(), 4U);

    CHECK_EQ(group->HangAt(2, t[6]), 2U);
    CHECK(t[2]->Parent() == nullptr && group->Child(2) == t[6].Get());
    CHECK_EQ(group->HangAt(9, t[7]), 9U);
    CHECK(group->Children() == 10 && group->Child(8) == nullptr);
    group->TakeOut(0);
    group->CloseHoles();
    CHECK_EQ(group->Children(), 4U);
    const Thing* const order[] = {t[4].Get(), t[6].Get(), t[3].Get(), t[7].Get()};
    for (std::uint32_t i = 0; i < 4; ++i)
        CHECK(group->Child(i) == order[i] && order[i]->Number() == i && order[i]->Parent() == group.Get());

    // To another parent, and to another number under the same one.
    const Held<Thing> other = Thing::Make();
    CHECK_EQ(other->Hang(t[6]), 0U);
    CHECK(group->Child(1) == nullptr && t[6]->Parent() == other.Get());
    CHECK_EQ(group->Hang(t[4]), 4U);
    CHECK(group->Child(0) == nullptr);
    CHECK_EQ(group->HangAt(4, t[4]), 4U);

    // Under itself, and nothing at all.
    CHECK_EQ(group->Hang(group), NOWHERE);
    CHECK_EQ(t[4]->HangAt(3, group), NOWHERE);
    CHECK_EQ(group->Hang(nullptr), NOWHERE);
    CHECK_EQ(group->HangAt(NOWHERE, other), NOWHERE);
    CHECK(t[4]->Parent() == group.Get() && t[4]->Children() == 0 && !group->Parent());
}

TEST_CASE("life: the parent holds its children, and not the other way round")
{
    int ended = 0;
    struct Counts final : Mover
    {
        explicit Counts(int& to) : count(to) {}
        ~Counts() override { ++count; }
        int& count;
    };
    Held<Thing> kept, top = Thing::Make();
    {
        Held<Thing> at = top;
        for (int i = 0; i < 200000; ++i) // Deeper than calls in calls could go.
        {
            const Held<Thing> below = Thing::Make();
            below->Add(Held<Mover>(new Counts(ended)));
            // From the bottom up, or looking for a ring takes long.
            below->Hang(at);
            at = below;
            if (i == 99999)
                kept = below;
        }
        top = at;
    }
    REQUIRE(kept->Parent() != nullptr);
    Update(*top, {});
    CHECK(!top->Waits());
    top = nullptr;
    CHECK_EQ(ended, 100000);
    CHECK(kept->Parent() == nullptr);
    kept = nullptr;
    CHECK_EQ(ended, 200000);
}

TEST_CASE("pass (check 5): ten thousand over what stands still change no bit and ask for no memory")
{
    std::mt19937 random(3);
    const auto number = [&](float size) { return size * (static_cast<float>(random() >> 8) / 8388608.0f - 1); };
    std::vector<Held<Thing>> all{Thing::Make()};
    for (int i = 1; i < 2000; ++i)
    {
        const Held<Thing> t = Shape({septim::core::FromAnglesXYZ(number(3), number(3), number(3)),
                                     {number(200), number(200), number(200)},
                                     1 + number(0.2f)},
                                    i % 3 == 0 ? 5.0f : 0.0f);
        all[random() % all.size()]->Hang(t);
        all.push_back(t);
    }
    all[0]->SetPlace(At(150000, -180000, 9000));
    // One that a mover replaces every time, as a body that lies beside its own place.
    int turns = 0;
    Tell(*all[0]->Child(0)).placed = [&](Thing& t, const Pass&)
    {
        ++turns;
        t.ReplaceWorldPlace(At(150001, -180002, 9003));
        return false;
    };
    float time = 1;
    Update(*all[0], {time});
    std::vector<Placement> places;
    std::vector<Ball> balls;
    for (const Held<Thing>& t : all)
    {
        places.push_back(t->WorldPlace());
        balls.push_back(t->WorldBall());
        if (t->Parent() != nullptr && t->Movers() == 0)
            CHECK(SameBits(t->WorldPlace(), t->Parent()->WorldPlace() * t->Place()));
    }
    CHECK(places[0] == At(150000, -180000, 9000) && balls[0].radius > 100);
    MemoryAsked();
    for (int i = 0; i < 10000; ++i)
        Update(*all[0], {time += 0.016f});
    const std::size_t asked = MemoryAsked().times;
    CHECK_EQ(asked, 0U);
    CHECK_EQ(turns, 10001);
    int changed = 0;
    for (std::size_t i = 0; i < all.size(); ++i)
        changed += !SameBits(all[i]->WorldPlace(), places[i]) || !SameBits(all[i]->WorldBall(), balls[i]);
    CHECK_EQ(changed, 0);
}

TEST_CASE("pass: the order of the turns, and what a mover changes in another thing")
{
    const Held<Thing> top = Thing::Make();
    Held<Thing> t[3];
    for (Held<Thing>& one : t)
        top->Hang(one = Thing::Make());
    std::string order;
    for (int i = 0; i < 3; ++i)
    {
        Told& m = Tell(*t[i]);
        m.move = [&, i](Thing&, const Pass&)
        {
            order += static_cast<char>('0' + i);
            return false;
        };
        m.placed = [&, i](Thing&, const Pass&)
        {
            order += static_cast<char>('a' + i);
            return false;
        };
    }
    Update(*top, {});
    CHECK_EQ(order, "0a1b2c");
    Update(*top, {});
    CHECK_EQ(order, "0a1b2c"); // Nobody wanted another turn.
    t[1]->Wake();
    Update(*top, {0, false}); // Without moves.
    CHECK_EQ(order, "0a1b2cb");
    Update(*top, {});
    CHECK_EQ(order, "0a1b2cb1b"); // The move that was left out comes now.

    static_cast<Told&>(t[1]->MoverAt(0)).move = [&](Thing& self, const Pass&)
    {
        t[0]->SetPlace(At(1));
        self.SetPlace(At(2));
        t[2]->SetPlace(At(3));
        return false;
    };
    t[1]->Wake();
    Update(*top, {});
    CHECK(t[0]->WorldPlace() == At(0)); // It had its turn already.
    CHECK(t[1]->WorldPlace() == At(2) && t[2]->WorldPlace() == At(3));
    Update(*top, {});
    CHECK(t[0]->WorldPlace() == At(1) && !top->Waits());
}

TEST_CASE("pass: a large group with holes, where everyone gets one turn in every pass, by number")
{
    const Held<Thing> top = Thing::Make();
    std::vector<std::uint32_t> order, expected;
    for (std::uint32_t i = 0; i < 300; ++i)
    {
        if (i % 7 == 3 || (i > 60 && i < 200))
            continue;
        const Held<Thing> t = Thing::Make();
        Tell(*t).move = [&order](Thing& self, const Pass&)
        {
            order.push_back(self.Number());
            return true;
        };
        CHECK_EQ(top->HangAt(i, t), i);
        expected.push_back(i);
    }
    for (int i = 0; i < 3; ++i)
    {
        order.clear();
        Update(*top, {});
        CHECK(order == expected);
    }
}

TEST_CASE("pass: a mover that wants more turns gets them, also when it was hung just now")
{
    const Held<Thing> top = Thing::Make(), group = Thing::Make(), t = Thing::Make();
    int turns = 0;
    Told& m = Tell(*t);
    m.move = [&](Thing& self, const Pass& pass)
    {
        self.SetPlace(At(pass.time));
        return ++turns < 5;
    };
    group->Hang(t);
    Update(*top, {1});
    top->Hang(group);
    for (int i = 2; i < 10; ++i)
        Update(*top, {static_cast<float>(i)});
    CHECK_EQ(turns, 5);
    CHECK(t->WorldPlace() == At(6) && !top->Waits());
    t->Remove(m);
    CHECK_EQ(t->Movers(), 0U);
}

TEST_CASE("pass: a replaced world place goes to the children, and lasts until the next pass")
{
    const Held<Thing> top = Thing::Make(), body = Thing::Make(), below = Shape(At(1), 1);
    top->Hang(body);
    body->Hang(below);
    bool isLoose = true;
    Tell(*body).placed = [&](Thing& self, const Pass&)
    {
        CHECK(self.WorldPlace() == At(0));
        if (isLoose)
            self.ReplaceWorldPlace(At(50));
        return false;
    };
    for (int i = 0; i < 3; ++i)
    {
        Update(*top, {});
        CHECK(body->WorldPlace() == At(50) && below->WorldPlace() == At(51) && body->Place() == At(0));
        CHECK(SameBits(top->WorldBall(), Ball{{51, 0, 0}, 1}));
    }
    isLoose = false;
    Update(*top, {});
    CHECK(body->WorldPlace() == At(0) && below->WorldPlace() == At(1) && !top->Waits());
}

TEST_CASE("pass: a thing follows its body when that is far enough off, in turn and move together")
{
    const Held<Thing> top = Thing::Make(), thing = Shape(At(5, 0, 0, 3), 1);
    top->Hang(thing);
    Placement body = At(0);
    bool isFar = false;
    Tell(*thing).placed = [&](Thing& self, const Pass&)
    {
        isFar = self.FollowBody(body.turn, body.move);
        return true;
    };
    const auto pass = [&](const Placement& to)
    {
        body = to;
        Update(*top, {});
        return isFar;
    };
    const Matrix little = AboutZ(0.0009f), much = AboutZ(0.0011f);
    // Within the limits it has the place from its own place, to the bit.
    CHECK(!pass({little, {5.009f, -0.009f, 0.009f}, 1}) && SameBits(thing->WorldPlace(), At(5, 0, 0, 3)));
    // One of them is enough for both, and the size stays.
    CHECK(pass({little, {5, 0.011f, 0}, 1}) && SameBits(thing->WorldPlace(), Placement{little, {5, 0.011f, 0}, 3}));
    CHECK(pass({much, {5.009f, 0, 0}, 1}) && SameBits(thing->WorldPlace(), Placement{much, {5.009f, 0, 0}, 3}));
    CHECK_EQ(thing->WorldBall().radius, 3.0f);
    // It is held against what this pass works out, and not against the pass before.
    CHECK(pass({Identity(), {9, 0, 0}, 1}) && pass({Identity(), {9.005f, 0, 0}, 1}));
    CHECK(thing->WorldPlace().move.x == 9.005f);
    CHECK(!pass(At(5.005f)) && SameBits(thing->WorldPlace(), At(5, 0, 0, 3)));
}

TEST_CASE("pass: a mover that stopped is not asked until it is woken, and one that asks always is")
{
    const Held<Thing> top = Thing::Make(), t = Thing::Make(), later = Thing::Make();
    top->Hang(t);
    top->Hang(later);
    std::string order;
    Told* m[4];
    for (int i = 0; i < 4; ++i)
    {
        m[i] = &Tell(i < 3 ? *t : *later);
        m[i]->move = [&, i](Thing&, const Pass& pass)
        {
            order += static_cast<char>('0' + i);
            return pass.time < 0;
        };
    }
    m[1]->asksAlways = true;
    Update(*top, {});
    CHECK_EQ(order, "0123");
    order.clear();
    Update(*top, {5});
    CHECK_EQ(order, "1");
    order.clear();
    // Woken from a pass, one that comes later in it and one that was there already.
    m[1]->move = [&](Thing&, const Pass&)
    {
        order += '1';
        t->Wake(*m[0]);
        later->Wake(*m[3]);
        return false;
    };
    Update(*top, {6});
    CHECK_EQ(order, "13");
    order.clear();
    m[1]->move = nullptr;
    Update(*top, {7});
    CHECK_EQ(order, "0");
    // Time may stand still and go back, and movers run at time 0.
    std::vector<float> times;
    m[1]->move = [&](Thing&, const Pass& pass)
    {
        times.push_back(pass.time);
        return false;
    };
    for (const float time : {8.0f, 8.0f, 0.0f, 3.0f})
        Update(*top, {time});
    CHECK(times == (std::vector<float>{8, 8, 0, 3}));
}

TEST_CASE("pass: a mover takes out children of its own thing before the pass goes down to them")
{
    const Held<Thing> top = Thing::Make(), sparks = Thing::Make();
    top->Hang(sparks);
    int ended = 0, turns = 0;
    struct Counts final : Mover
    {
        Counts(int& e, int& t) : ended(e), turns(t) {}
        ~Counts() override { ++ended; }
        bool Move(Thing&, const Pass&) noexcept override { return ++turns > 0; }
        int &ended, &turns;
    };
    for (int i = 0; i < 4; ++i)
    {
        const Held<Thing> spark = Shape(At(static_cast<float>(10 * i)), 1);
        spark->Add(Held<Mover>(new Counts(ended, turns)));
        sparks->Hang(spark);
    }
    Update(*top, {1});
    CHECK_EQ(turns, 4);
    Tell(*sparks).move = [&](Thing& self, const Pass&)
    {
        self.TakeOut(0);
        self.TakeOut(3);
        self.Hang(Shape(At(100), 1));
        return false;
    };
    Update(*top, {2});
    CHECK(ended == 2 && turns == 6);
    CHECK(sparks->Child(0) == nullptr && sparks->Child(3)->WorldPlace() == At(100));
    CHECK(SameBits(top->WorldBall(), Join(Join({{10, 0, 0}, 1}, {{20, 0, 0}, 1}), {{100, 0, 0}, 1})));
}

TEST_CASE("ball: of what turns to the camera, around its own place")
{
    const Held<Thing> top = Thing::Make(), plate = Thing::Make();
    top->Hang(plate);
    plate->SetPlace(At(10));
    plate->Hang(Shape(At(3), 1));
    plate->SetBallAroundPlace(true);
    Update(*top, {});
    CHECK(SameBits(plate->WorldBall(), Ball{{10, 0, 0}, 4}));
    plate->SetPlace({AboutZ(2), {10, 0, 0}, 1});
    Update(*top, {});
    CHECK(plate->WorldBall().middle == (Point3{10, 0, 0}) && std::fabs(plate->WorldBall().radius - 4) < 1e-5f);
    plate->SetBallAroundPlace(false);
    Update(*top, {});
    CHECK_EQ(top->WorldBall().radius, 1.0f);
}

TEST_CASE("pass: a child that turns its parent, and has the others updated again")
{
    const Held<Thing> top = Thing::Make(), head = Thing::Make();
    top->Hang(head);
    Held<Thing> eye = Shape(At(1), 1), face = Shape(At(2), 1), hair = Shape(At(3), 1);
    head->Hang(eye);
    head->Hang(face);
    head->Hang(hair);
    Tell(*face).placed = [&](Thing& self, const Pass& pass)
    {
        self.Parent()->ReplaceWorldPlace(At(100));
        Update(*eye, pass);
        Update(*head, pass); // Is being passed over: nothing happens.
        return true;
    };
    for (int i = 0; i < 3; ++i)
    {
        Update(*top, {});
        CHECK(head->WorldPlace() == At(100) && eye->WorldPlace() == At(101) && hair->WorldPlace() == At(103));
        CHECK(face->WorldPlace() == At(2));
        CHECK(SameBits(top->WorldBall(), Join(Join({{101, 0, 0}, 1}, {{2, 0, 0}, 1}), {{103, 0, 0}, 1})));
    }
}

TEST_CASE("pass: a branch that is left out keeps its ball, and loses no work")
{
    const Held<Thing> top = Thing::Make(), group = Thing::Make(), leaf = Shape(At(1), 1);
    top->Hang(Shape(At(-9), 1));
    top->Hang(group);
    group->Hang(leaf);
    bool out = false;
    Tell(*group).leavesOut = [&](const Thing&, const Pass&) { return out; };
    Update(*top, {1});
    out = true;
    top->SetPlace(At(10));
    leaf->SetPlace(At(2));
    Update(*top, {2});
    CHECK(leaf->WorldPlace() == At(1));
    CHECK(SameBits(top->WorldBall(), Join({{1, 0, 0}, 1}, {{1, 0, 0}, 1})));
    top->SetPlace(At(20));
    Update(*top, {3});
    CHECK(top->Waits());
    Update(*top, {0}); // Always.
    CHECK(leaf->WorldPlace() == At(22) && !top->Waits());
}

TEST_CASE("pass: hanging and taking out while it goes on")
{
    const Held<Thing> top = Thing::Make(), a = Thing::Make(), b = Shape(At(5), 1), c = Shape(At(6), 1);
    top->Hang(a);
    top->Hang(b);
    const Held<Thing> elsewhere = Thing::Make();
    Tell(*a).move = [&](Thing& self, const Pass&)
    {
        CHECK(!self.TakeOut());
        CHECK_EQ(elsewhere->Hang(Held<Thing>(&self)), NOWHERE);
        CHECK_EQ(top->HangAt(0, elsewhere), NOWHERE);
        CHECK(top->TakeOut(1) == b);
        CHECK_EQ(top->Hang(c), 1U);
        CHECK_EQ(self.Hang(b), 0U);
        return false;
    };
    top->SetPlace(At(100));
    Update(*top, {});
    CHECK(b->WorldPlace() == At(105) && c->WorldPlace() == At(106) && b->Parent() == a.Get());
    CHECK(SameBits(top->WorldBall(), Join({{105, 0, 0}, 1}, {{106, 0, 0}, 1})));
}

TEST_CASE("pass: many random changes, against one that works out everything")
{
    std::mt19937 random(8);
    const auto below = [&](std::size_t most) { return static_cast<std::uint32_t>(random() % most); };
    const auto number = [&](int size) { return static_cast<float>(static_cast<int>(below(2U * size + 1)) - size); };
    std::vector<Held<Thing>> all{Thing::Make()};
    std::vector<float> radius{0};
    const auto isUnder = [](const Thing* t, const Thing* top)
    {
        while (t != nullptr && t != top)
            t = t->Parent();
        return t == top;
    };
    std::function<void(const Thing&, const Placement&, int&)> look =
        [&](const Thing& t, const Placement& above, int& wrong)
    {
        const Placement here = above * t.Place();
        wrong += !(t.WorldPlace() == here);
        Ball b{{0, 0, 0}, 0};
        for (std::uint32_t i = 0; i < t.Children(); ++i)
            if (t.Child(i) != nullptr)
            {
                look(*t.Child(i), here, wrong);
                const Ball& c = t.Child(i)->WorldBall();
                if (c.radius != 0)
                    b = b.radius != 0 ? Join(b, c) : c;
            }
        bool isGroup = false;
        for (std::uint32_t i = 0; i < t.Children(); ++i)
            isGroup = isGroup || t.Child(i) != nullptr;
        for (std::size_t i = 0; i < all.size(); ++i)
            if (!isGroup && all[i].Get() == &t && radius[i] != 0)
                b = {here.move, radius[i] * here.size};
        wrong += b.radius != t.WorldBall().radius || (b.radius != 0 && !(b.middle == t.WorldBall().middle));
    };
    int wrong = 0, rings = 0;
    for (int round = 0; round < 3000; ++round)
    {
        for (std::uint32_t k = below(6); k > 0; --k)
        {
            const Held<Thing> t = all[below(all.size())], other = all[below(all.size())];
            switch (below(7))
            {
            case 0:
                if (all.size() < 150)
                {
                    all.push_back(Thing::Make());
                    radius.push_back(below(2) == 0 ? 0.0f : 1 + number(1));
                    if (radius.back() != 0)
                        all.back()->SetBall({{0, 0, 0}, radius.back()});
                    t->Hang(all.back());
                }
                break;
            case 1:
            case 2:
                t->SetPlace({AboutZ(number(3)), {number(50), number(50), number(50)}, 1 + number(1) / 4});
                break;
            case 3:
                t->TakeOut(below(4));
                break;
            case 4:
                if (other != all[0])
                {
                    const bool isRing = isUnder(t.Get(), other.Get());
                    rings += isRing;
                    const std::uint32_t at = below(2) == 0 ? t->HangInFirstHole(other) : t->HangAt(below(90), other);
                    wrong += isRing != (at == NOWHERE);
                }
                break;
            case 5:
                t->CloseHoles();
                break;
            default:
                Update(*t, {});
            }
        }
        Update(*all[0], {});
        look(*all[0], At(0), wrong);
        wrong += all[0]->Waits();
    }
    CHECK_EQ(wrong, 0);
    CHECK(rings > 20);
}

TEST_CASE("threads: branches are built and updated on several threads, and hung by one")
{
    const Held<Thing> world = Thing::Make();
    std::vector<Held<Thing>> made(4);
    const Held<Thing> shared = Thing::Make(); // Held by all of them at once.
    std::vector<std::thread> threads;
    for (std::size_t i = 0; i < made.size(); ++i)
        threads.emplace_back(
            [&, i]
            {
                const Held<Thing> top = Thing::Make();
                top->SetPlace(At(static_cast<float>(1000 * (i + 1))));
                for (int k = 0; k < 5000; ++k)
                {
                    const Held<Thing> also = shared;
                    top->Hang(Shape(At(static_cast<float>(k)), 1));
                    if (k % 100 == 0)
                        Update(*top, {});
                }
                Update(*top, {});
                made[i] = top;
            });
    for (std::thread& t : threads)
        t.join();
    for (Held<Thing>& top : made)
        CHECK(world->Hang(std::move(top)) != NOWHERE);
    Update(*world, {});
    CHECK(!world->Waits() && world->Children() == 4);
    for (std::uint32_t i = 0; i < world->Children(); ++i)
        CHECK(world->Child(i)->Child(4999)->WorldPlace() == At(static_cast<float>(1000 * (i + 1) + 4999)));
}

TEST_CASE("threads: one thread builds branches and hands them over, while the other passes over the world")
{
    constexpr int BRANCHES = 300;
    septim::core::ThreadLock lock;
    septim::core::Signal signal;
    septim::core::List<Held<Thing>> queue;
    const Held<Thing> model = Thing::Make(); // Read and held by both.
    model->SetPlace(At(0, 3));
    std::thread builder(
        [&]
        {
            for (int i = 0; i < BRANCHES; ++i)
            {
                Held<Thing> top = Thing::Make();
                top->SetPlace(At(static_cast<float>(i)));
                for (int k = 0; k < 20; ++k)
                {
                    const Held<Thing> also = model;
                    const Held<Thing> part = Shape(also->Place(), 1);
                    Tell(*part).move = [](Thing& self, const Pass& pass)
                    {
                        self.SetPlace(At(pass.time, 3));
                        return true;
                    };
                    top->Hang(part);
                }
                Update(*top, {0});
                {
                    const std::lock_guard<septim::core::ThreadLock> held(lock);
                    queue.AddEnd(std::move(top));
                }
                signal.Give();
            }
        });
    const Held<Thing> world = Thing::Make();
    float time = 1;
    std::uint32_t hung = 0;
    while (hung < BRANCHES)
    {
        signal.Wait();
        for (;;)
        {
            Held<Thing> branch;
            {
                const std::lock_guard<septim::core::ThreadLock> held(lock);
                branch = queue.RemoveFront();
            }
            if (!branch)
                break;
            const Held<Thing> also = model;
            world->Hang(std::move(branch));
            ++hung;
        }
        Update(*world, {time += 1});
        if (hung > 60)
            world->TakeOut(hung - 60); // It ends here, though another thread made it.
    }
    builder.join();
    Update(*world, {time += 1});
    int wrong = 0;
    for (std::uint32_t i = 0; i < world->Children(); ++i)
        if (const Thing* const branch = world->Child(i))
            wrong += !(branch->Child(19)->WorldPlace() == At(branch->Place().move.x + time, 3));
    CHECK_EQ(wrong, 0);
}

TEST_CASE("threads: two that read one branch and let go of it, and the last one ends it")
{
    constexpr int ROUNDS = 2000;
    std::vector<Held<Thing>> mine, others;
    for (int i = 0; i < ROUNDS; ++i)
    {
        const Held<Thing> top = Thing::Make();
        top->Hang(Shape(At(1), 1));
        Update(*top, {});
        mine.push_back(top);
        others.push_back(top);
    }
    const auto readAll = [](std::vector<Held<Thing>>& all)
    {
        float sum = 0;
        for (Held<Thing>& top : all)
        {
            sum += top->WorldBall().radius + top->Child(0)->WorldPlace().move.x;
            top = nullptr;
        }
        return sum;
    };
    float sum = 0;
    std::thread other([&] { sum = readAll(others); });
    const float here = readAll(mine);
    other.join();
    CHECK_EQ(here, 2.0f * ROUNDS);
    CHECK_EQ(sum, 2.0f * ROUNDS);
}
