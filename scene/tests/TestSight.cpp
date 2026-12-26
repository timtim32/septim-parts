// Sight, from the rules in scene/BEHAVIOUR.md.
#include "Check.h"
#include "CountMemory.h"
#include "Made.h"

#include "septim/scene/Copy.h"
#include "septim/scene/Sight.h"

#include <random>
#include <string>
#include <vector>

namespace
{
struct Something final : Drawn
{
};
const Held<const Drawn>& Paint()
{
    static const Held<const Drawn> paint(new Something);
    return paint;
}

// Looks along x from this place, as far as 1000.
Eye EyeAt(float x, float y = 0, float z = 0)
{
    Eye r{At(x, y, z), septim::core::PlanesOf({-1, 1, 1, -1, 1, 1000, false}, Identity(), {x, y, z}), {}};
    return r;
}

Held<Thing> Seeable(const char* name, const Placement& place, float radius = 1)
{
    Held<Thing> r = Shape(place, radius);
    r->SetName(name);
    r->SetDrawn(Paint());
    return r;
}
std::string Names(const SightList& list)
{
    std::string r;
    for (const Seen& s : list.shapes)
        r += s.thing->Name();
    return r;
}
std::string Look(Thing& top, const Eye& eye)
{
    SightList list;
    See(top, eye, list);
    return Names(list);
}

struct Watching final : Watcher
{
    std::function<bool(Thing&, Sight&)> before;
    std::function<void(Thing&, Sight&)> after;
    bool Before(Thing& t, Sight& s) noexcept override { return !before || before(t, s); }
    void After(Thing& t, Sight& s) noexcept override
    {
        if (after)
            after(t, s);
    }
    Held<Watcher> Copy() const override
    {
        const Held<Watching> r(new Watching);
        r->before = before;
        r->after = after;
        r->target = target;
        return r;
    }
    void Follow(const Copies& copies) override { copies.Follow(target); }
    Link target;
};
Watching& Watch(Thing& thing)
{
    const Held<Watching> r(new Watching);
    thing.SetWatcher(r);
    return *r;
}
// A group of these, in order.
Held<Thing> Group(std::vector<Held<Thing>> children)
{
    Held<Thing> r = Thing::Make();
    for (Held<Thing>& child : children)
        r->Hang(std::move(child));
    return r;
}
} // namespace

TEST_CASE("sight: shapes in the order of the walk, without what is hidden, outside or empty")
{
    const Held<Thing> hidden = Group({Seeable("h", At(10))}), below = Seeable("d", At(12));
    hidden->SetHidden(true);
    below->Hang(Seeable("e", At(3)));
    const Held<Thing> one = Group({Seeable("p", At(20)), Seeable("q", At(20)), Seeable("r", At(20))});
    one->ShowOnly(1);
    const Held<Thing> top = Group({Seeable("a", At(10)), Group({Seeable("b", At(10)), Seeable("c", At(-50))}), hidden,
                                   Shape(At(10), 1), below, Group({Seeable("s", At(10), 0)}), one,
                                   Seeable("f", At(10), 0), Seeable("g", At(3000)), Seeable("i", At(1000.5f))});
    top->TakeOut(3);
    Update(*top, {});
    // `s` has radius 0, so its group has nothing to see; `f` stands by itself. `d` draws and has a child.
    CHECK_EQ(Look(*top, EyeAt(0)), std::string("abdeqfi"));
    CHECK_EQ(Look(*top, EyeAt(12.5f)), std::string("deqi"));
    CHECK_EQ(Look(*top->Child(1), EyeAt(0)), std::string("b"));
    top->SetHidden(true);
    CHECK_EQ(Look(*top, EyeAt(0)), std::string());
    // What is above the top does not count.
    CHECK_EQ(Look(*top->Child(1), EyeAt(0)), std::string("b"));
}

TEST_CASE("sight: a shape that is one point stands where its corners are")
{
    const Held<Thing> top = Thing::Make(), point = Shape(At(10), 0);
    point->SetBall({{5, 0, 0}, 0});
    top->Hang(point);
    Update(*top, {});
    point->SetDrawn(Paint());
    top->Hang(Shape(At(10), 1));
    Update(*top, {});
    CHECK(SameBits(point->WorldBall(), Ball{{15, 0, 0}, 0}) && SameBits(top->WorldBall(), Ball{{10, 0, 0}, 1}));
    point->SetPlace(At(20));
    Update(*top, {});
    CHECK(SameBits(point->WorldBall(), Ball{{25, 0, 0}, 0}));
}

TEST_CASE("sight: the same as looking at each thing by itself with all planes")
{
    std::mt19937 dice(7);
    const auto roll = [&](float most) { return (static_cast<float>(dice() % 20001) / 10000.0f - 1) * most; };
    const Held<Thing> top = Thing::Make();
    std::vector<Held<Thing>> all{top};
    for (int i = 0; i < 3000; ++i)
    {
        const Held<Thing> under = all[dice() % all.size()];
        const Held<Thing> t = Shape(At(roll(60), roll(60), roll(60)), static_cast<float>(dice() % 20));
        if (dice() % 2 == 0)
            t->SetDrawn(Paint());
        t->SetHidden(dice() % 20 == 0);
        under->Hang(t);
        all.push_back(t);
    }
    Update(*top, {});
    std::size_t seen = 0;
    int wrong = 0;
    for (int i = 0; i < 100; ++i)
    {
        Eye eye;
        eye.place = {septim::core::AboutZ(roll(3)), {roll(300), roll(300), roll(100)}, 1};
        eye.planes = septim::core::PlanesOf({-0.5f, 0.5f, 0.4f, -0.4f, 1, 250, false}, eye.place.turn, eye.place.move);
        std::vector<const Thing*> want;
        const std::function<void(const Thing&)> plain = [&](const Thing& t)
        {
            std::uint32_t used = 0x3F;
            if (t.IsHidden() || !InSight(eye.planes, t.WorldBall(), used) ||
                (t.Draws() == nullptr && t.WorldBall().radius == 0))
                return;
            if (t.Draws() != nullptr && t.WorldBall().radius != 0)
                want.push_back(&t);
            for (std::uint32_t c = 0; c < t.Children(); ++c)
                if (t.Child(c) != nullptr)
                    plain(*t.Child(c));
        };
        plain(*top);
        SightList list;
        See(*top, eye, list);
        // What has radius 0 does not count in the ball above it, so for it the planes above may say too much.
        std::vector<const Thing*> got;
        for (const Seen& s : list.shapes)
            if (s.ball.radius != 0)
                got.push_back(s.thing);
        seen += want.size();
        wrong += got != want;
    }
    CHECK_EQ(wrong, 0);
    CHECK(seen > 3000);
}

TEST_CASE("sight: the list has plain numbers, and asks for memory only when it grows")
{
    const Held<Thing> arm = Shape(At(10), 1), hand = Shape(At(2), 1), skin = Seeable("skin", At(5));
    arm->Hang(hand);
    septim::core::Set<Link> bones;
    bones.Add(Link(*hand));
    bones.Add(Link());
    bones.Add(Link(*arm));
    const Held<Pulls> pulls(new Pulls);
    pulls->balls.Add({{0, 0, 0}, 3});
    pulls->balls.Add({{0, 0, 0}, 3});
    pulls->balls.Add({{0, 0, 0}, 3});
    skin->SetBones(pulls, bones);
    const Held<Thing> top = Group({Seeable("a", At(10, 1, 0, 2)), arm, skin});
    Update(*top, {});
    SightList list;
    See(*top, EyeAt(0), list);
    REQUIRE(list.shapes.Size() == 2 && list.bones.Size() == 3);
    CHECK(list.shapes[0].bones == 0 && list.shapes[1].bones == 3 && list.shapes[1].firstBone == 0);
    // A bone that ended leaves its number: it is then as the shape itself.
    CHECK(list.bones[0] == At(12) && list.bones[1] == At(5) && list.bones[2] == At(10));
    CHECK(SameBits(list.shapes[1].ball, skin->WorldBall()) && list.shapes[1].drawn == Paint().Get());
    CHECK(list.shapes[1].solid == 1 && !list.shapes[1].keepsOrder);
    top->SetPlace(At(100));
    Update(*top, {});
    CHECK(list.shapes[0].place == At(10, 1, 0, 2) && SameBits(list.shapes[0].ball, Ball{{10, 1, 0}, 2}));
    CHECK(list.bones[0] == At(12));

    See(*top, EyeAt(0), list); // At the end of what is there.
    CHECK(list.shapes.Size() == 4 && list.shapes[3].firstBone == 3 && list.bones.Size() == 6);
    MemoryAsked();
    list.Clear();
    const bool isEmpty = list.shapes.Size() == 0 && list.bones.Size() == 0 && list.notes.Size() == 0;
    See(*top, EyeAt(0), list);
    See(*top, EyeAt(0), list);
    const std::size_t asked = MemoryAsked().times;
    CHECK(isEmpty && list.shapes.Size() == 4);
    CHECK_EQ(asked, 0U);
}

TEST_CASE("watcher: a child by distance, that is updated right there with the time of the last pass")
{
    const Held<Thing> near = Seeable("n", At(1)), far = Seeable("f", At(2)), group = Group({near, far});
    std::vector<float> times;
    Tell(*far).move = [&](Thing&, const Pass& pass)
    {
        times.push_back(pass.time);
        return true;
    };
    group->SetPlace(At(100));
    group->ShowOnly(0);
    Watch(*group).before = [](Thing& t, Sight& sight)
    {
        t.ShowOnly(Length(t.WorldPlace().move - sight.Of().place.move) < 50 ? 0 : 1);
        return true;
    };
    const Held<Thing> top = Group({group});
    Update(*top, {5});
    Eye from = EyeAt(90);
    from.pass.time = 5;
    CHECK_EQ(Look(*top, from), std::string("n"));
    CHECK(times.empty() && far->WorldPlace() == At(0));
    from = EyeAt(0);
    from.pass.time = 5;
    CHECK_EQ(Look(*top, from), std::string("f"));
    CHECK(times == std::vector<float>{5} && far->WorldPlace() == At(102));
    CHECK_EQ(Look(*top, from), std::string("f")); // Another view of the same moment.
    CHECK(times.size() == 1);
    Update(*top, {6});
    CHECK(times.size() == 2 && SameBits(group->WorldBall(), far->WorldBall()));
}

TEST_CASE("watcher: two children while one fades into the other, and fading on top of fading")
{
    const Held<Thing> group = Group({Seeable("a", At(1)), Seeable("b", At(2)), Seeable("c", At(3))});
    group->ShowOnly(0);
    group->SetPlace(At(10));
    Watch(*group).before = [](Thing&, Sight& sight)
    {
        sight.Fade(0.5f);
        sight.Pick(2, 0.25f);
        sight.Pick(7); // Not there.
        sight.Pick(0);
        return true;
    };
    const Held<Thing> top = Group({group, Seeable("d", At(10)), Group({Seeable("e", At(10))})});
    Watch(*top->Child(2)).before = [](Thing&, Sight&) { return false; };
    Watch(*top).before = [](Thing&, Sight& sight)
    {
        sight.Fade(0.5f);
        return true;
    };
    Update(*top, {});
    SightList list;
    See(*top, EyeAt(0), list);
    CHECK_EQ(Names(list), std::string("cad"));
    REQUIRE(list.shapes.Size() == 3);
    CHECK(list.shapes[0].solid == 0.0625f && list.shapes[1].solid == 0.25f && list.shapes[2].solid == 0.5f);
    CHECK(list.shapes[0].place == At(13));
}

TEST_CASE("watcher: two sides of a plane, keeping order, and notes before and after")
{
    const Held<Thing> sides = Group({Seeable("l", At(20, -3)), Seeable("r", At(20, 3))});
    const Held<Thing> top = Group({Seeable("a", At(10)), sides, Seeable("b", At(10))});
    const Held<Something> what(new Something);
    Watching& w = Watch(*sides);
    w.before = [&](Thing&, Sight& sight)
    {
        const bool isLeft = sight.Of().place.move.y < 0; // The side of the camera goes last.
        sight.Pick(isLeft ? 1 : 0);
        sight.Pick(isLeft ? 0 : 1);
        sight.KeepOrder();
        sight.Say(*what, 1);
        return true;
    };
    w.after = [&](Thing&, Sight& sight) { sight.Say(*what, 2); };
    Update(*top, {});
    CHECK_EQ(Look(*top, EyeAt(0, -1)), std::string("arlb"));
    SightList list;
    See(*top, EyeAt(0, 1), list);
    CHECK_EQ(Names(list), std::string("alrb"));
    REQUIRE(list.shapes.Size() == 4 && list.notes.Size() == 2);
    CHECK(!list.shapes[0].keepsOrder && list.shapes[1].keepsOrder && list.shapes[2].keepsOrder);
    CHECK(!list.shapes[3].keepsOrder);
    CHECK(list.notes[0].before == 1 && list.notes[0].value == 1 && list.notes[0].what == what.Get());
    CHECK(list.notes[1].before == 3 && list.notes[1].value == 2);
}

TEST_CASE("watcher: what turns to the camera takes all below along, until the next pass")
{
    const Held<Thing> leaf = Seeable("l", At(1)), plate = Group({Group({leaf})});
    plate->SetPlace(At(10));
    plate->SetBallAroundPlace(true);
    Watch(*plate).before = [](Thing&, Sight& sight)
    {
        sight.Turn({{{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}});
        return true;
    };
    const Held<Thing> top = Group({plate, Seeable("n", At(12))});
    Update(*top, {});
    const Ball around = plate->WorldBall();
    CHECK(leaf->WorldPlace() == At(11));
    for (int i = 0; i < 2; ++i)
    {
        SightList list;
        See(*top, EyeAt(0), list);
        REQUIRE(list.shapes.Size() == 2);
        CHECK(list.shapes[0].place.move == (Point3{10, 1, 0}) && list.shapes[0].ball.middle == (Point3{10, 1, 0}));
        CHECK(list.shapes[0].place.turn == plate->WorldPlace().turn && plate->WorldPlace().move == (Point3{10, 0, 0}));
        CHECK(SameBits(plate->WorldBall(), around));
        CHECK(top->Waits());
    }
    Update(*top, {});
    CHECK(leaf->WorldPlace() == At(11) && plate->WorldPlace() == At(10));
}

TEST_CASE("watcher: a copy has its own, that points inside the copy")
{
    const Held<Thing> model = Group({Seeable("a", At(10)), Seeable("b", At(10))});
    Watching& w = Watch(*model);
    w.target = Link(*model->Child(1));
    const Held<Thing> copy = Copy(*model);
    const Watching* const own = static_cast<const Watching*>(copy->Watches());
    REQUIRE(own != nullptr);
    CHECK(own != &w && own->target.Get() == copy->Child(1) && w.target.Get() == model->Child(1));
}

TEST_CASE("sight: a chain of 100,000 things")
{
    // From the end to the top, because hanging looks upwards.
    Held<Thing> top = Seeable("x", At(10));
    for (int i = 0; i < 100000; ++i)
        top = Group({top});
    Update(*top, {});
    CHECK_EQ(Look(*top, EyeAt(0)), std::string("x"));
}
