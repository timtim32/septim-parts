// The parts that are built on Jolt in one world: somebody of `walking` goes among the things of `bodies`.
#include "Check.h"
#include "septim/bodies/World.h"
#include "septim/walking/Person.h"

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <functional>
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

    // He walks off it, down to the floor. In doing so he may kick it away, as in the game.
    for (int i = 0; i < 120; ++i)
        place.Step({0, 109, 0});
    CHECK(!place.StandsOn(chest));
    CHECK(std::abs(place.person.Now().place.z - ON) < 0.2f);
    CHECK(place.person.Now().place.y > 200);
    CHECK(place.world.Read(chest).place.at.z > 9);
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

namespace
{
using Triangle = std::array<walking::Vec, 3>;

void Flat(std::vector<Triangle>& all, walking::Vec a, walking::Vec b, walking::Vec c, walking::Vec d)
{
    all.push_back({a, b, c});
    all.push_back({a, c, d});
}

// The same triangles as Jolt has them by itself, each once, or in a world of `bodies`, where each is there twice. He goes
// among them as asked, and every place that he was in comes back.
std::vector<walking::Vec> Walk(const std::vector<Triangle>& triangles, bool twice, walking::Vec from, int frames,
                               const std::function<walking::Ask(int)>& asks)
{
    bodies::World world;
    bodies::Piece mesh;
    mesh.kind = bodies::Piece::Kind::Mesh;
    JPH::TriangleList list;
    for (const Triangle& triangle : triangles)
    {
        JPH::Vec3 corners[3];
        for (std::size_t i = 0; i < 3; ++i)
        {
            const walking::Vec& at = triangle[i];
            mesh.corners.push_back(static_cast<std::uint32_t>(mesh.points.size()));
            mesh.points.push_back({at.x, at.y, at.z});
            corners[i] = JPH::Vec3(at.x, at.y, at.z) / 70;
        }
        list.push_back(JPH::Triangle(corners[0], corners[1], corners[2]));
    }
    if (twice)
    {
        bodies::Body body;
        body.shape = bodies::Shape::Make({mesh}, bodies::Shape::For::Still);
        CHECK(static_cast<bool>(world.Add(body)));
    }
    else
        world.Physics().GetBodyInterface().CreateAndAddBody(
            JPH::BodyCreationSettings(JPH::MeshShapeSettings(list).Create().Get(), JPH::RVec3::sZero(),
                                      JPH::Quat::sIdentity(), JPH::EMotionType::Static, 0),
            JPH::EActivation::DontActivate);
    walking::World around;
    around.query = &world.Physics().GetNarrowPhaseQuery();
    around.bodies = &world.Physics().GetBodyLockInterface();
    walking::Person person;
    person.SetDown(from);
    std::vector<walking::Vec> way;
    for (int i = 0; i < frames; ++i)
        way.push_back(person.Step(around, asks(i), FRAME).place);
    return way;
}

float Apart(const std::vector<walking::Vec>& one, const std::vector<walking::Vec>& other)
{
    float most = 0;
    for (std::size_t i = 0; i < one.size(); ++i)
        most = std::max({most, std::abs(one[i].x - other[i].x), std::abs(one[i].y - other[i].y),
                         std::abs(one[i].z - other[i].z)});
    return most;
}

std::vector<Triangle> Ground()
{
    std::vector<Triangle> all;
    for (float x = -400; x < 400; x += 100)
        for (float y = -400; y < 400; y += 100)
            Flat(all, {x, y, 0}, {x + 100, y, 0}, {x + 100, y + 100, 0}, {x, y + 100, 0});
    return all;
}
} // namespace

namespace
{
// A beam along x with these corners in y and z, one after the other.
void Beam(std::vector<Triangle>& all, const std::vector<std::array<float, 2>>& corners)
{
    for (std::size_t i = 0; i < corners.size(); ++i)
    {
        const std::array<float, 2>&a = corners[i], &b = corners[(i + 1) % corners.size()];
        Flat(all, {-350, a[0], a[1]}, {350, a[0], a[1]}, {350, b[0], b[1]}, {-350, b[0], b[1]});
    }
}

walking::Ask Goes(walking::Vec speed, float jump = 0)
{
    walking::Ask ask;
    ask.speed = speed;
    ask.jump = jump;
    return ask;
}
} // namespace

// In a world of `bodies` one of the two sides sees every edge as hollow, and that says nothing about him.
TEST_CASE("under the edge of an upright band he jumps as high as anywhere, in both kinds of world")
{
    std::vector<Triangle> place = Ground();
    Beam(place, {{50, 60}, {52, 160}, {200, 160}, {200, 30}, {80, 30}});
    std::vector<walking::Vec> ways[2];
    for (const bool twice : {false, true})
    {
        ways[twice] = Walk(place, twice, {-100, -100, ON}, 150,
                           [](int i) { return Goes({i < 60 ? 100.0f : 0, i < 60 ? 330.0f : 0, 0}, i == 70 ? 70.0f : 0); });
        float highest = 0;
        for (const walking::Vec& at : ways[twice])
            highest = std::max(highest, at.z - ways[twice][69].z);
        std::printf("rises %.1f from %.1f %.1f\n", highest, ways[twice][69].x, ways[twice][69].y);
        CHECK(highest > 66 && highest < 71);
    }
    std::printf("apart %.2f\n", Apart(ways[0], ways[1]));
    CHECK(Apart(ways[0], ways[1]) < 0.5f);
}

TEST_CASE("along the edge of a level face he slides, in both kinds of world")
{
    std::vector<Triangle> place = Ground();
    Beam(place, {{50, 60}, {51, 68}, {200, 68}, {200, 60}});
    std::vector<walking::Vec> ways[2];
    for (const bool twice : {false, true})
    {
        ways[twice] = Walk(place, twice, {-200, -50, ON}, 120, [](int) { return Goes({150, 150, 0}); });
        std::printf("ends %.1f %.1f %.1f\n", ways[twice].back().x, ways[twice].back().y, ways[twice].back().z);
        CHECK(ways[twice].back().x > 80);
    }
    std::printf("apart %.2f\n", Apart(ways[0], ways[1]));
    CHECK(Apart(ways[0], ways[1]) < 0.5f);
}
