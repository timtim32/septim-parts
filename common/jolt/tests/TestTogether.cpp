// The parts that are built on Jolt in one world: somebody of `walking` goes among the things of `bodies`.
#include "Check.h"
#include "septim/bodies/World.h"
#include "septim/walking/Person.h"

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace
{
namespace bodies = septim::bodies;
namespace walking = septim::walking;

constexpr float FRAME = 1.0f / 60;
constexpr float TALL = 130, WIDE = 20; // As others meet him.

// Everything stops him but himself, and zones.
class Stops final : public JPH::BodyFilter
{
public:
    JPH::BodyID himself;
    bool ShouldCollide(const JPH::BodyID& body) const override { return body != himself; }
    bool ShouldCollideLocked(const JPH::Body& body) const override { return !body.IsSensor(); }
};

bodies::Piece Box(bodies::Vec half)
{
    bodies::Piece box;
    box.half = half;
    return box;
}

// A floor at 0 and somebody on it.
struct Place
{
    explicit Place(walking::Vec from)
    {
        bodies::Body floor;
        floor.shape = bodies::Shape::Make({Box({2000, 2000, 50})}, bodies::Shape::For::Still);
        floor.place.at.z = -50;
        CHECK(static_cast<bool>(world.Add(floor)));

        person.SetDown(from);
        bodies::Piece round;
        round.kind = bodies::Piece::Kind::Cylinder;
        round.ends[0] = {0, 0, 0};
        round.ends[1] = {0, 0, TALL};
        round.radius = WIDE;
        bodies::Body form;
        form.shape = bodies::Shape::Make({round}, bodies::Shape::For::Still);
        form.motion = bodies::Motion::Driven;
        form.place.at = Feet();
        body = world.Add(form);
        CHECK(static_cast<bool>(body));

        stops.himself = JPH::BodyID(body.value);
        around.query = &world.Physics().GetNarrowPhaseQuery();
        around.bodies = &world.Physics().GetBodyLockInterface();
        around.filter = &stops;
    }

    bodies::BodyId Add(const bodies::Piece& piece, bodies::Vec at, float weight, bool zone = false)
    {
        bodies::Body thing;
        thing.shape = bodies::Shape::Make({piece}, bodies::Shape::For::Loose);
        thing.place.at = at;
        thing.weight = weight;
        thing.zone = zone;
        const bodies::BodyId id = world.Add(thing);
        CHECK(static_cast<bool>(id));
        return id;
    }

    // First he goes, then the world goes with him.
    void Step(walking::Vec speed)
    {
        walking::Ask ask;
        ask.speed = speed;
        person.Step(around, ask, FRAME);
        CHECK(world.Drive(body, {Feet(), {}}));
        CHECK(world.Step());
        for (const bodies::Touch& touch : world.Touches())
            if (touch.one.who.body == body || touch.other.who.body == body)
                his.push_back(touch);
    }

    bodies::Vec Feet() const
    {
        const walking::Vec& at = person.Now().place;
        return {at.x, at.y, at.z + person.Rules().shape.sink};
    }
    bool StandsOn(bodies::BodyId thing) const
    {
        return person.Now().standsOn.GetIndexAndSequenceNumber() == thing.value;
    }

    bodies::World world;
    walking::Person person;
    walking::World around;
    Stops stops;
    bodies::BodyId body;
    std::vector<bodies::Touch> his; // What he touched, and left.
};

const float ON = -walking::Shape().sink;
} // namespace

TEST_CASE("who walks pushes loose things ahead, and goes on")
{
    for (const float speed : {109.0f, 330.0f})
    {
        Place place({0, 0, ON});
        const bodies::BodyId book = place.Add(Box({8, 10, 3}), {0, 80, 3}, 1.3f);
        const bodies::BodyId far = place.Add(Box({8, 10, 3}), {300, 80, 3}, 1.3f);
        float fastest = 0;
        for (int i = 0; i < 120; ++i)
        {
            place.Step({0, speed, 0});
            fastest = std::max(fastest, place.world.Read(book).speed.y);
        }
        CHECK(fastest > speed * 0.8f && fastest < speed * 3);
        CHECK(place.world.Read(book).place.at.y > 120);
        CHECK(place.world.Read(far).place.at.y == 80);
        CHECK(place.person.Now().place.y > speed * 2 - 0.13f * speed);
        CHECK(place.person.Now().place.z < 21);
        REQUIRE(!place.his.empty());
        const bodies::Touch& first = place.his.front();
        CHECK(first.begins && !first.zone && (first.one.who.body == book || first.other.who.body == book));
    }
}

TEST_CASE("somebody stands on a loose thing, and it stays under him")
{
    Place place({0, 0, 20 + ON});
    const bodies::BodyId chest = place.Add(Box({40, 40, 10}), {0, 0, 10}, 50);
    CHECK(place.world.Wake(chest));
    for (int i = 0; i < 180; ++i)
    {
        place.Step({});
        CHECK(place.StandsOn(chest));
        CHECK(std::abs(place.person.Now().place.z - 20 - ON) < 0.2f);
    }
    const bodies::State state = place.world.Read(chest);
    CHECK(!state.awake);
    CHECK(std::hypot(state.place.at.x, state.place.at.y) < 0.5f && std::abs(state.place.at.z - 10) < 0.1f);

    // He walks off it, and it stays about where it was.
    for (int i = 0; i < 120; ++i)
        place.Step({0, 109, 0});
    CHECK(!place.StandsOn(chest));
    CHECK(std::abs(place.person.Now().place.z - ON) < 0.2f);
    CHECK(place.person.Now().place.y > 200);
    const bodies::Vec left = place.world.Read(chest).place.at;
    CHECK(std::hypot(left.x, left.y) < 40);
}

TEST_CASE("a zone sees somebody come and go once, and does not stop him")
{
    Place place({0, 0, ON});
    const bodies::BodyId zone = place.Add(Box({50, 30, 50}), {0, 150, 50}, 0, true);
    float came = -1, went = -1;
    for (int i = 0; i < 180; ++i)
    {
        place.Step({0, 109, 0});
        CHECK(std::abs(place.person.Now().place.y - 109 * FRAME * static_cast<float>(i + 1)) < 0.1f);
        for (const bodies::Touch& touch : place.world.Touches())
            if (touch.zone)
                (touch.begins ? came : went) = place.person.Now().place.y;
    }
    CHECK_EQ(place.his.size(), size_t{2});
    // The zone goes from 120 to 180, and he is 20 to each side.
    CHECK(std::abs(came - 100) < 6);
    CHECK(std::abs(went - 200) < 8);
    CHECK(static_cast<bool>(zone));
}
