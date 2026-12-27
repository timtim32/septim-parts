// People and animals: driven bodies that the walking part puts somewhere else between the steps.
#include "Man.h"

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <atomic>
#include <thread>

using namespace places;

namespace
{
constexpr std::uint32_t PERSON = 1, THING = 2;

// People and loose things do not meet: the walking part gives those a push.
class Rules final : public Meetings
{
public:
    bool MayMeet(const Named& one, const Named& other) const override { return one.layer + other.layer != 3; }
};

struct Count
{
    int begins = 0, ends = 0;
    void Take(const World& world, BodyId one, BodyId other)
    {
        for (const Touch& touch : world.Touches())
        {
            const BodyId a = touch.one.who.body, b = touch.other.who.body;
            if ((a == one && b == other) || (a == other && b == one))
                ++(touch.begins ? begins : ends);
        }
    }
};

Shape Upright(float radius, float height)
{
    Piece capsule;
    capsule.kind = Piece::Kind::Capsule;
    capsule.radius = radius;
    capsule.ends[0] = {0, 0, radius};
    capsule.ends[1] = {0, 0, height - radius};
    return Shape::Make({capsule}, Shape::For::Loose);
}

Body Person(Vec at)
{
    Body person;
    person.shape = Upright(20, 130);
    person.motion = Motion::Driven;
    person.layer = PERSON;
    person.place.at = at;
    return person;
}

// Spikes that stand out of the floor. They can move, but do not now.
Body Spikes(Vec at)
{
    Body trap;
    trap.shape = Shape::Make({Box({15, 15, 20})}, Shape::For::Loose);
    trap.motion = Motion::Driven;
    trap.place.at = at;
    return trap;
}

Body Watcher(Vec half, Vec at)
{
    Body zone;
    zone.shape = Shape::Make({Box(half)}, Shape::For::Still);
    zone.place.at = at;
    zone.zone = true;
    return zone;
}
} // namespace

TEST_CASE("somebody walks through a zone and a trap that stands still, and past loose things")
{
    const Rules rules;
    Settings settings;
    settings.meetings = &rules;
    World world(settings);
    AddStill(world, Box({900, 500, 10}), {0, 0, -10});
    const BodyId trap = world.Add(Spikes({0, 0, 20})), zone = world.Add(Watcher({50, 50, 50}, {200, 0, 50}));
    Body stone = Thing({Box({5, 5, 5})}, {-150, 0, 5});
    stone.layer = THING;
    stone.awake = false;
    const BodyId lies = world.Add(stone);
    Vec at{-300, 0, 0};
    const BodyId walker = world.Add(Person(at));
    Steps(world, 120); // Everybody sleeps.

    Count hurt, in;
    int missed = 0, woke = 0;
    const auto take = [&]
    {
        hurt.Take(world, trap, walker);
        in.Take(world, zone, walker);
        woke += world.Read(lies).awake;
    };
    for (; at.x < 400; at.x += 2)
    {
        CHECK(world.Put(walker, {at, {}}));
        // A ray finds him there at once, and no longer where he was.
        const Found found = world.Ray({at.x + 100, 0, 100}, {at.x - 100, 0, 100});
        missed += !(found.who.body == walker) || std::abs(found.point.x - at.x - 20) > 0.1f;
        if (std::abs(at.x) < 1 || std::abs(at.x - 200) < 1) // In the middle of each he stands for a minute.
            Steps(world, 3600, take);
        Steps(world, 1, take);
    }
    CHECK_EQ(missed, 0);
    CHECK_EQ(woke, 0);
    CHECK(Length(Less(world.Read(lies).place.at, {-150, 0, 5})) < 0.1f);
    CHECK_EQ(hurt.begins, 1);
    CHECK_EQ(hurt.ends, 1);
    CHECK_EQ(in.begins, 1);
    CHECK_EQ(in.ends, 1);

    // Through a door into the trap, then somebody who comes back into it, and one who appears in it.
    CHECK(world.Put(walker, {{5, 0, 0}, {}}));
    Steps(world, 3, take);
    CHECK_EQ(hurt.begins, 2);
    CHECK(world.TakeOut(walker));
    Steps(world, 200, take);
    CHECK_EQ(hurt.ends, 2);
    CHECK(!world.Ray({100, 0, 100}, {-100, 0, 100}));
    CHECK(world.PutBack(walker));
    CHECK(world.Ray({100, 0, 100}, {-100, 0, 100}).who.body == walker);
    Steps(world, 3, take);
    CHECK_EQ(hurt.begins, 3);
    const BodyId other = world.Add(Person({-5, 0, 0}));
    Count too;
    Steps(world, 3, [&] { too.Take(world, trap, other); });
    CHECK_EQ(too.begins, 1);
}

TEST_CASE("somebody who sits down stays the same body")
{
    World world;
    const BodyId trap = world.Add(Spikes({0, 0, 20})), zone = world.Add(Watcher({50, 50, 50}, {0, 0, 50}));
    const BodyId walker = world.Add(Person({10, 0, 0}));
    CHECK(world.SetSize(walker, 1.1f));
    Count hurt, in;
    const auto after = [&](int steps)
    {
        Steps(world, steps,
              [&]
              {
                  hurt.Take(world, trap, walker);
                  in.Take(world, zone, walker);
              });
    };
    const auto top = [&] { return world.Ray({10, 0, 400}, {10, 0, 60}).point.z; };
    after(10);
    CHECK(std::abs(top() - 143) < 0.1f);

    // He shrinks to almost nothing, and grows back over some frames.
    for (const float size : {0.6f, 0.2f, 0.05f, 0.05f, 0.2f, 0.5f, 0.8f, 1.0f})
    {
        CHECK(world.SetShape(walker, Upright(20 * size, 130 * size)));
        CHECK(Length(Less(world.Read(walker).place.at, {10, 0, 0})) < 0.001f);
        CHECK(Length(Less(world.Between(walker, 0.5f).at, {10, 0, 0})) < 0.001f);
        after(size < 0.1f ? 300 : 1);
    }
    CHECK(std::abs(top() - 143) < 0.1f); // His size counts on.
    CHECK_EQ(hurt.begins, 1);
    CHECK_EQ(in.begins, 1);
    CHECK_EQ(hurt.ends + in.ends, 0);

    // One that does not reach them any more is out, and a large one is in again.
    Piece high = Box({5, 5, 5});
    high.place.at = {0, 0, 200};
    CHECK(world.SetShape(walker, Shape::Make({high}, Shape::For::Loose)));
    after(4);
    CHECK_EQ(hurt.ends, 1);
    CHECK_EQ(in.ends, 1);
    after(200);
    CHECK(world.SetShape(walker, Upright(20, 130)));
    after(3);
    CHECK_EQ(hurt.begins, 2);
    CHECK_EQ(in.begins, 2);

    CHECK(!world.SetShape(walker, Shape()));
    CHECK(!world.SetShape(walker, Shape::Make({Box({1, 1, 1})}, Shape::For::Loose, nullptr, 0.5f)));
    CHECK(!world.SetShape(BodyId(), Upright(20, 130)));
    const BodyId thing = world.Add(Thing({Box({5, 5, 5})}, {300, 0, 0}));
    CHECK(!world.SetShape(thing, Upright(20, 130)));
}

TEST_CASE("somebody who is put at the same place in each step rests, and is still there for a trap")
{
    World world;
    AddStill(world, Box({500, 500, 10}), {0, 0, -10});
    // Turned and higher up, so that the place has to be worked out.
    const Place place = {{12.3f, -45.6f, 7.8f}, About({0, 0, 1}, 33)};
    const BodyId walker = world.Add(Person(place.at));
    const BodyId stone = world.Add(Thing({Box({5, 5, 5})}, {12.3f, -45.6f + 25.1f, 5}));
    const BodyId trap = world.Add(Spikes({200, -45.6f, 40}));
    CHECK(world.Put(walker, place));
    Count hurt;
    size_t moved = 0;
    for (int step = 0; step < 400; ++step)
    {
        CHECK(world.Put(walker, place));
        Steps(world, 1);
        hurt.Take(world, trap, walker);
        if (step >= 200)
            moved += world.Moved().size();
    }
    CHECK_EQ(moved, 0u); // He, and the stone that lies against him.
    CHECK(!world.Read(stone).awake);
    CHECK_EQ(hurt.begins, 0);
    for (float x = 200; x > -100; x -= 5)
    {
        CHECK(world.Drive(trap, {{x, -45.6f, 40}, {}}));
        CHECK(world.Put(walker, place));
        Steps(world, 1);
        hurt.Take(world, trap, walker);
    }
    CHECK_EQ(hurt.begins, 1);
    CHECK_EQ(hurt.ends, 1);
}

TEST_CASE("who searches in the world himself can ask whom he met")
{
    World world;
    Body watch = Watcher({10, 10, 10}, {100, 0, 0});
    watch.user = 5;
    const BodyId zone = world.Add(watch);
    Piece near = Box({5, 5, 5}), far = Box({5, 5, 5});
    near.place.at.x = 200;
    near.material = 3;
    far.place.at.x = 300;
    far.material = 8;
    Body body;
    body.shape = Shape::Make({far, near}, Shape::For::Still);
    body.user = 12;
    body.layer = THING;
    const BodyId wall = world.Add(body);
    // One of another part.
    JPH::PhysicsSystem& physics = world.Physics();
    const float unit = 1.0f / 70.0f;
    const JPH::BodyID foreign = physics.GetBodyInterface().CreateAndAddBody(
        JPH::BodyCreationSettings(new JPH::SphereShape(5 * unit), JPH::Vec3(400 * unit, 0, 0), JPH::Quat::sIdentity(),
                                  JPH::EMotionType::Static, 0),
        JPH::EActivation::DontActivate);
    world.Step();

    class Asks final : public JPH::BodyFilter
    {
    public:
        explicit Asks(const World& its) : world(its) {}
        bool ShouldCollide(const JPH::BodyID& body) const override { return !world.WhoIs(body).zone; }
        bool ShouldCollideLocked(const JPH::Body& body) const override { return !world.WhoIs(body.GetID()).zone; }

    private:
        const World& world;
    };
    class Pieces final : public JPH::CastRayCollector
    {
    public:
        explicit Pieces(const World& its) : world(its) {}
        void OnBody(const JPH::Body& body) override { now = &body; }
        void AddHit(const JPH::RayCastResult& hit) override
        {
            met.push_back(world.WhoIs(*now, hit.mSubShapeID2));
            CHECK(static_cast<bool>(met.back()) == static_cast<bool>(world.WhoIs(hit.mBodyID)));
        }
        std::vector<Met> met;

    private:
        const World& world;
        const JPH::Body* now = nullptr;
    };

    const auto search = [&]
    {
        const Asks asks(world);
        Pieces pieces(world);
        physics.GetNarrowPhaseQuery().CastRay(JPH::RRayCast(JPH::Vec3::sZero(), JPH::Vec3(500 * unit, 0, 0)),
                                              JPH::RayCastSettings(), pieces, {}, {}, asks);
        return pieces.met;
    };
    std::vector<Met> met = search();
    REQUIRE(met.size() == 3);
    std::sort(met.begin(), met.end(), [](const Met& a, const Met& b) { return a.material < b.material; });
    CHECK(!met[0]);
    CHECK(met[1].who.body == wall && met[1].who.user == 12 && met[1].who.layer == THING && !met[1].zone);
    CHECK_EQ(met[1].part, 1u);
    CHECK_EQ(met[1].material, 3u);
    CHECK_EQ(met[2].part, 0u);
    CHECK_EQ(met[2].material, 8u);
    CHECK(world.WhoIs(JPH::BodyID(zone.value)).zone);
    CHECK_EQ(world.WhoIs(JPH::BodyID(zone.value)).who.user, 5u);
    CHECK(!world.WhoIs(foreign));
    CHECK(!world.WhoIs(JPH::BodyID()));
    {
        const JPH::BodyLockRead lock(physics.GetBodyLockInterface(), foreign);
        const Vec front = world.FrontOf(lock.GetBody(), JPH::SubShapeID());
        CHECK(front.x == 0 && front.y == 0 && front.z == 0);
    }

    // From several threads at once.
    std::atomic<int> wrong{0};
    std::vector<std::thread> threads;
    for (int i = 0; i < 4; ++i)
        threads.emplace_back(
            [&]
            {
                for (int k = 0; k < 500; ++k)
                    wrong += world.WhoIs(JPH::BodyID(wall.value)).who.user != 12 ||
                             !world.WhoIs(JPH::BodyID(zone.value)).zone ||
                             !(world.Ray({0, 0, 0}, {500, 0, 0}).who.body == wall);
            });
    for (std::thread& thread : threads)
        thread.join();
    CHECK_EQ(wrong.load(), 0);
    physics.GetBodyInterface().RemoveBody(foreign);
    physics.GetBodyInterface().DestroyBody(foreign);
}

TEST_CASE("who searches the world himself may ask for the front of a triangle, and both its sides say the same")
{
    // Three level triangles in a row, in a piece and a body that are both turned: fronts of up, down and none.
    Piece mesh;
    mesh.kind = Piece::Kind::Mesh;
    for (int i = 0; i < 3; ++i)
    {
        const float x = 100 * static_cast<float>(i);
        for (const Vec at : {Vec{x, -30, 0}, Vec{x + 60, -30, 0}, Vec{x + 30, 30, 0}})
        {
            mesh.corners.push_back(static_cast<std::uint32_t>(mesh.points.size()));
            mesh.points.push_back(at);
        }
    }
    mesh.fronts = {{0, 0, 5}, {0, 0, -1}, {}};
    mesh.place.turn = About({1, 0, 0}, 180);
    Piece ball;
    ball.kind = Piece::Kind::Sphere;
    ball.radius = 10;
    ball.place.at = {330, 0, 0};
    for (const bool known : {true, false})
    {
        World world;
        Body body;
        if (!known)
            mesh.fronts.clear();
        body.shape = Shape::Make({mesh, ball}, Shape::For::Still);
        body.place.turn = About({0, 1, 0}, 90); // Along x becomes down, and up becomes along x.
        REQUIRE(static_cast<bool>(world.Add(body)));
        const float unit = 1.0f / 70, signs[] = {-1, 1, 0, 0};
        for (int i = 0; i < 4; ++i)
            for (const float side : {-1.0f, 1.0f})
            {
                const JPH::RRayCast ray(JPH::Vec3(50 * side, 0, -30 - 100 * static_cast<float>(i)) * unit,
                                        JPH::Vec3(-100 * side, 0, 0) * unit);
                JPH::RayCastSettings settings;
                settings.SetBackFaceMode(JPH::EBackFaceMode::CollideWithBackFaces);
                JPH::AllHitCollisionCollector<JPH::CastRayCollector> hits;
                world.Physics().GetNarrowPhaseQuery().CastRay(ray, settings, hits);
                CHECK_EQ(hits.mHits.size(), size_t{2}); // Into the ball, and out of it.
                for (const JPH::RayCastResult& hit : hits.mHits)
                {
                    const JPH::BodyLockRead lock(world.Physics().GetBodyLockInterface(), hit.mBodyID);
                    const Vec front = world.FrontOf(lock.GetBody(), hit.mSubShapeID2);
                    CHECK(std::abs(front.x - (known ? signs[i] : 0)) < 0.001f);
                    CHECK(std::abs(front.y) < 0.001f && std::abs(front.z) < 0.001f);
                }
            }
    }
}
