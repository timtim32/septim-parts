// A world that is saved as bytes and given back goes on to the last bit.
#include "Man.h"

#include <cstring>
#include <memory>

using namespace places;

namespace
{
// Something of everything: a pile that falls, a dead man, a lamp on a chain, a thing in the hand, one in water, a trap
// that turns, an arrow in the lamp, somebody who walks, and a zone that all of them come through.
struct Busy
{
    explicit Busy(const Settings& settings = Settings()) : world(settings)
    {
        AddStill(world, Floor(600, 12));
        for (int i = 0; i < 12; ++i)
        {
            Body box =
                Thing({Box({6, 9, 4})}, {static_cast<float>(i % 3) * 7, static_cast<float>(i) * 2, 15.0f + 9 * i});
            box.place.turn = About({1, static_cast<float>(i), 2}, 17.0f * static_cast<float>(i));
            box.user = 100u + static_cast<std::uint64_t>(i);
            pile.push_back(world.Add(box));
        }
        man = MakeMan(world, {{120, 0, 60}, About({1, 0, 0}, 30)});
        for (const BodyId limb : man.limbs)
            world.Wake(limb);
        const BodyId hook = AddStill(world, Box({2, 2, 2}), {-100, 0, 150});
        lamp = world.Add(Thing({Box({5, 5, 10})}, {-100, 0, 110}, 8));
        Joint chain;
        chain.kind = Joint::Kind::Ball;
        chain.one = lamp;
        chain.other = hook;
        chain.its.at = {0, 0, 40};
        joint = world.AddJoint(chain);
        CHECK(static_cast<bool>(joint));
        CHECK(world.SetSpeed(lamp, {60, 0, 0}, {}));
        held = world.Add(Thing({Box({4, 4, 4})}, {0, -80, 60}, 3));
        CHECK(world.Hold(held, Grip(), {0, -80, 60}));
        wet = world.Add(Thing({Box({8, 8, 3})}, {60, -80, 40}, 5));
        Medium water;
        water.gravity = -0.2f;
        water.brakeUp = water.brakeSideways = water.brakeSpin = 2;
        CHECK(world.Enter(wet, water));
        Body turns;
        turns.shape = Shape::Make({Box({40, 3, 10})}, Shape::For::Still);
        turns.motion = Motion::Driven;
        turns.place.at = {0, 60, 12};
        trap = world.Add(turns);
        Body arrow = Thing({Box({0.3f, 10, 0.3f})}, {-100, -8, 110}, 0.5f);
        arrow.motion = Motion::Driven;
        sticks = world.Add(arrow);
        CHECK(world.Stick(sticks, lamp));
        Body zone;
        zone.shape = Shape::Make({Box({60, 60, 20})}, Shape::For::Still);
        zone.zone = true;
        zone.place.at = {0, 0, 20};
        world.Add(zone);
        Body walker = turns;
        walker.shape = Shape::Make({Box({10, 10, 60})}, Shape::For::Still);
        walker.place.at = {200, 40, 60};
        walks = world.Add(walker);
        out = world.Add(Thing({Box({4, 4, 4})}, {300, 0, 60}, 3));
        CHECK(world.TakeOut(out));
    }

    // What the game does in step `i`.
    void Step(int i)
    {
        const float t = static_cast<float>(i);
        CHECK(world.Drive(trap, {{0, 60, 12}, About({0, 0, 1}, 2 * t)}));
        world.MoveHold(held, {30 * std::sin(t / 20), -80, 60});
        CHECK(world.Put(walks, {{200 - 3 * t, 40, 60}, {}}));
        if (i == 50)
            CHECK(world.LetGo(held));
        if (i == 55)
        {
            CHECK(world.PutBack(out));
            CHECK(world.Wake(out));
        }
        if (i % 30 == 7)
            CHECK(world.Push(pile[static_cast<size_t>(i) % pile.size()], {40, 90, 60}, world.Read(pile[0]).place.at));
        CHECK(world.Step());
    }

    World world;
    std::vector<BodyId> pile;
    Man man;
    JointId joint;
    BodyId lamp, held, wet, trap, sticks, walks, out;
};

using Bytes = std::vector<std::uint8_t>;
Bytes Saved(const World& world)
{
    Bytes bytes;
    world.Save(bytes);
    return bytes;
}

bool Same(const std::vector<Touch>& a, const std::vector<Touch>& b)
{
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].begins != b[i].begins || a[i].one.who.body != b[i].one.who.body ||
            a[i].other.who.body != b[i].other.who.body || a[i].speed != b[i].speed || a[i].point.x != b[i].point.x)
            return false;
    return true;
}
} // namespace

TEST_CASE("a world that is given back goes on to the last bit, in itself and in another one made alike")
{
    for (const int when : {0, 1, 5, 12, 33, 49, 52, 90, 200, 420})
    {
        Busy first;
        for (int i = 0; i < when; ++i)
            first.Step(i);
        if (when > 55) // It stays out until then, and that is what a body is.
            CHECK(first.world.Read(first.out).place.at.z < 60);
        const Bytes bytes = Saved(first.world);

        std::vector<Bytes> way;
        std::vector<std::vector<Touch>> touches;
        for (int i = when; i < when + 150; ++i)
        {
            first.Step(i);
            way.push_back(Saved(first.world));
            touches.push_back(first.world.Touches());
        }

        Busy second; // It went another way before.
        for (int i = 0; i < 20; ++i)
        {
            second.world.Put(second.pile[3], {{0, static_cast<float>(i), 200}, {}});
            second.world.Step();
        }
        if (when > 55)
            CHECK(second.world.PutBack(second.out));
        if (when <= 55)
            CHECK(first.world.TakeOut(first.out));
        for (Busy* each : {&first, &second})
        {
            std::string wrong = "?";
            CHECK(each->world.Restore(bytes.data(), bytes.size(), &wrong));
            CHECK_EQ(wrong, "");
            CHECK(Saved(each->world) == bytes);
            bool same = true, told = true;
            for (int i = 0; i < 150; ++i)
            {
                each->Step(when + i);
                same = same && Saved(each->world) == way[static_cast<size_t>(i)];
                told = told && Same(each->world.Touches(), touches[static_cast<size_t>(i)]);
            }
            CHECK(same);
            CHECK(told);
        }
    }
}

TEST_CASE("what wakes at once goes the same way whatever was there before")
{
    // A wide plate falls on stacks that sleep, and wakes them all in one step. In which order it comes upon them is
    // another one after the bodies have been elsewhere.
    struct Stacks
    {
        Stacks()
        {
            AddStill(world, Floor(600, 12));
            for (int i = 0; i < 36; ++i)
                stacks.push_back(world.Add(Thing({Box({5, 5, 5})}, {static_cast<float>(i % 9) * 14 - 56,
                                                                    static_cast<float>(i / 18) * 20,
                                                                    5.0f + 10 * static_cast<float>(i / 9 % 2)})));
            plate = world.Add(Thing({Box({70, 30, 2})}, {0, 10, 40}, 20));
        }
        World world;
        std::vector<BodyId> stacks;
        BodyId plate;
    };
    Stacks one;
    for (const BodyId box : one.stacks)
        one.world.Wake(box);
    for (int i = 0; i < 200; ++i)
        one.world.Step();
    CHECK(one.world.Moved().empty());
    one.world.Put(one.plate, {{0, 10, 60}, {}});
    one.world.Wake(one.plate);
    const Bytes bytes = Saved(one.world);
    std::vector<Bytes> way;
    size_t most = 0;
    for (int i = 0; i < 150; ++i)
    {
        const size_t before = one.world.Moved().size();
        one.world.Step();
        most = std::max(most, one.world.Moved().size() - std::min(before, one.world.Moved().size()));
        way.push_back(Saved(one.world));
    }
    CHECK(most > 5);
    for (int trial = 0; trial < 6; ++trial)
    {
        Stacks other;
        for (int i = 0; i < 40; ++i)
        {
            const size_t which = static_cast<size_t>(i * 7 + trial * 5) % other.stacks.size();
            const float far = static_cast<float>((i * 37 + trial * 11) % 400) - 200;
            other.world.Put(other.stacks[which], {{far, 100 - far, 300}, {}});
            other.world.Wake(other.stacks[which]);
            other.world.Step();
        }
        CHECK(other.world.Restore(bytes.data(), bytes.size()));
        bool same = true;
        for (const Bytes& each : way)
        {
            other.world.Step();
            same = same && Saved(other.world) == each;
        }
        CHECK(same);
    }
}

TEST_CASE("a hundred times saved and given back changes nothing")
{
    Busy one, other;
    for (int i = 0; i < 300; ++i)
    {
        one.Step(i);
        other.Step(i);
        if (i % 3 != 0)
            continue;
        const Bytes bytes = Saved(one.world);
        CHECK(one.world.Restore(bytes.data(), bytes.size()));
        CHECK(Saved(one.world) == bytes);
    }
    CHECK(Saved(one.world) == Saved(other.world));
}

TEST_CASE("another shape between two steps does not reach into what is given back")
{
    Busy one;
    for (int i = 0; i < 100; ++i)
        one.Step(i);
    const Bytes bytes = Saved(one.world);
    for (int i = 100; i < 130; ++i)
        one.Step(i);
    const Bytes later = Saved(one.world);
    CHECK(one.world.SetSize(one.pile[2], 2));
    CHECK(!one.world.Restore(bytes.data(), bytes.size()));
    CHECK(one.world.SetSize(one.pile[2], 1));
    CHECK(one.world.Restore(bytes.data(), bytes.size()));
    for (int i = 100; i < 130; ++i)
        one.Step(i);
    CHECK(Saved(one.world) == later);
}

TEST_CASE("bytes that are cut off, damaged, newer or from another world are refused, and nothing changes")
{
    Busy one;
    for (int i = 0; i < 40; ++i)
        one.Step(i);
    const Bytes good = Saved(one.world);
    one.Step(40);
    const Bytes now = Saved(one.world);
    std::string wrong;
    const auto refused = [&](const Bytes& bytes)
    {
        wrong.clear();
        const bool no = !one.world.Restore(bytes.data(), bytes.size(), &wrong);
        return no && !wrong.empty() && Saved(one.world) == now;
    };
    for (size_t size = 0; size < good.size(); size += size < 64 ? 1 : 977)
        CHECK(refused(Bytes(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(size))));
    for (size_t at = 0; at < good.size(); at += at < 64 ? 1 : 977)
    {
        Bytes bad = good;
        bad[at] ^= 0x10;
        CHECK(refused(bad));
    }
    Bytes longer = good;
    longer.push_back(0);
    CHECK(refused(longer));
    Bytes newer = good;
    ++newer[4];
    CHECK(refused(newer));
    CHECK(wrong.find("version 2") != std::string::npos);
    CHECK(!one.world.Restore(nullptr, 5));

    World empty;
    CHECK(!empty.Restore(good.data(), good.size(), &wrong));
    CHECK(refused(Saved(empty)));
    Busy without;
    without.world.Remove(without.pile[4]);
    CHECK(!without.world.Restore(good.data(), good.size(), &wrong));
    Busy heavier;
    heavier.world.SetWeight(heavier.pile[4], 7);
    CHECK(!heavier.world.Restore(good.data(), good.size(), &wrong));
    CHECK(wrong.find("is not the one") != std::string::npos);
    Busy loosened;
    loosened.world.RemoveJoint(loosened.joint);
    CHECK(!loosened.world.Restore(good.data(), good.size(), &wrong));
    CHECK(one.world.Restore(good.data(), good.size(), &wrong));

    // Too little room for the touches: then what was there comes back.
    Settings small;
    small.mostTouches = small.mostPairs = 4;
    Busy tight(small);
    const Bytes before = Saved(tight.world);
    CHECK(!tight.world.Restore(good.data(), good.size(), &wrong));
    CHECK(wrong.find("room") != std::string::npos);
    CHECK(Saved(tight.world) == before);
}
