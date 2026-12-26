// Copies, bent shapes and extra data, from the rules in scene/BEHAVIOUR.md.
#include "Check.h"
#include "Made.h"

#include "septim/scene/Copy.h"
#include "septim/scene/Find.h"

#include <functional>
#include <string>
#include <thread>
#include <vector>

using septim::core::Join;

namespace
{
struct Something final : Drawn
{
};
struct Number final : Extra
{
    Number(int v, bool s) : value(v), isShared(s) {}
    Held<Extra> Copy() const override { return isShared ? Held<Extra>() : Held<Extra>(new Number(value, false)); }
    int value;
    bool isShared;
};
// Moves another thing by the time, as an animation at the top of a model does.
struct Moves final : Mover
{
    explicit Moves(Link to) : target(std::move(to)) {}
    bool Move(Thing&, const Pass& pass) noexcept override
    {
        ++turns;
        if (Thing* const t = target.Get())
            t->SetPlace(At(pass.time));
        return true;
    }
    Held<Mover> Copy() const override
    {
        const Held<Moves> r(new Moves(target));
        r->partner = partner;
        return r;
    }
    void Follow(const Copies& copies) override
    {
        copies.Follow(target);
        partner = copies.Of(partner);
    }
    Link target;
    const Mover* partner = nullptr;
    int turns = 0;
};
Held<const Pulls> PullsOf(std::vector<Ball> balls)
{
    Held<Pulls> r(new Pulls);
    for (const Ball& b : balls)
        r->balls.Add(b);
    return r;
}

// top: 0 hole, 1 the skeleton with two bones, 2 the bent shape, 3 hidden, and a hole at the end.
Held<Thing> Person()
{
    const Held<Thing> top = Thing::Make(), root = Thing::Make(), arm = Thing::Make(), hand = Thing::Make(),
                      skin = Thing::Make(), extra = Shape(At(0, 5, 0, 2), 1);
    top->SetName("Person");
    top->SetPlace(At(100));
    root->SetName("root");
    arm->SetName("arm");
    arm->SetPlace(At(1));
    hand->SetName("hand");
    hand->SetPlace(At(2));
    skin->SetName("skin");
    top->HangAt(1, root);
    root->Hang(arm);
    arm->Hang(hand);
    top->HangAt(2, skin);
    top->HangAt(3, extra);
    top->HangAt(5, Thing::Make());
    top->HangAt(4, Thing::Make());
    top->TakeOut(4);
    top->TakeOut(5);
    extra->SetHidden(true);
    skin->SetDrawn(Held<const Drawn>(new Something));
    septim::core::Set<Link> bones;
    bones.Add(Link(*arm));
    bones.Add(Link(*hand));
    skin->SetBones(PullsOf({{{0, 0, 0}, 1}, {{0, 1, 0}, 2}}), bones);
    const Held<Moves> a(new Moves(Link(*hand))), b(new Moves(Link()));
    a->partner = b.Get();
    top->Add(a);
    hand->Add(b);
    top->AddExtra("own", Held<Extra>(new Number(7, false)));
    top->AddExtra("shared", Held<Extra>(new Number(8, true)));
    return top;
}
} // namespace

TEST_CASE("bones: the ball of a bent shape is that of its bones, and follows them")
{
    const Held<Thing> top = Thing::Make(), arm = Shape(At(1), 0), hand = Shape(At(2, 0, 0, 3), 0), skin = Thing::Make();
    top->Hang(arm);
    arm->Hang(hand);
    top->Hang(skin);
    skin->SetPlace(At(1000)); // Does not count.
    septim::core::Set<Link> bones;
    bones.Add(Link(*arm));
    bones.Add(Link(*hand));
    bones.Add(Link(*top));
    skin->SetBones(PullsOf({{{0, 0, 0}, 1}, {{0, 1, 0}, 2}, {{70, 0, 0}, 0}}), bones);
    Update(*top, {});
    CHECK(SameBits(skin->WorldBall(), Join({{1, 0, 0}, 1}, {{3, 3, 0}, 6})));
    CHECK(SameBits(top->WorldBall(), skin->WorldBall()));
    arm->SetPlace(At(50)); // Nobody tells the shape.
    Update(*top, {});
    CHECK(SameBits(skin->WorldBall(), Join({{50, 0, 0}, 1}, {{52, 3, 0}, 6})));
    CHECK(SameBits(top->WorldBall(), skin->WorldBall()));
    // A bone that ended does not count any more.
    CHECK(skin->Bones().Size() == 3 && skin->Bones()[1].Get() == hand.Get());
    {
        const Held<Thing> gone = Thing::Make();
        bones = septim::core::Set<Link>();
        bones.Add(Link(*gone));
        bones.Add(Link(*arm));
    }
    skin->SetBones(PullsOf({{{0, 0, 0}, 1}, {{0, 1, 0}, 2}}), bones);
    Update(*top, {});
    CHECK(SameBits(skin->WorldBall(), Ball{{50, 1, 0}, 2}));
    skin->SetBones(nullptr, septim::core::Set<Link>());
    Update(*top, {});
    CHECK_EQ(skin->WorldBall().radius, 0.0f);
    Update(*top, {});
    CHECK(!top->Waits());
}

TEST_CASE("life: a shape under its own bone does not keep itself alive")
{
    Held<Thing> bone = Thing::Make();
    const Link link(*bone);
    {
        const Held<Thing> skin = Thing::Make();
        septim::core::Set<Link> bones;
        bones.Add(link);
        skin->SetBones(PullsOf({{{0, 0, 0}, 1}}), bones);
        bone->Hang(skin);
    }
    CHECK(link.Get() == bone.Get());
    bone = nullptr;
    CHECK(link.Get() == nullptr);
}

TEST_CASE("extra data: by name, and the first of a name stays")
{
    const Held<Thing> t = Thing::Make();
    CHECK(t->AddExtra("BSX", Held<Extra>(new Number(1, false))));
    CHECK(!t->AddExtra("BSX", Held<Extra>(new Number(2, false))));
    CHECK(!t->AddExtra("", Held<Extra>(new Number(3, false))) && !t->AddExtra("x", nullptr));
    CHECK(t->AddExtra("bsx", Held<Extra>(new Number(4, false))));
    const auto value = [&](const char* name)
    {
        const Extra* const e = t->FindExtra(name);
        return e != nullptr ? static_cast<const Number*>(e)->value : 0;
    };
    CHECK(value("BSX") == 1 && value("bsx") == 4 && value("Bsx") == 0 && value("") == 0);
    CHECK(static_cast<bool>(t->RemoveExtra("BSX")) && !t->RemoveExtra("BSX"));
    CHECK(value("BSX") == 0 && value("bsx") == 4);
}

TEST_CASE("copy (check 6): a bent shape points at the bones of the copy")
{
    const Held<Thing> model = Person();
    const Held<Thing> copy = Copy(*model);
    Thing *const skin = FindByName(*copy, "skin"), *const arm = FindByName(*copy, "arm"),
                 *const hand = FindByName(*copy, "hand");
    REQUIRE(skin != nullptr && arm != nullptr && hand != nullptr);
    CHECK(arm != FindByName(*model, "arm") && hand != FindByName(*model, "hand"));
    REQUIRE(skin->Bones().Size() == 2);
    CHECK(skin->Bones()[0].Get() == arm && skin->Bones()[1].Get() == hand);

    // The copy moves, and nothing of the model does.
    copy->SetPlace(At(500));
    Update(*copy, {10});
    CHECK(hand->WorldPlace() == At(511));
    CHECK(SameBits(skin->WorldBall(), Join({{501, 0, 0}, 1}, {{511, 1, 0}, 2})));
    CHECK(FindByName(*model, "hand")->Place() == At(2) && model->Place() == At(100));
    CHECK(FindByName(*model, "skin")->WorldBall().radius == 0 && model->Waits());
}

TEST_CASE("copy: what is its own, what is shared, and holes")
{
    const Held<Thing> model = Person();
    model->ShowOnly(2);
    const Held<Thing> copy = Copy(*model);
    CHECK(copy->Parent() == nullptr && copy->Place() == model->Place());
    CHECK(copy->WorldPlace() == At(0) && copy->Waits());
    CHECK_EQ(copy->Children(), model->Children());
    REQUIRE(copy->Children() == 5);
    for (std::uint32_t i = 0; i < copy->Children(); ++i)
    {
        const Thing *const a = model->Child(i), *const b = copy->Child(i);
        CHECK((a == nullptr) == (b == nullptr));
        CHECK(copy->Shows(i) == (i == 2));
        if (a == nullptr || b == nullptr)
            continue;
        CHECK(a != b && b->Parent() == copy.Get() && b->Number() == i);
        CHECK(a->NameText() == b->NameText() && a->Draws() == b->Draws() && a->BonePulls() == b->BonePulls());
        CHECK(a->IsHidden() == b->IsHidden() && SameBits(a->Place(), b->Place()));
    }
    const std::uint32_t added = copy->Hang(Thing::Make());
    CHECK_EQ(added, 5U);
    // Movers of its own, that point inside the copy.
    REQUIRE(copy->Movers() == 1);
    const Moves &m = static_cast<const Moves&>(copy->MoverAt(0)), &old = static_cast<const Moves&>(model->MoverAt(0));
    CHECK(&m != &old && m.target.Get() == FindByName(*copy, "hand") && old.target.Get() == FindByName(*model, "hand"));
    CHECK(m.partner == &FindByName(*copy, "hand")->MoverAt(0));
    CHECK(copy->FindExtra("own") != nullptr && copy->FindExtra("own") != model->FindExtra("own"));
    CHECK(copy->FindExtra("shared") != nullptr && copy->FindExtra("shared") == model->FindExtra("shared"));

    // A ball of its own at no place of its own, and a branch out of the middle of a model.
    const Held<Thing> ball = Shape(At(0), 3), group = Thing::Make();
    group->Hang(ball);
    group->SetBallAroundPlace(true);
    const Held<Thing> second = Copy(*group), third = Copy(*ball);
    Update(*second, {});
    Update(*third, {});
    CHECK(second->WorldBall().radius == 3 && third->WorldBall().radius == 3 && third->Parent() == nullptr);
    CHECK(ball->Parent() == group.Get());
}

TEST_CASE("copy: a pointer out of the model stays, and a table of names follows")
{
    struct Named final : Mover
    {
        Held<Mover> Copy() const override
        {
            const Held<Named> r(new Named);
            r->model = this;
            r->outside = outside;
            return r;
        }
        void Follow(const Copies& copies) override
        {
            names.AddCopies(model->names, copies);
            copies.Follow(outside);
        }
        NameTable names;
        Link outside;
        const Named* model = nullptr;
    };
    const Held<Thing> model = Person(), other = Thing::Make();
    const Held<Named> named(new Named);
    model->Add(named);
    named->names.AddBranch(*model);
    named->names.Add("other", *other);
    named->outside = Link(*other);
    const Held<Thing> copy = Copy(*model);
    REQUIRE(copy->Movers() == 2);
    const Named& n = static_cast<const Named&>(copy->MoverAt(1));
    CHECK(n.outside.Get() == other.Get() && n.names.Find("other") == other.Get());
    CHECK(n.names.Find("hand") == FindByName(*copy, "hand") && n.names.Find("Person") == copy.Get());
    CHECK(named->names.Find("hand") == FindByName(*model, "hand"));
    CHECK_EQ(n.names.Count(), named->names.Count());
}

TEST_CASE("copy: a deep model, and the same after a pass as the model")
{
    const Held<Thing> model = Thing::Make();
    Held<Thing> at = model;
    for (int i = 0; i < 20000; ++i)
    {
        const Held<Thing> next = Shape({septim::core::AboutZ(0.1f), {1, static_cast<float>(i % 5), 0}, 1}, 1);
        at->HangAt(at.Get() == model.Get() ? at->Children() + 1 : static_cast<std::uint32_t>(i % 3), next);
        if (i % 2 == 0)
            at = next;
        if (i % 4000 == 0) // Hanging looks for a ring upwards, so not too deep.
            at = model;
    }
    const Held<Thing> copy = Copy(*model);
    Update(*model, {});
    Update(*copy, {});
    int wrong = 0, count = 0;
    const std::function<void(const Thing&, const Thing&)> look = [&](const Thing& a, const Thing& b)
    {
        ++count;
        wrong += !SameBits(a.WorldPlace(), b.WorldPlace()) || !SameBits(a.WorldBall(), b.WorldBall());
        wrong += a.Children() != b.Children();
        for (std::uint32_t i = 0; i < a.Children() && i < b.Children(); ++i)
            if (a.Child(i) != nullptr && b.Child(i) != nullptr)
                look(*a.Child(i), *b.Child(i));
            else
                wrong += a.Child(i) != b.Child(i);
    };
    look(*model, *copy);
    CHECK_EQ(wrong, 0);
    CHECK(count > 15000);
}

TEST_CASE("copy: four threads copy one model at the same time")
{
    const Held<Thing> model = Person();
    int wrong[4] = {};
    std::vector<std::thread> threads;
    for (int& w : wrong)
        threads.emplace_back(
            [&]
            {
                for (int i = 1; i <= 300; ++i)
                {
                    const Held<Thing> copy = Copy(*model);
                    Update(*copy, {static_cast<float>(i)});
                    const Thing* const hand = FindByName(*copy, "hand");
                    w += hand == nullptr || !(hand->WorldPlace() == At(static_cast<float>(101 + i)));
                }
            });
    for (std::thread& t : threads)
        t.join();
    CHECK_EQ(wrong[0] + wrong[1] + wrong[2] + wrong[3], 0);
}
