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

// The same triangles as Jolt has them by itself, each once, or in a world of `bodies`, where each is there twice. He
// goes among them as asked, and every place that he was in comes back.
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
        most = std::max(
            {most, std::abs(one[i].x - other[i].x), std::abs(one[i].y - other[i].y), std::abs(one[i].z - other[i].z)});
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

// Something along x that hangs over the ground, 200 deep at its back, with a front edge that is a little crooked, as in
// the game. From that edge its front goes up by `high` while it leans back by `leans`.
struct Hangs
{
    std::vector<walking::Vec> edge;
    float high = 0, leans = 0;
    float back = 0;     // How high its underside ends at the back.
    walking::Vec speed; // Of who goes there.
};

std::vector<Triangle> Over(const Hangs& it)
{
    std::vector<Triangle> all = Ground();
    const float top = it.back + it.high;
    for (std::size_t i = 0; i + 1 < it.edge.size(); ++i)
    {
        const walking::Vec a = it.edge[i], b = it.edge[i + 1];
        const walking::Vec c{b.x, b.y + it.leans, top}, d{a.x, a.y + it.leans, top};
        Flat(all, a, b, c, d);
        Flat(all, d, c, {b.x, 200, top}, {a.x, 200, top});
        Flat(all, {a.x, 200, top}, {b.x, 200, top}, {b.x, 200, it.back}, {a.x, 200, it.back});
        Flat(all, {a.x, 200, it.back}, {b.x, 200, it.back}, b, a);
    }
    return all;
}

walking::Ask Goes(walking::Vec speed, float jump = 0)
{
    walking::Ask ask;
    ask.speed = speed;
    ask.jump = jump;
    return ask;
}
} // namespace

// In a world of `bodies` Jolt sees every edge from one of its two sides as hollow, and then gives the direction of the
// face behind it. The shapes are found by trying many: in each of them that ended the jump or held him.
TEST_CASE("under the edge of an upright band he jumps as high as anywhere, in both kinds of world")
{
    const Hangs bands[] = {
        {{{-350, 50, 66}, {-147, 48, 67}, {4, 50, 68}, {119, 50, 67}, {350, 48, 65}}, 54, 4, 66, {-100, 250, 0}},
        {{{-350, 52, 88}, {-112, 52, 89}, {9, 50, 86}, {131, 52, 87}, {350, 48, 85}}, 67, 2, 89, {100, 250, 0}}};
    for (const Hangs& band : bands)
    {
        std::vector<walking::Vec> ways[2];
        for (const bool twice : {false, true})
        {
            std::vector<walking::Vec>& way = ways[twice];
            way = Walk(Over(band), twice, {band.speed.x > 0 ? -150.0f : 150.0f, -60, ON}, 130,
                       [&](int i) { return Goes(band.speed, i == 50 ? 70.0f : 0); });
            float highest = 0;
            for (const walking::Vec& at : way)
                highest = std::max(highest, at.z - way[49].z);
            CHECK(highest > 67 && highest < 68);
            CHECK(way[49].y > 20 && way.back().y < 35);
        }
        CHECK(Apart(ways[0], ways[1]) < 2);
    }
}

TEST_CASE("along the edge of a level face he slides, in both kinds of world")
{
    const Hangs slabs[] = {
        {{{-350, 50, 63}, {-131, 52, 64}, {-4, 48, 66}, {138, 48, 65}, {350, 48, 64}}, 8, 1, 64, {-200, 300, 0}},
        {{{-350, 50, 77}, {-127, 48, 75}, {-26, 48, 76}, {123, 52, 76}, {350, 48, 76}}, 4, 1, 77, {200, 300, 0}}};
    for (const Hangs& slab : slabs)
    {
        std::vector<walking::Vec> ways[2];
        for (const bool twice : {false, true})
        {
            ways[twice] = Walk(Over(slab), twice, {slab.speed.x > 0 ? -150.0f : 150.0f, -60, ON}, 130,
                               [&](int) { return Goes(slab.speed); });
            CHECK(std::abs(ways[twice].back().x) > 250);
            CHECK(ways[twice].back().y > 20 && ways[twice].back().y < 35);
        }
        CHECK(Apart(ways[0], ways[1]) < 2);
    }
}

TEST_CASE("a flat floor of triangles has no edges, and from the back a face stops him too, in both kinds of world")
{
    for (const bool twice : {false, true})
        for (const float turn : {0.0f, 0.3f, 0.7853982f, 1.1f, 2.5f})
        {
            const walking::Vec speed{330 * std::sin(turn), 330 * std::cos(turn), 0};
            const std::vector<walking::Vec> way =
                Walk(Ground(), twice, {-speed.x / 2, -speed.y / 2, ON}, 60, [&](int) { return Goes(speed); });
            for (const walking::Vec& at : way)
                CHECK(std::abs(at.z - ON) < 0.01f);
            CHECK(std::hypot(way.back().x - speed.x / 2, way.back().y - speed.y / 2) < 0.1f);
        }
    for (const bool twice : {false, true})
        for (const bool turned : {false, true})
        {
            std::vector<Triangle> place = Ground();
            const std::size_t floor = place.size();
            for (float x = -400; x < 400; x += 100)
                Flat(place, {x, 100, 0}, {x + 100, 100, 0}, {x + 100, 100, 200}, {x, 100, 200});
            for (std::size_t i = floor; turned && i < place.size(); ++i)
                std::swap(place[i][1], place[i][2]);
            const std::vector<walking::Vec> way = Walk(place, twice, {-100, 0, ON}, 90,
                                                       [](int) {
                                                           return Goes({100, 300, 0});
                                                       });
            CHECK(way.back().y > 74 && way.back().y < 77);
            CHECK(std::abs(way.back().x - 50) < 1);
            CHECK(std::abs(way.back().z - ON) < 0.01f);
        }
}

namespace
{
// What is a front in a place of `bodies`, for the walking part.
class FrontsOf final : public walking::Fronts
{
public:
    explicit FrontsOf(const bodies::World& its) : world(its) {}
    walking::Vec FrontOf(const JPH::Body& body, const JPH::SubShapeID& triangle) const override
    {
        const bodies::Vec front = world.FrontOf(body, triangle);
        return {front.x, front.y, front.z};
    }

private:
    const bodies::World& world;
};

// What is told of the fronts of the triangles: nothing at all, that both sides are one, the side that the order of the
// corners gives, or just up, as for the ground.
enum class Told
{
    Nothing,
    Both,
    Side,
    Up,
};

struct Skin
{
    std::vector<Triangle> triangles;
    Told told = Told::Side;
};

// A world of `bodies` in which each skin is a body, and the way of who is set down there and asks nothing.
struct Skins
{
    explicit Skins(const std::vector<Skin>& skins) : fronts(world)
    {
        for (const Skin& skin : skins)
        {
            bodies::Piece mesh;
            mesh.kind = bodies::Piece::Kind::Mesh;
            for (const Triangle& t : skin.triangles)
            {
                for (const walking::Vec& at : t)
                {
                    mesh.corners.push_back(static_cast<std::uint32_t>(mesh.points.size()));
                    mesh.points.push_back({at.x, at.y, at.z});
                }
                const walking::Vec a{t[1].x - t[0].x, t[1].y - t[0].y, t[1].z - t[0].z};
                const walking::Vec b{t[2].x - t[0].x, t[2].y - t[0].y, t[2].z - t[0].z};
                if (skin.told == Told::Side)
                    mesh.fronts.push_back({a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x});
                else if (skin.told != Told::Nothing)
                    mesh.fronts.push_back({0, 0, skin.told == Told::Up ? 1.0f : 0.0f});
            }
            bodies::Body body;
            body.shape = bodies::Shape::Make({mesh}, bodies::Shape::For::Still);
            CHECK(static_cast<bool>(world.Add(body)));
        }
        around.query = &world.Physics().GetNarrowPhaseQuery();
        around.bodies = &world.Physics().GetBodyLockInterface();
        around.fronts = &fronts;
    }
    walking::Vec After(walking::Person& person, float seconds, walking::Vec speed = {}) const
    {
        for (float time = 0; time < seconds; time += FRAME)
            person.Step(around, Goes(speed), FRAME);
        return person.Now().place;
    }

    bodies::World world;
    FrontsOf fronts;
    walking::World around;
};

// A bare skin, open below, with its front outside.
std::vector<Triangle> Rock(float radius, float height)
{
    const float out[] = {0.9f * radius, radius, 0.6f * radius}, up[] = {0, height / 2, height};
    const auto corner = [&](int ring, int i)
    {
        const float turn = (static_cast<float>(i) + 0.3f * static_cast<float>(ring)) * 0.7853982f;
        return walking::Vec{out[ring] * std::cos(turn), out[ring] * std::sin(turn), up[ring]};
    };
    std::vector<Triangle> all;
    for (int i = 0; i < 8; ++i)
    {
        for (int ring = 0; ring < 2; ++ring)
            Flat(all, corner(ring, i), corner(ring, i + 1), corner(ring + 1, i + 1), corner(ring + 1, i));
        if (i > 0 && i < 7)
            all.push_back({corner(2, 0), corner(2, i), corner(2, i + 1)});
    }
    return all;
}

// The skin of a room, with its front within: 400 long and wide and 180 high, with its floor at 0.
std::vector<Triangle> Room()
{
    const float s = 200, h = 180;
    std::vector<Triangle> all;
    Flat(all, {-s, -s, 0}, {s, -s, 0}, {s, s, 0}, {-s, s, 0});
    Flat(all, {-s, -s, h}, {-s, s, h}, {s, s, h}, {s, -s, h});
    Flat(all, {-s, -s, 0}, {-s, s, 0}, {-s, s, h}, {-s, -s, h});
    Flat(all, {s, s, 0}, {s, -s, 0}, {s, -s, h}, {s, s, h});
    Flat(all, {-s, s, 0}, {s, s, 0}, {s, s, h}, {-s, s, h});
    Flat(all, {s, -s, 0}, {-s, -s, 0}, {-s, -s, h}, {s, -s, h});
    return all;
}
} // namespace

TEST_CASE("in a world of bodies he is let out of a rock that is a skin, when the fronts are told")
{
    for (const walking::Vec size : {walking::Vec{60, 0, 90}, walking::Vec{90, 0, 200}, walking::Vec{200, 0, 300}})
    {
        const Skins place({{Ground(), Told::Up}, {Rock(size.x, size.z), Told::Side}});
        for (const float in : {-10.0f, 0.0f, 15.0f, 30.0f, 0.5f * size.x, 0.9f * size.x})
            for (int side = 0; side < 5; ++side)
            {
                const float turn = static_cast<float>(side) * 1.3f, x = std::sin(turn), y = std::cos(turn);
                walking::Person person;
                person.SetDown({x * (size.x - in), y * (size.x - in), side == 4 ? 30 : ON});
                const walking::Vec now = place.After(person, 1);
                CHECK(std::hypot(now.x, now.y) > 0.85f * size.x || now.z > size.z - 20);
                CHECK(person.HasRoom(place.around, now));
                const walking::Vec then = place.After(person, 2.5f, {330 * x, 330 * y, 0});
                CHECK(std::hypot(then.x, then.y) > size.x + 60);
            }
    }
}

TEST_CASE("in a world of bodies he comes back from behind the skin of a room and from under the ground")
{
    const Skins room({{Room(), Told::Side}});
    for (const walking::Vec from : {walking::Vec{205, 0, ON}, walking::Vec{210, 50, 10}, walking::Vec{0, -215, ON},
                                    walking::Vec{0, 0, -90}, walking::Vec{100, 20, 110}})
    {
        walking::Person person;
        person.SetDown(from);
        const walking::Vec now = room.After(person, 1);
        CHECK(std::abs(now.x) < 177 && std::abs(now.y) < 177 && std::abs(now.z - ON) < 0.1f);
        CHECK(std::hypot(now.x - from.x, now.y - from.y) < 45);
    }
    // Hills of which only is told that their front is up. Under them nearly every line is steeper than their slopes.
    std::vector<Triangle> hills;
    const auto at = [](int x, int y)
    {
        const float a = 100 * static_cast<float>(x), b = 100 * static_cast<float>(y);
        return walking::Vec{a, b, 60 * std::sin(a / 170) * std::cos(b / 210)};
    };
    for (int x = -8; x < 8; ++x)
        for (int y = -8; y < 8; ++y)
            Flat(hills, at(x, y), at(x + 1, y), at(x + 1, y + 1), at(x, y + 1));
    const Skins land({{hills, Told::Up}});
    for (int x = -3; x <= 3; ++x)
        for (int y = -3; y <= 3; ++y)
        {
            const walking::Vec ground = at(x, y);
            walking::Person person;
            person.SetDown({ground.x, ground.y, ground.z - 110});
            const walking::Vec now = land.After(person, 1);
            CHECK(std::hypot(now.x - ground.x, now.y - ground.y) < 60);
            CHECK(now.z > ground.z - 45);
        }
}

TEST_CASE("who stands in an open room stays there, whatever is told of the fronts")
{
    const std::vector<Triangle> rock = Rock(50, 80);
    for (const Told told : {Told::Nothing, Told::Both, Told::Side})
        for (const bool full : {false, true})
        {
            std::vector<Skin> skins{{Room(), told}};
            if (full)
                skins.push_back({rock, told});
            const Skins place(skins);
            for (float x = -170; x <= 170; x += 34)
                for (float y = -170; y <= 170; y += 34)
                {
                    walking::Person person;
                    if (full && std::hypot(x, y) < 80)
                        continue;
                    person.SetDown({x, y, ON});
                    const walking::Vec now = place.After(person, 0.5f);
                    CHECK(now.x == x && now.y == y && std::abs(now.z - ON) < 0.1f);
                }
        }
}
