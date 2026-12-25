// Animals of their own size in narrow ways: every place is made up here.
#include "Animals.h"
#include "Check.h"
#include "Scene.h"
#include "septim/jolt/Start.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <sstream>
#include <string>
#include <vector>

using namespace septim::walking;
using scene::Animal;
using scene::ANIMALS;

namespace
{
constexpr float ON = -2.8f, PI = 3.14159265f;
const int RATES[] = {30, 60, 144, 0}; // 0 stands for uneven frames.

// A block that is turned about z, clockwise from above as a heading.
std::string Block(Vec middle, Vec half, float turn = 0)
{
    char text[200];
    std::snprintf(text, sizeof text, "box 1 %f %f %f %f %f %f 0 0 %f %f\n", middle.x, middle.y, middle.z, half.x,
                  half.y, half.z, std::sin(-turn / 2), std::cos(turn / 2));
    return text;
}
std::string Floor() { return "body floor still\n" + Block({0, 0, -50}, {4000, 4000, 50}); }

Vec Plus(Vec a, Vec b, float times = 1) { return {a.x + b.x * times, a.y + b.y * times, 0}; }
float Far(Vec a, Vec b) { return std::hypot(a.x - b.x, a.y - b.y); }
bool Near(float a, float b, float within) { return std::fabs(a - b) <= within; }
float HeadingTo(Vec from, Vec to) { return std::atan2(to.x - from.x, to.y - from.y); }

// Walls on both sides of a line of points, and so far behind its ends.
std::string Way(const std::vector<Vec>& points, float wide, float behind)
{
    constexpr float THICK = 2, HIGH = 200;
    std::string all;
    const float half = wide / 2;
    const auto wall = [&](Vec from, Vec to, Vec out)
    {
        const Vec middle = Plus(Plus(from, Plus(to, from, -1), 0.5f), out, THICK);
        all += Block({middle.x, middle.y, HIGH}, {THICK, Far(from, to) / 2, HIGH}, HeadingTo(from, to));
    };
    for (std::size_t i = 0; i + 1 < points.size(); ++i)
    {
        const float to = HeadingTo(points[i], points[i + 1]);
        const Vec along{std::sin(to), std::cos(to), 0}, right{std::cos(to), -std::sin(to), 0};
        // How much longer the right side is at a point where the way bends to the left.
        const auto longer = [&](std::size_t at)
        {
            if (at == 0 || at + 1 == points.size())
                return behind;
            const float bend =
                std::remainder(HeadingTo(points[at], points[at + 1]) - HeadingTo(points[at - 1], points[at]), 2 * PI);
            return -half * std::tan(bend / 2);
        };
        for (const float side : {1.0f, -1.0f})
        {
            const float a = side * longer(i), b = side * longer(i + 1);
            // On the outside the walls overlap. On the inside of a sharp bend they end before they stick out of each
            // other.
            const auto corner = [&](std::size_t at)
            {
                return side * longer(at) > 0 ? 2 * THICK * std::fabs(longer(at)) / half
                                             : -2 * THICK * std::fabs(longer(at)) / half;
            };
            const bool first = i == 0, last = i + 2 == points.size();
            const Vec out = Plus({}, right, side);
            wall(Plus(Plus(points[i], along, first ? -behind : -a - corner(i)), out, half),
                 Plus(Plus(points[i + 1], along, last ? behind : b + corner(i + 1)), out, half), out);
        }
        if (i == 0)
            wall(Plus(Plus(points[i], along, -behind), right, -half - THICK),
                 Plus(Plus(points[i], along, -behind), right, half + THICK), Plus({}, along, -1));
        if (i + 2 == points.size())
            wall(Plus(Plus(points[i + 1], along, behind), right, -half - THICK),
                 Plus(Plus(points[i + 1], along, behind), right, half + THICK), along);
    }
    return all;
}

enum class Steers
{
    Itself, // It turns evenly, whatever comes of that, and goes where it looks.
    Really, // The same, but on from how it really stands.
    Rides,  // It wants all of the turn at once, and goes meanwhile.
};

struct Trip
{
    bool there = false;
    float time = 0, lifted = 0;
    float leap = 0; // How much faster it went than asked, a second.
    Vec last;
    float heading = 0;
    std::size_t at = 0;
};

// From point to point, as an animal does that knows its way.
Trip Goes(const std::string& walls, const std::vector<Vec>& points, const Animal& animal, Steers steers, int rate,
          float limit, float near)
{
    septim::jolt::Start();
    scene::Scene place;
    std::istringstream text(Floor() + walls);
    CHECK(place.Read(text, "made up").empty());
    Person person(scene::Of(animal));
    float heading = HeadingTo(points[0], points[1]);
    person.SetDown({points[0].x, points[0].y, ON}, false, heading);
    std::mt19937 random(3);
    std::uniform_real_distribution<float> uneven(1.0f / 240, 0.1f);
    constexpr float SPEED = 200, TURN = 4;
    Trip trip;
    trip.at = 1;
    // Its middle never comes nearer to a wall than its breadth.
    Settings narrow;
    narrow.shape = Shape::Of(animal.breadth - 1);
    Person middle(narrow);
    while (trip.time < limit)
    {
        const float frame = rate ? 1.0f / static_cast<float>(rate) : uneven(random);
        const Vec now = person.Now().place;
        if (Far(now, points[trip.at]) < near && ++trip.at == points.size())
        {
            trip.there = true;
            break;
        }
        const float to = HeadingTo(now, points[trip.at]);
        if (steers == Steers::Really)
            heading = person.Now().heading;
        const float left = std::remainder(to - heading, 2 * PI);
        heading = steers == Steers::Rides ? to : heading + std::clamp(left, -TURN * frame, TURN * frame);
        Ask ask;
        ask.heading = heading;
        const float speed = std::min(SPEED, Far(now, points[trip.at]) / frame);
        if (steers == Steers::Rides || std::fabs(left) < 0.15f)
            ask.speed = {speed * std::sin(to), speed * std::cos(to), 0};
        const Outcome& came = person.Step(place.World(), ask, frame);
        trip.time += frame;
        trip.leap = std::max(trip.leap, Far(came.place, now) / frame - SPEED);
        CHECK(middle.HasRoom(place.World(), came.place));
        trip.lifted = std::max(trip.lifted, std::fabs(came.place.z - ON));
    }
    trip.last = person.Now().place;
    trip.heading = person.Now().heading;
    return trip;
}

float LengthOf(const std::vector<Vec>& points)
{
    float all = 0;
    for (std::size_t i = 1; i < points.size(); ++i)
        all += Far(points[i - 1], points[i]);
    return all;
}

std::vector<Vec> AndBack(std::vector<Vec> points)
{
    for (std::size_t i = points.size() - 1; i-- > 0;)
        points.push_back(points[i]);
    return points;
}
} // namespace

TEST_CASE("Every animal comes round every bend of a way that is wide enough, turns round at its end and comes back")
{
    // All of them take half a minute, and many times that with a sanitizer. With 1 here it walks them all.
    constexpr int EVERY = 7;
    int trips = 0, missed = 0, tooSoon = 0, next = 0;
    float slowest = 0, lifted = 0, leap = 0;
    for (const Animal& animal : ANIMALS)
        for (const float more : {4.0f, 20.0f, 60.0f})
            for (const float bend : {22.0f, 45.0f, 67.0f, 90.0f, 135.0f})
            {
                // Two bends, to the right and to the left.
                const float a = bend * PI / 180, wide = 2 * animal.breadth + more;
                const float side = std::max(300.0f, 3 * wide);
                const float behind = std::max(animal.breadth, animal.length / 2) + 6;
                const std::vector<Vec> line = {
                    {0, -side, 0},
                    {0, 0, 0},
                    {side * std::sin(a), side * std::cos(a), 0},
                    {side * std::sin(a), side * std::cos(a) + (bend > 90 ? -1.0f : 1.0f) * side, 0}};
                const std::vector<Vec> points = AndBack(line);
                // How near it wants to come to a point before it goes on to the next one. A stiff animal cannot come
                // nearer to a wall than half its length.
                const float stiff = std::max(2.0f, animal.length / 2 - wide / 2 + 6);
                for (const float near : {more < 20 ? 2.0f : stiff, std::max(20.0f, stiff)})
                    for (const Steers steers : {Steers::Itself, Steers::Really, Steers::Rides})
                        for (const int rate : RATES)
                        {
                            if (next++ % EVERY != 0)
                                continue;
                            const float fair = LengthOf(points) / 200;
                            const Trip trip =
                                Goes(Way(line, wide, behind), points, animal, steers, rate, 3 * fair + 10, near);
                            // Who takes the next point too soon has a wall before that. Then nobody comes there. Round
                            // a sharp bend he may slide back along the wall, or not: that is for the game to see.
                            if (near > 2 && !trip.there &&
                                (bend > 90 ||
                                 !Goes(Way(line, wide, behind), points, {"", animal.breadth, 0, animal.step}, steers,
                                       rate, 3 * fair + 10, near)
                                      .there))
                            {
                                ++tooSoon;
                                continue;
                            }
                            ++trips;
                            lifted = std::max(lifted, trip.lifted);
                            leap = std::max(leap, trip.leap);
                            slowest = std::max(slowest, trip.time - fair);
                            if (!trip.there && ++missed <= 30)
                                std::printf("  %s, %.0f wide, bend %.0f, near %.0f, steers %d, rate %d: stays at %.0f "
                                            "%.0f before point %zu, "
                                            "heading %.0f\n",
                                            animal.name, wide, bend, near, static_cast<int>(steers), rate, trip.last.x,
                                            trip.last.y, trip.at, trip.heading * 180 / PI);
                        }
            }
    std::printf("  %d trips, and %d on which it turned too soon\n", trips, tooSoon);
    std::printf("  %d did not get there; the slowest lost %.1f s, lifted %.2f at most, %.0f a second faster "
                "than asked\n",
                missed, slowest, lifted, leap);
    CHECK(missed == 0);
    CHECK(tooSoon < trips / 10);
    CHECK(slowest < 10);
    CHECK(lifted < 1);
    CHECK(leap < 280); // What pushes it aside does so slowly.
}

TEST_CASE("Every animal comes through a narrow door, goes to every corner of the room and comes out again")
{
    int trips = 0, missed = 0;
    float slowest = 0, leap = 0;
    for (const Animal& animal : ANIMALS)
        // Rooms in which it cannot stand across, just can, and has space.
        for (const float size : {0.75f, 1.05f, 2.0f})
        {
            const float door = 2 * animal.breadth + 4, whole = std::max(animal.length, 2 * animal.breadth) + 20;
            const float half = std::max(size * whole, door + 20) / 2, thick = 4, high = 200;
            const float side = (half - door / 2) / 2;
            const std::string room = Block({-half - thick, half, high}, {thick, half, high}) +
                                     Block({half + thick, half, high}, {thick, half, high}) +
                                     Block({0, 2 * half + thick, high}, {half, thick, high}) +
                                     Block({-door / 2 - side, -thick, high}, {side, thick, high}) +
                                     Block({door / 2 + side, -thick, high}, {side, thick, high});
            // As near to a corner as it gets when it stands slantwise in it.
            const float corner = half - animal.breadth - 4;
            const Vec middle{0, half, 0};
            const std::vector<Vec> points = {{0, -300, 0},
                                             {0, -animal.length / 2 - 20, 0},
                                             middle,
                                             {corner, half + corner, 0},
                                             {corner, half - corner, 0},
                                             {-corner, half - corner, 0},
                                             {-corner, half + corner, 0},
                                             middle,
                                             {0, -animal.length / 2 - 20, 0},
                                             {0, -300, 0}};
            const float near = std::max(10.0f, animal.length / 2 - animal.breadth);
            for (const Steers steers : {Steers::Itself, Steers::Really, Steers::Rides})
                for (const int rate : RATES)
                {
                    const float fair = LengthOf(points) / 200;
                    const Trip trip = Goes(room, points, animal, steers, rate, 3 * fair + 15, near);
                    ++trips;
                    slowest = std::max(slowest, trip.time - fair);
                    leap = std::max(leap, trip.leap);
                    if (!trip.there && ++missed <= 20)
                        std::printf(
                            "  %s, room %.0f, door %.0f, steers %d, rate %d: stays at %.0f %.0f before point %zu, "
                            "heading %.0f\n",
                            animal.name, 2 * half, door, static_cast<int>(steers), rate, trip.last.x, trip.last.y,
                            trip.at, trip.heading * 180 / PI);
                }
        }
    std::printf("  %d trips, %d did not get there; the slowest lost %.1f s, %.0f a second faster than asked\n", trips,
                missed, slowest, leap);
    CHECK(missed == 0);
    CHECK(leap < 280); // What pushes it aside does so slowly.
}

TEST_CASE("An animal keeps its nose out of a plain wall, also when it walks on against it")
{
    septim::jolt::Start();
    for (const Animal& animal : ANIMALS)
        for (const int rate : RATES)
            for (const float slant : {0.0f, 0.5f, 1.0f})
            {
                scene::Scene place;
                std::istringstream text(Floor() + Block({0, 410, 200}, {2000, 10, 200}));
                CHECK(place.Read(text, "made up").empty());
                Person person(scene::Of(animal));
                person.SetDown({0, 0, ON}, false, slant);
                std::mt19937 random(3);
                std::uniform_real_distribution<float> uneven(1.0f / 240, 0.1f);
                Ask ask;
                ask.heading = slant;
                ask.speed = {200 * std::sin(slant), 200 * std::cos(slant), 0};
                for (float time = 0; time < 7;)
                {
                    const float frame = rate ? 1.0f / static_cast<float>(rate) : uneven(random);
                    const Outcome& came = person.Step(place.World(), ask, frame);
                    time += frame;
                    const float half = std::max(animal.breadth, animal.length / 2);
                    const float nose = came.place.y + animal.breadth + (half - animal.breadth) * std::cos(came.heading);
                    CHECK(nose < 401);
                }
                const Outcome& now = person.Now();
                if (slant > 0)
                    CHECK(now.place.x > 200); // It goes along the wall.
                else
                    CHECK(Near(now.place.y, 400 - std::max(animal.breadth, animal.length / 2), 4));
            }
}

TEST_CASE("Who turns under a low ceiling and then stands too low walks on to where he has room")
{
    // A roof with its ridge along x, and a ceiling just over it. A horse stands with its feet on both sides of the
    // ridge. When it turns, all of them are on the ridge, and there is no room to lift it.
    septim::jolt::Start();
    const Animal& horse = *std::find_if(std::begin(ANIMALS), std::end(ANIMALS),
                                        [](const Animal& one) { return std::string(one.name) == "horse"; });
    const float slope = 0.26f, high = 200 * std::sin(slope);
    std::string roof;
    for (const float side : {-1.0f, 1.0f})
    {
        char text[200];
        std::snprintf(text, sizeof text, "box 1 0 %f %f 300 100 10 %f 0 0 %f\n",
                      side * (100 * std::cos(slope) - 10 * std::sin(slope)), high / 2 - 10 * std::cos(slope),
                      -side * std::sin(slope / 2), std::cos(slope / 2));
        roof += text;
    }
    const float ceiling = high + Shape().height - 6;
    for (const int rate : {30, 60, 144})
    {
        scene::Scene place;
        std::istringstream text(Floor() + roof + Block({0, 0, ceiling + 10}, {300, 150, 10}));
        CHECK(place.Read(text, "made up").empty());
        Person person(scene::Of(horse));
        person.SetDown({0, 0, high - 10});
        Ask ask;
        for (int i = 0; i < rate; ++i)
            person.Step(place.World(), ask, 1.0f / static_cast<float>(rate));
        CHECK(Near(person.Now().place.y, 0, 5));
        ask.heading = PI / 2;
        for (int i = 0; i < rate; ++i)
            person.Step(place.World(), ask, 1.0f / static_cast<float>(rate));
        CHECK(Near(person.Now().heading, PI / 2, 0.05f));
        ask.speed = {0, 100, 0};
        for (int i = 0; i < 5 * rate; ++i)
            person.Step(place.World(), ask, 1.0f / static_cast<float>(rate));
        CHECK(person.Now().place.y > 200);
    }
}

TEST_CASE("The size of an animal follows from what the game says of it")
{
    for (const Animal& animal : ANIMALS)
    {
        const Shape shape = Shape::Of(animal.breadth, animal.length);
        CHECK(Near(shape.radius, animal.breadth, 0.01f));
        CHECK(shape.tip >= 2);
        CHECK(shape.tip < shape.radius);
        CHECK(shape.feet <= shape.ahead);
        if (animal.length > 0)
            CHECK(Near(shape.ahead + shape.radius, animal.length / 2, 3));
        else
            CHECK(shape.ahead == 0);
    }
    // Shorter than it is broad: as somebody upright.
    CHECK(Shape::Of(30, 50).ahead == 0);
}
