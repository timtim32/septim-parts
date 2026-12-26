// Names and finding, from the rules in scene/BEHAVIOUR.md.
#include "Check.h"
#include "CountMemory.h"
#include "Made.h"

#include "septim/scene/Find.h"

#include <string>
#include <thread>
#include <vector>

namespace
{
Held<Thing> Named(const char* name)
{
    Held<Thing> r = Thing::Make();
    r->SetName(name);
    return r;
}
struct Something final : Drawn
{
};
Held<Thing> Solid(float x, float radius)
{
    Held<Thing> r = Shape(At(x), radius);
    r->SetDrawn(Held<const Drawn>(new Something));
    return r;
}
} // namespace

TEST_CASE("names: none and an empty one are the same")
{
    const Held<Thing> t = Thing::Make();
    CHECK_EQ(std::string(t->Name()), "");
    t->SetName("Bip01 Head");
    CHECK_EQ(std::string(t->Name()), "Bip01 Head");
    t->SetName("");
    CHECK(t->NameText() == nullptr);
    t->SetName("x");
    t->SetName(static_cast<const char*>(nullptr));
    CHECK(t->NameText() == nullptr);
}

TEST_CASE("find (check 4): of two with the same name on different depths the first of the walk")
{
    const Held<Thing> top = Named("top"), hand = Named("Hand"), weapon = Named("Weapon"), hung = Named("Weapon"),
                      late = Named("Weapon");
    top->Hang(Named(""));
    top->HangAt(4, hand);
    hand->Hang(Named("finger"));
    hand->Hang(weapon); // Deeper, but it comes before the one behind the hand.
    weapon->Hang(hung);
    top->Hang(late);
    CHECK(FindByName(*top, "Weapon") == weapon.Get());
    CHECK(FindByName(*weapon, "Weapon") == weapon.Get());
    CHECK(FindByName(*top, "top") == top.Get());
    CHECK(FindByName(*hand, "top") == nullptr); // Not above it.
    CHECK(FindByName(*hung, "Hand") == nullptr);
    // To the letter, and nothing for no name.
    CHECK(FindByName(*top, "weapon") == nullptr && FindByName(*top, "Weapo") == nullptr);
    CHECK(FindByName(*top, "") == nullptr && FindByName(*top, nullptr) == nullptr);
    // Hidden things are found, and children that are not shown.
    hand->SetHidden(true);
    top->ShowOnly(0);
    CHECK(FindByName(*top, "Weapon") == weapon.Get());
    hand->TakeOut(1);
    CHECK(FindByName(*top, "Weapon") == late.Get());

    // The other way: the last one that was added.
    NameTable names;
    hand->Hang(weapon);
    names.AddBranch(*top);
    CHECK(names.Find("Weapon") == late.Get());
    CHECK_EQ(names.Count(), 4U);
    names.Add("Weapon", *hung);
    CHECK(names.Find("Weapon") == hung.Get() && names.Count() == 4);
    CHECK(names.Find("Hand") == hand.Get() && names.Find("hand") == nullptr);
    names.Add("Handle", *late); // A name of its own.
    names.Add("", *late);
    names.Add(nullptr, *late);
    CHECK(names.Find("Handle") == late.Get() && names.Count() == 5);
    CHECK(names.Find("") == nullptr && names.Find(nullptr) == nullptr);
    {
        const Held<Thing> gone = Named("gone");
        names.Add(gone->Name(), *gone);
        CHECK(names.Find("gone") == gone.Get());
    }
    CHECK(names.Find("gone") == nullptr); // It ended.
}

TEST_CASE("find: in a large branch, from several threads at once, and without asking for memory")
{
    const Held<Thing> top = Named("top");
    Held<Thing> at = top, last;
    for (int i = 0; i < 3000; ++i)
    {
        last = Named(("n" + std::to_string(i)).c_str());
        at->Hang(last);
        if (i % 3 == 0)
            at = last;
    }
    NameTable names;
    names.AddBranch(*top);
    MemoryAsked();
    const bool isRight = FindByName(*top, "n2999") == last.Get() && names.Find("n2999") == last.Get();
    const std::size_t asked = MemoryAsked().times;
    CHECK(isRight);
    CHECK_EQ(asked, 0U);
    int wrong[4] = {};
    std::vector<std::thread> threads;
    for (int& w : wrong)
        threads.emplace_back(
            [&]
            {
                for (int i = 0; i < 3000; i += 50)
                {
                    const std::string name = "n" + std::to_string(i);
                    const Thing* const t = FindByName(*top, name.c_str());
                    w += t == nullptr || name != t->Name() || names.Find(name.c_str()) != t;
                }
            });
    for (std::thread& t : threads)
        t.join();
    CHECK_EQ(wrong[0] + wrong[1] + wrong[2] + wrong[3], 0);
}

TEST_CASE("find by ray: shapes whose ball it meets, by number, without what is hidden")
{
    const Held<Thing> top = Thing::Make(), group = Thing::Make(), aside = Thing::Make();
    const Held<Thing> a = Solid(10, 1), b = Solid(5, 1), c = Solid(20, 1), d = Solid(30, 1);
    top->Hang(a);
    top->Hang(aside);
    aside->SetPlace(At(0, 100));
    aside->Hang(Solid(1, 1));
    top->Hang(group);
    group->Hang(b);
    group->Hang(c);
    top->Hang(d);
    top->Hang(Shape(At(8), 1)); // Nothing to draw, so no shape.
    Update(*top, {});
    const auto found = [&](const Point3& start)
    {
        septim::core::Set<const Thing*> r;
        FindByRay(*top, {start, {0.1f, 0, 0}}, r);
        return std::vector<const Thing*>(r.begin(), r.end());
    };
    CHECK(found({0, 0, 0}) == (std::vector<const Thing*>{a.Get(), b.Get(), c.Get(), d.Get()}));
    CHECK(found({15, 0, 0}) == (std::vector<const Thing*>{c.Get(), d.Get()}));
    CHECK(found({0, 50, 0}).empty());
    c->SetHidden(true);
    CHECK(found({0, 0, 0}) == (std::vector<const Thing*>{a.Get(), b.Get(), d.Get()}));
    group->SetHidden(true);
    CHECK(found({0, 0, 0}) == (std::vector<const Thing*>{a.Get(), d.Get()}));
    top->ShowOnly(3);
    Update(*top, {});
    CHECK(found({0, 0, 0}) == (std::vector<const Thing*>{d.Get()}));
    top->SetHidden(true);
    CHECK(found({0, 0, 0}).empty());
}
