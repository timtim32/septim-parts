// Made-up places, each walked through at an even 30, 60 and 144 frames a second and at uneven frames.
#include "Check.h"
#include "Scene.h"
#include "Wander.h"
#include "septim/jolt/Start.h"

#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>

#include <chrono>
#include <cmath>
#include <functional>
#include <random>
#include <sstream>

using namespace septim::walking;

namespace
{
// A floor of 2000 square with its top at 0.
const char* const FLOOR = "body floor still\nbox 1 0 0 -50 1000 1000 50 0 0 0 1\n";
constexpr float ON = -2.8f; // His place when he stands at 0.
constexpr float RUN = 330, WALK = 110;

std::string Number(float value) { return std::to_string(value) + " "; }

std::string Box(Vec middle, Vec half, float degreesAboutX = 0)
{
    const float a = degreesAboutX * 3.14159265f / 360;
    return "box 1 " + Number(middle.x) + Number(middle.y) + Number(middle.z) + Number(half.x) + Number(half.y) +
           Number(half.z) + Number(std::sin(a)) + "0 0 " + Number(std::cos(a)) + "\n";
}

// A slope of so many degrees that begins at y = 0 and goes up with y.
std::string Slope(float degrees)
{
    const float a = degrees * 3.14159265f / 180, half = 600, thick = 50;
    return Box({0, std::cos(a) * half + std::sin(a) * thick, std::sin(a) * half - std::cos(a) * thick},
               {500, half, thick}, degrees);
}

struct Track
{
    Vec last, highest{0, 0, -10000};
    float air = 0; // Seconds.
    int landings = 0;
    float furthest = 0; // The longest way of one frame, as a speed.
};

using Wish = std::function<Ask(float time)>;

Ask Asks(Vec speed, float jump = 0)
{
    Ask ask;
    ask.speed = speed;
    ask.jump = jump;
    return ask;
}

// Rate 0 stands for uneven frames, from a 240th to a tenth of a second.
Track Walk(const std::string& place, Vec from, float seconds, int rate, const Wish& wish,
           Settings settings = Settings(), const std::function<void(const Outcome&)>& look = {})
{
    septim::jolt::Start();
    scene::Scene world;
    std::istringstream text(FLOOR + place);
    CHECK(world.Read(text, "made up").empty());
    Person person(settings);
    person.SetDown(from);
    std::mt19937 random(7);
    std::uniform_real_distribution<float> uneven(1.0f / 240, 0.1f);
    Track track;
    State before = State::Ground;
    Vec at = from;
    for (float time = 0; time < seconds;)
    {
        const float frame = rate ? 1.0f / static_cast<float>(rate) : uneven(random);
        const Outcome& now = person.Step(world.World(), wish(time), frame);
        time += frame;
        if (look)
            look(now);
        track.last = now.place;
        if (now.place.z > track.highest.z)
            track.highest = now.place;
        track.air += now.state == State::Air ? frame : 0;
        track.landings += before == State::Air && now.state == State::Ground;
        track.furthest = std::max(track.furthest, std::hypot(now.place.x - at.x, now.place.y - at.y) / frame);
        before = now.state;
        at = now.place;
    }
    return track;
}

Wish Ahead(float speed, float x = 0)
{
    return [=](float) { return Asks({x, speed, 0}); };
}

// Jumps so high in the first frame after a tenth of a second.
Wish JumpsOnce(float height, Vec speed)
{
    auto done = std::make_shared<bool>(false);
    return [=](float time)
    {
        const bool now = time >= 0.1f && !*done;
        *done = *done || now;
        return Asks(speed, now ? height : 0);
    };
}

const int RATES[] = {30, 60, 144, 0};
} // namespace

TEST_CASE("On the flat he goes as fast as asked")
{
    for (int rate : RATES)
    {
        const Track track = Walk("", {0, -900, ON}, 3, rate, Ahead(RUN));
        CHECK(std::fabs(track.furthest - RUN) < 0.2f);
        CHECK(std::fabs(track.last.z - ON) < 0.05f);
        CHECK(track.air == 0.0f);
    }
}

TEST_CASE("He stands still where he is put")
{
    for (int rate : RATES)
    {
        const Track track = Walk("", {12.5f, 30, ON}, 1, rate, Ahead(0));
        CHECK(track.last.x == 12.5f && track.last.y == 30.0f);
        CHECK(std::fabs(track.last.z - ON) < 0.05f);
    }
}

TEST_CASE("A wall stops him and he goes along it")
{
    const std::string wall = Box({0, 60, 200}, {900, 10, 200});
    for (int rate : RATES)
    {
        Track track = Walk(wall, {0, -200, ON}, 2, rate, Ahead(RUN));
        CHECK(std::fabs(track.last.y - 26) < 0.7f);
        CHECK(std::fabs(track.last.x) < 0.5f);
        track = Walk(wall, {-400, 0, ON}, 2, rate, Ahead(200, 200));
        CHECK(track.last.x > -30 && track.last.x < 21); // The last frame may end a tenth of a second late.
        CHECK(track.last.y < 26.7f);
        CHECK(track.highest.z < ON + 0.1f);
    }
}

TEST_CASE("A corner holds him")
{
    const std::string corner = Box({0, 60, 200}, {900, 10, 200}) + Box({110, 0, 200}, {10, 900, 200});
    for (int rate : RATES)
    {
        const Track track = Walk(corner, {0, -200, ON}, 3, rate, Ahead(RUN, 150));
        CHECK(std::fabs(track.last.y - 26) < 0.7f && std::fabs(track.last.x - 76) < 0.7f);
        CHECK(track.highest.z < ON + 0.1f);
    }
}

TEST_CASE("How narrow and how low he goes")
{
    for (int rate : RATES)
    {
        const auto between = [&](float gap)
        {
            const std::string blocks =
                Box({-200 - gap / 2, 0, 200}, {200, 30, 200}) + Box({200 + gap / 2, 0, 200}, {200, 30, 200});
            return Walk(blocks, {0, -200, ON}, 2, rate, Ahead(RUN)).last.y;
        };
        CHECK(between(48) > 200);
        CHECK(between(36) < 0);
        const auto under = [&](float height)
        { return Walk(Box({0, 0, height + 50}, {900, 30, 50}), {0, -200, ON}, 2, rate, Ahead(RUN)).last.y; };
        CHECK(under(136) > 200);
        CHECK(under(132) < 0);
    }
}

TEST_CASE("How high a step he takes")
{
    for (int rate : RATES)
        for (float speed : {WALK, RUN})
        {
            const auto up = [&](float height)
            { return Walk(Box({0, 300, height - 50}, {900, 300, 50}), {0, -100, ON}, 2, rate, Ahead(speed)); };
            for (float height : {4.0f, 12.0f, 20.0f, 28.0f})
            {
                const Track track = up(height);
                CHECK(track.last.y > 30);
                CHECK(std::fabs(track.last.z - ON - height) < 0.1f);
                CHECK(track.landings == 0);
            }
            CHECK(up(32).highest.z < ON + 1);
        }
}

TEST_CASE("He goes up and down stairs")
{
    std::string stairs;
    for (int i = 1; i <= 7; ++i)
        stairs += Box({0, 300 + 24.0f * static_cast<float>(i), 14.0f * static_cast<float>(i)},
                      {500, 300, 14.0f * static_cast<float>(i)});
    for (int rate : RATES)
    {
        Track track = Walk(stairs, {0, -100, ON}, 5, rate, Ahead(WALK));
        CHECK(std::fabs(track.last.z - ON - 7 * 28) < 0.1f);
        CHECK(track.landings == 0);
        track = Walk(stairs, {0, 260, ON + 7 * 28}, 4, rate, Ahead(-WALK));
        CHECK(track.last.y < 0);
        CHECK(std::fabs(track.last.z - ON) < 0.1f);
    }
}

TEST_CASE("How steep a slope he climbs")
{
    for (int rate : RATES)
    {
        for (float degrees : {10.0f, 30.0f, 47.0f})
        {
            Track track = Walk(Slope(degrees), {0, -100, ON}, 2, rate, Ahead(RUN));
            CHECK(track.last.z > 0.5f * std::tan(degrees * 3.14159265f / 180) * track.last.y && track.last.y > 200);
            CHECK(track.air == 0.0f);
            // Standing on it he stays.
            const float y = 200, z = y * std::tan(degrees * 3.14159265f / 180);
            track = Walk(Slope(degrees), {0, y, z}, 4, rate, Ahead(0));
            CHECK(std::fabs(track.last.y - y) < 1);
        }
        for (float degrees : {48.0f, 60.0f, 70.0f})
            CHECK(Walk(Slope(degrees), {0, -100, ON}, 2, rate, Ahead(RUN)).highest.z < 30);
        const float z = 200 * std::tan(55 * 3.14159265f / 180);
        const Track creeps = Walk(Slope(55), {0, 200, z + 5}, 4, rate, Ahead(0));
        CHECK(creeps.last.z < z - 5 && creeps.last.z > z - 45);
    }
}

TEST_CASE("He jumps as high as asked and steers in the air")
{
    for (int rate : RATES)
    {
        Track track = Walk("", {0, 0, ON}, 2, rate, JumpsOnce(69, {}));
        // Uneven frames may miss the top.
        CHECK(track.highest.z < ON + 67 && track.highest.z > ON + (rate ? 64.0f : 55.0f));
        CHECK(track.landings == 1);
        CHECK(std::fabs(track.last.z - ON) < 0.1f);
        track = Walk("", {0, 0, ON}, 1, rate, JumpsOnce(69, {0, RUN, 0}));
        CHECK(track.last.y > 300);
    }
}

TEST_CASE("How high a ledge he reaches with a jump")
{
    for (int rate : RATES)
        for (const Vec limit : {Vec{69, 90, 101}, Vec{114, 134, 145}, Vec{164, 182, 197}})
        {
            const auto up = [&](float height)
            {
                return Walk(Box({0, 326, height - 200}, {900, 300, 200}), {0, 0, ON}, 2, rate,
                            JumpsOnce(limit.x, {0, RUN, 0}));
            };
            const Track reaches = up(limit.y);
            // Uneven frames may miss the top of the jump by a tenth of a second.
            if (rate)
                CHECK(std::fabs(reaches.last.z - ON - limit.y) < 0.1f && reaches.last.y > 100);
            CHECK(std::fabs(up(limit.z).last.z - ON) < 0.1f);
        }
}

// As behind a barrel under the roof of a house. Between the two there is less room than he is high, and a wall behind
// him keeps him from giving way.
TEST_CASE("A roof that slants does not press him into what stands under it")
{
    const std::string block = Box({0, 140, 50}, {300, 100, 50});
    for (const float degrees : {27.0f, 38.0f, 47.0f})
        for (const float room : {95.0f, 105.0f, 115.0f, 128.0f})
            for (const float behind : {-6.0f, 0.0f, 4.0f, 7.0f})
            {
                // Its underside is so much over the front of the block, and comes lower behind it.
                const float slant = degrees * 3.14159265f / 180, thick = 20;
                const std::string roof =
                    Box({0, 40 + thick * std::sin(slant), 100 + room + thick * std::cos(slant)}, {600, 600, thick},
                        -degrees);
                const std::string wall = Box({0, behind - 10, 300}, {600, 10, 300});
                for (int rate : RATES)
                {
                    float deepest = 0;
                    const Wish jumps = [](float time)
                    { return Asks({0, WALK, 0}, std::fmod(time, 0.5f) < 0.02f ? 69.0f : 0.0f); };
                    const auto look = [&](const Outcome& now)
                    {
                        if (now.place.y > 42 && std::fabs(now.place.x) < 298) // Over the block, not beside it.
                            deepest = std::max(deepest, 100 + ON - now.place.z);
                    };
                    Walk(block + roof + wall, {0, behind + 24.2f, 60}, 3, rate, jumps, Settings(), look);
                    CHECK(deepest < 3);
                }
            }
}

TEST_CASE("Half on an edge he rests, and further out he falls")
{
    const std::string block = Box({0, -300, 250}, {900, 300, 250});
    for (int rate : RATES)
    {
        for (float past : {4.0f, 8.0f, 12.0f, 16.0f})
        {
            const Track track = Walk(block, {0, past, 500}, 4, rate, Ahead(0));
            CHECK(std::fabs(track.last.y - past) < 0.1f);
            CHECK(std::fabs(500 + ON - 1.6f * (past - 2) - track.last.z) < 1);
        }
        CHECK(std::fabs(Walk(block, {0, 30, 500}, 3, rate, Ahead(0)).last.z - ON) < 0.1f);
    }
}

TEST_CASE("Over an edge he is on the ground a little longer")
{
    for (int rate : RATES)
    {
        const auto down = [&](float height, float speed)
        {
            return Walk(Box({0, -300, height / 2}, {900, 300, height / 2}), {0, -100, height + ON}, 2.5f, rate,
                        Ahead(speed));
        };
        for (float height : {4.0f, 12.0f, 28.0f})
        {
            const Track track = down(height, WALK);
            CHECK(track.air == 0.0f);
            CHECK(std::fabs(track.last.z - ON) < 0.1f);
        }
        CHECK(down(4, RUN).air == 0.0f);
        const Track track = down(100, RUN);
        CHECK(track.landings == 1);
        CHECK(track.air > 0.3f && track.air < 0.8f);
    }
}

TEST_CASE("He runs over a hole that is not too wide")
{
    for (int rate : RATES)
    {
        const auto over = [&](float hole)
        {
            const std::string blocks =
                Box({0, -300, 250}, {900, 300, 250}) + Box({0, 300 + hole, 250}, {900, 300, 250});
            return Walk(blocks, {0, -200, 500 + ON}, 1.5f, rate, Ahead(RUN)).last.z > 450;
        };
        CHECK(over(20));
        CHECK(over(64));
        CHECK(over(112));
        for (float hole = 128; hole < 260; hole += 12)
            CHECK(!over(hole));
    }
}

TEST_CASE("How long he fell too fast is told once, when he lands")
{
    septim::jolt::Start();
    for (int rate : RATES)
    {
        scene::Scene world;
        std::istringstream text(FLOOR);
        CHECK(world.Read(text, "made up").empty());
        Person person;
        person.SetDown({0, 0, 700});
        std::mt19937 random(7);
        std::uniform_real_distribution<float> uneven(1.0f / 240, 0.1f);
        float told = 0;
        int times = 0;
        for (float time = 0; time < 3;)
        {
            const float frame = rate ? 1.0f / static_cast<float>(rate) : uneven(random);
            const Outcome& now = person.Step(world.World(), {}, frame);
            time += frame;
            told += now.hardTime;
            times += now.hardTime > 0;
        }
        CHECK(times == 1);
        // From 600 on to the speed after 700, 849.
        CHECK(std::fabs(told - (std::sqrt(2 * 515 * 700.0f) - 600) / 515) < 0.05f);
    }
}

TEST_CASE("From ground that is too steep he does not jump")
{
    const float z = 200 * std::tan(55 * 3.14159265f / 180);
    for (int rate : RATES)
        CHECK(Walk(Slope(55), {0, 200, z + 5}, 1, rate, JumpsOnce(69, {})).highest.z < z + 6);
}

TEST_CASE("A world in other units gives the same")
{
    septim::jolt::Start();
    const auto place = [](float unit)
    {
        scene::Scene scene;
        std::istringstream text(FLOOR);
        CHECK(scene.Read(text, "made up").empty());
        World world = scene.World();
        world.unit *= unit;
        Person person;
        person.SetDown({0, 0, ON});
        // The floor stays, so in units half as long he walks twice as far over it.
        Vec at;
        for (int i = 0; i < 60; ++i)
            at = person.Step(world, Asks({0, 100, 0}), 1.0f / 60).place;
        return at;
    };
    CHECK(std::fabs(place(1).y - 100) < 0.1f);
    CHECK(std::fabs(place(0.5f).y - 100) < 0.1f);
    CHECK(std::fabs(place(0.5f).z - ON) < 0.1f);
}

namespace
{
// A made-up place in which the test moves things itself.
struct Stage
{
    explicit Stage(const std::string& place, int r, bool floor = true) : rate(r)
    {
        septim::jolt::Start();
        std::istringstream text((floor ? FLOOR : "") + place);
        CHECK(scene.Read(text, "made up").empty());
    }
    float Frame()
    {
        const float frame = rate ? 1.0f / static_cast<float>(rate) : uneven(random);
        time += frame;
        return frame;
    }
    void Put(const std::string& body, Vec at, float turned = 0)
    {
        const float place[3] = {at.x, at.y, at.z};
        const float turn[4] = {0, 0, std::sin(turned / 2), std::cos(turned / 2)};
        scene.Place(body, place, turn);
    }

    scene::Scene scene;
    int rate;
    float time = 0;
    std::mt19937 random{7};
    std::uniform_real_distribution<float> uneven{1.0f / 240, 0.1f};
};

std::string Moving(const std::string& name, Vec at)
{
    return "body " + name + " moves STATIC made-up " + Number(at.x) + Number(at.y) + Number(at.z) + "0 0 0 1\n";
}

Vec Plus(const Vec& a, const Vec& b, float times) { return {a.x + b.x * times, a.y + b.y * times, a.z + b.z * times}; }

// Who gives way and who stands.
struct Known final : Others
{
    Meets What(const JPH::BodyID& body) const override
    {
        for (const auto& one : who)
            if (one.first == body)
                return one.second;
        return Meets::Thing;
    }
    std::vector<std::pair<JPH::BodyID, Meets>> who;
};
constexpr float TALL = 130;
} // namespace

TEST_CASE("Who goes after his body comes through nothing, however fast he is asked")
{
    const std::string door = "body door moves STATIC made-up 0 0 0 0 0 0 1\n", side = Box({604, 0, 200}, {4, 600, 200});
    const struct
    {
        std::string place;
        float faces, x; // Where the side of it is that he meets, and that of the corner.
    } tries[] = {{Box({0, 150, 200}, {2000, 50, 200}), 100, 9e9f},
                 {Box({0, 104, 200}, {2000, 4, 200}), 100, 9e9f},
                 {Box({0, 104, 200}, {600, 4, 200}) + side, 100, 600},
                 {Box({-540, 104, 200}, {500, 4, 200}) + Box({540, 104, 200}, {500, 4, 200}) +
                      Box({0, 104, 280}, {40, 4, 120}) + door + Box({0, 104, 80}, {40, 4, 80}),
                  100, 9e9f},
                 {Box({0, 150, 16}, {2000, 50, 16}), 100, 9e9f}}; // Lower than he is, but too high for a step.
    for (int rate : RATES)
        for (const auto& t : tries)
            for (float speed : {800.0f, 20000.0f})
                for (bool falls : {false, true})
                {
                    if (falls && &t == &tries[4])
                        continue;
                    const bool corner = t.x < 9e8f;
                    Stage stage(t.place, rate);
                    Person person;
                    person.SetDown({0, 0, falls ? 150.0f : ON}, false, 0, {0, 0, falls ? -1.0f : 0.0f});
                    Ask ask = Asks({corner ? 0.48f * speed : 0, corner ? 0.88f * speed : speed, 0});
                    ask.afterBody = true;
                    // Pressed slantwise into a corner, who walks moves up to 2.2 to and fro at 800 too.
                    Vec before = person.Now().place;
                    while (stage.time < 5)
                    {
                        const Vec now = person.Step(stage.scene.World(), ask, stage.Frame()).place;
                        CHECK(now.y < t.faces - 23 && now.x < t.x - 23 && now.z > ON - 0.2f);
                        if (stage.time > 2)
                            CHECK(std::hypot(now.x - before.x, now.y - before.y, now.z - before.z) <
                                  (speed > 1000 ? 0.1f : 2.5f));
                        before = now;
                    }
                    CHECK(before.y > t.faces - 28 && (!corner || before.x > t.x - 28));
                    CHECK(std::fabs(before.z - ON) < 0.2f);
                }
}

TEST_CASE("A door that swings against who goes after his body does not let him through")
{
    for (int rate : RATES)
        for (float speed : {400.0f, 20000.0f})
        {
            Stage stage(Moving("door", {0, 0, 0}) + Box({60, 0, 80}, {60, 5, 80}), rate);
            Person person;
            person.SetDown({70, 40, ON});
            while (stage.time < 0.8f)
            {
                const float frame = stage.Frame(), turned = std::min(1.5f, stage.time * 2);
                stage.Put("door", {}, turned);
                // Always straight at it.
                const Vec at{-std::sin(turned), std::cos(turned), 0};
                Ask ask = Asks({-speed * at.x, -speed * at.y, 0});
                ask.afterBody = true;
                const Vec now = person.Step(stage.scene.World(), ask, frame).place;
                CHECK(now.x * at.x + now.y * at.y > 5 && std::fabs(now.z - ON) < 0.2f);
            }
        }
}

TEST_CASE("Who goes after his body over an edge falls, and goes as fast as asked")
{
    for (int rate : RATES)
        for (float speed : {486.0f, 20000.0f})
        {
            Stage stage(Box({0, -300, 250}, {900, 300, 250}), rate, false);
            Person person;
            person.SetDown({0, -50, 500 + ON});
            Ask ask = Asks({0, speed, 0});
            ask.afterBody = true;
            while (stage.time < 1)
            {
                const float y = person.Now().place.y, frame = stage.Frame();
                const bool inAir = person.Now().state == State::Air;
                const Outcome& now = person.Step(stage.scene.World(), ask, frame);
                if (inAir)
                    CHECK(std::fabs(now.place.y - y - speed * frame) < 0.01f * speed * frame + 0.01f);
            }
            // Uneven frames know less well when he came over the edge.
            const float fell = 500 + ON - person.Now().place.z, time = 1 - 75 / speed;
            CHECK(person.Now().state == State::Air);
            CHECK(fell > 0.7f * 257.5f * time * time && fell < 1.25f * 257.5f);
        }
}

TEST_CASE("When he no longer goes after his body, he goes on falling with the speed that he has")
{
    for (int rate : RATES)
    {
        Stage stage("", rate, false);
        Person person, falls;
        for (Person* one : {&person, &falls})
            one->SetDown({0, 0, 1000}, false, 0, {0, 0, -100});
        const auto step = [&](const Ask& ask)
        {
            const float frame = stage.Frame();
            falls.Step(stage.scene.World(), {}, frame);
            return person.Step(stage.scene.World(), ask, frame);
        };
        Ask ask = Asks({300, 0, 0});
        step(ask);
        CHECK(std::fabs(person.Now().place.x) < 100); // Without it he only begins to go there.
        ask.afterBody = true;
        CHECK(std::fabs(step(ask).speed.x - 300) < 1);
        ask.afterBody = false;
        CHECK(std::fabs(step(ask).speed.x - 300) < 1);
        const Outcome last = step({});
        CHECK(last.speed.x > 100 && last.speed.x < 300);
        CHECK(last.state == State::Air && std::fabs(last.place.z - falls.Now().place.z) < 0.01f);
    }
}

TEST_CASE("Who goes after his body ends where it lies")
{
    const float rise = std::tan(30 * 3.14159265f / 180);
    const struct
    {
        std::string place;
        Vec from;
        float speed, far, high; // How fast the body begins, how far it goes, and how high he stands there.
    } tries[] = {{"", {0, 0, ON}, 486, 400, 0},
                 {"", {0, 0, ON}, 797, 700, 0},
                 {"", {0, 0, 300}, 797, 700, 0},
                 {Box({0, 200, 8}, {200, 60, 8}), {0, 0, ON}, 486, 400, 0},
                 {Box({0, -200, 64.5f}, {200, 300, 64.5f}), {0, 0, 129 + ON}, 486, 400, 0},
                 {Slope(30), {0, -50, ON}, 486, 300, 250 * rise},
                 {Slope(30), {0, 400, 400 * rise + ON}, -45, -200, 200 * rise}};
    for (int rate : RATES)
        for (const auto& t : tries)
        {
            Stage stage(t.place, rate);
            Person person;
            person.SetDown(t.from, false, 0, {0, 0, t.from.z > 200 && t.place.empty() ? -1.0f : 0.0f});
            const float lasts = 2 * t.far / t.speed;
            float air = 0;
            while (stage.time < lasts + 1)
            {
                const float frame = stage.Frame(), time = std::min(stage.time, lasts);
                const float body = t.from.y + t.speed * time * (1 - time / (2 * lasts));
                // As the game does: what brings him there within this frame.
                Ask ask = Asks({0, (body - person.Now().place.y) / frame, 0});
                ask.afterBody = true;
                air += person.Step(stage.scene.World(), ask, frame).state == State::Air ? frame : 0;
            }
            const Vec last = person.Now().place;
            CHECK(std::fabs(last.y - t.from.y - t.far) < 5 && std::fabs(last.x) < 1);
            CHECK(std::fabs(last.z - t.high - ON) < 3);
            if (t.far < 0)
                CHECK(air == 0.0f); // Down a slope at that speed he stays on the ground.
        }
}

TEST_CASE("Off the edge of something steep he slides at once")
{
    // A block whose top edge lies 56 high at y = 0. Behind it the top rises, too steep to stand on.
    const auto block = [](float degrees)
    {
        const float a = degrees * 3.14159265f / 180, half = 60;
        return Box({0, half * (std::cos(a) + std::sin(a)), 56 + half * (std::sin(a) - std::cos(a))}, {100, half, half},
                   degrees);
    };
    for (int rate : RATES)
    {
        const auto comesDown = [&](float degrees, float past, float wish)
        {
            Stage stage(block(degrees), rate);
            Person person;
            person.SetDown({0, -past, 56}, false, 0, {0, 0, -60});
            std::vector<std::pair<float, Vec>> way;
            while (stage.time < 6)
            {
                const Outcome& now = person.Step(stage.scene.World(), Asks({0, wish, 0}), stage.Frame());
                if (!way.empty() || now.state == State::Ground)
                    way.push_back({stage.time, now.place});
            }
            return way;
        };
        for (float degrees : {48.0f, 52.0f, 60.0f, 70.0f})
            for (float past : {6.0f, 11.0f, 16.0f})
            {
                const auto way = comesDown(degrees, past, 0);
                const auto& from = way.front();
                CHECK(from.second.z > 25);
                for (const auto& [time, place] : way)
                {
                    const float since = time - from.first, down = from.second.z - place.z;
                    // Uneven frames may be a tenth of a second long, and what holds him ends some 25 under the edge.
                    CHECK(since < 0.2f || down > 10 * (since - 0.2f) || place.z < 0);
                    CHECK(place.z < 30 || down < 14 * since + 1);
                }
                CHECK(std::fabs(way.back().second.z - ON) < 0.1f);
                // Who pushes on towards it may step up onto it once, but is not lifted again and again.
                for (float wish : {60.0f, 330.0f})
                {
                    float lowest = 1000, up = 0;
                    for (const auto& [time, place] : comesDown(degrees, past, wish))
                        if (time > 3)
                        {
                            lowest = std::min(lowest, place.z);
                            up = std::max(up, place.z - lowest);
                        }
                    CHECK(up < 5);
                }
            }
        // On a top that he can walk on, he rests as on any edge.
        for (float degrees : {30.0f, 45.0f})
        {
            const auto way = comesDown(degrees, 8, 0);
            CHECK(std::fabs(way.back().second.z - way.front().second.z) < 1 && way.back().second.z > 30);
        }
    }
}

TEST_CASE("He does not sink into a floor on the line from corner to corner")
{
    // There the question to Jolt sometimes finds nothing.
    for (int rate : RATES)
        for (const float side : {1.0f, -1.0f})
        {
            Stage stage("", rate);
            Person person;
            person.SetDown({-900, -900 * side, ON});
            float lowest = 0;
            while (stage.time < 5)
                lowest = std::min(lowest,
                                  person.Step(stage.scene.World(), Asks({230, 230 * side, 0}), stage.Frame()).place.z);
            CHECK(lowest > ON - 0.05f);
        }
}

TEST_CASE("A lift takes him up, down and along")
{
    for (int rate : RATES)
    {
        Stage stage(Moving("lift", {0, 0, 0}) + Box({0, 0, 0}, {100, 100, 10}), rate);
        Person person;
        person.SetDown({20, 10, 10 + ON});
        Vec lift;
        for (Vec speed : {Vec{0, 0, 150}, Vec{0, 0, -140}, Vec{60, 40, 0}})
        {
            const Vec start = person.Now().place;
            const Vec from = lift;
            for (stage.time = 0; stage.time < 2;)
            {
                const float frame = stage.Frame();
                lift = Plus(from, speed, stage.time);
                stage.Put("lift", lift);
                const Outcome& now = person.Step(stage.scene.World(), {}, frame);
                const Vec off = Plus(Plus(now.place, start, -1), speed, -stage.time);
                CHECK(std::fabs(off.x) + std::fabs(off.y) < 0.2f && std::fabs(off.z) < 0.3f);
                CHECK(now.state == State::Ground);
            }
        }
    }
}

TEST_CASE("On a turning floor he goes round with it")
{
    for (int rate : RATES)
    {
        Stage stage(Moving("disc", {0, 0, 0}) + Box({0, 0, 0}, {200, 200, 10}), rate);
        Person person;
        person.SetDown({100, 0, 10 + ON});
        person.Step(stage.scene.World(), {}, 0.01f); // Only now he knows what he stands on.
        while (stage.time < 1.5f)
        {
            const float frame = stage.Frame();
            stage.Put("disc", {}, stage.time);
            person.Step(stage.scene.World(), {}, frame);
        }
        const Vec at = person.Now().place;
        CHECK(std::fabs(at.x - 100 * std::cos(stage.time)) < 1.5f);
        CHECK(std::fabs(at.y - 100 * std::sin(stage.time)) < 1.5f);
    }
}

TEST_CASE("A door pushes him aside and never lifts him")
{
    for (int rate : RATES)
    {
        Stage stage(Moving("door", {0, 0, 0}) + Box({60, 0, 80}, {60, 5, 80}), rate);
        Person person;
        person.SetDown({70, 40, ON});
        while (stage.time < 1.2f)
        {
            const float frame = stage.Frame();
            stage.Put("door", {}, std::min(1.5f, stage.time * 2));
            const Outcome& now = person.Step(stage.scene.World(), {}, frame);
            CHECK(std::fabs(now.place.z - ON) < 0.2f);
        }
        // Still on the side to which the door went.
        CHECK(person.Now().place.x < -5);
    }
}

TEST_CASE("In water he goes as asked, up and down too")
{
    for (int rate : RATES)
    {
        // A bottom 400 deep, and one that comes up from y = 600.
        Stage stage(Box({0, 0, -450}, {900, 2000, 50}) + Box({0, 1200, -300}, {900, 600, 180}), rate, false);
        Person person;
        person.SetDown({0, 0, 150});
        const auto swims = [&](Vec speed, float seconds)
        {
            for (stage.time = 0; stage.time < seconds;)
            {
                Ask ask;
                ask.speed = speed;
                ask.surface = 0;
                const bool in = person.Now().state == State::Water;
                ask.swims = in || person.Now().place.z < -100;
                CHECK(person.Step(stage.scene.World(), ask, stage.Frame()).hardTime == 0.0f);
            }
            return person.Now().place;
        };
        Vec at = swims({}, 1.5f);
        CHECK(person.Now().state == State::Water);
        CHECK(at.z <= -4.9f && at.z > -75); // Uneven frames see the surface late.
        const float height = at.z;
        at = swims({0, 100, 0}, 1);
        CHECK(std::fabs(at.y - 100 * stage.time) < 0.5f && std::fabs(at.z - height) < 0.1f);
        const float y = at.y;
        at = swims({0, 30, -80}, 1);
        CHECK(std::fabs(at.z - height + 80 * stage.time) < 0.5f && std::fabs(at.y - y - 30 * stage.time) < 0.5f);
        at = swims({0, 0, -300}, 2);
        CHECK(std::fabs(at.z - (-400 + ON + 97)) < 1); // His feet are on the bottom.
        CHECK(!person.Now().mayJump);
        const float deep = at.z;
        at = swims({0, 0, 80}, 1);
        CHECK(std::fabs(at.z - deep - 80 * stage.time) < 1);
        // Up against the wall of the other bottom he stops.
        at = swims({0, 300, 0}, 4);
        CHECK(std::fabs(at.y - 576) < 2);
    }
}

TEST_CASE("He walks into the water and out again")
{
    for (int rate : RATES)
    {
        // A beach of 20 degrees; the water stands at 150.
        Stage stage(Slope(20), rate);
        Person person;
        person.SetDown({0, 700, 700 * std::tan(20 * 3.14159265f / 180)});
        int changes = 0;
        const auto goes = [&](float speed, float seconds)
        {
            for (stage.time = 0; stage.time < seconds;)
            {
                const Outcome was = person.Now();
                const bool in = was.state == State::Water;
                Ask ask;
                ask.speed = {0, speed, 0};
                ask.surface = 150;
                ask.swims = 150 - (was.place.z - (in ? 97.0f : 0.0f)) > (in ? 95 : 100);
                const Outcome& now = person.Step(stage.scene.World(), ask, stage.Frame());
                changes += in != (now.state == State::Water);
                if (!in && now.state == State::Water)
                    CHECK(now.place.z > 144.9f && now.place.z < 148); // The bottom may hold him up.
                CHECK(now.state != State::Air);
            }
        };
        goes(-200, 3);
        CHECK(person.Now().state == State::Water && person.Now().place.z < 148);
        CHECK(changes == 1);
        goes(200, 3);
        CHECK(person.Now().state == State::Ground && changes == 2);
    }
}

TEST_CASE("A knock throws him as far at any rate")
{
    for (int rate : RATES)
    {
        const Track track = Walk("", {0, 0, ON}, 1, rate,
                                 [](float time)
                                 {
                                     Ask ask;
                                     if (time < 0.15f)
                                     {
                                         ask.knock = {0, 300, 0};
                                         ask.knockTime = 0.2f;
                                     }
                                     return ask;
                                 });
        CHECK(std::fabs(track.last.y - 30) < 0.2f);
        CHECK(track.air == 0.0f);
    }
}

TEST_CASE("Two who meet push softly and get past each other")
{
    for (int rate : RATES)
        for (const bool gives : {true, false})
        {
            Stage stage("", rate);
            Person runner, other;
            runner.SetDown({0, -200, ON});
            other.SetDown({0, 0, ON});
            const auto body = Person::BodyForOthers(20, TALL);
            const JPH::BodyID himself = stage.scene.Add(body, TALL, runner.Now().place);
            const JPH::BodyID one = stage.scene.Add(body, TALL, other.Now().place);
            Known known;
            known.who = {{himself, Meets::GivesWay}, {one, gives ? Meets::GivesWay : Meets::Stands}};
            World his = stage.scene.World(), ones = his;
            const JPH::IgnoreSingleBodyFilter notHimself(himself), notOne(one);
            his.others = ones.others = &known;
            his.filter = &notHimself;
            ones.filter = &notOne;
            float nearest = 1000;
            while (stage.time < 2.5f)
            {
                const float frame = stage.Frame();
                const Outcome& now = runner.Step(his, Asks({0, RUN, 0}), frame);
                stage.scene.Move(himself, TALL, now.place);
                CHECK((now.pushes == one && gives) || now.pushes.IsInvalid());
                Ask ask;
                ask.push = now.push;
                stage.scene.Move(one, TALL, other.Step(ones, ask, frame).place);
                const Vec apart = Plus(runner.Now().place, other.Now().place, -1);
                nearest = std::min(nearest, std::hypot(apart.x, apart.y));
                CHECK(now.state == State::Ground && other.Now().state == State::Ground);
            }
            CHECK(nearest > (gives ? 20.0f : 43.0f));
            const float pushed = other.Now().place.y;
            CHECK(gives ? pushed > 5 && pushed < 200 : std::fabs(pushed) < 0.1f);
            if (gives)
                CHECK(runner.Now().place.y > pushed + 40);
            else
                CHECK(runner.Now().place.y < -43);
        }
}

TEST_CASE("Who goes after his body pushes nobody away faster than one can run")
{
    for (int rate : RATES)
    {
        Stage stage("", rate);
        Person person;
        person.SetDown({0, -200, ON});
        const JPH::BodyID one = stage.scene.Add(Person::BodyForOthers(20, TALL), TALL, {0, 0, ON});
        Known known;
        known.who = {{one, Meets::GivesWay}};
        World world = stage.scene.World();
        world.others = &known;
        float most = 0;
        while (stage.time < 0.5f)
        {
            Ask ask = Asks({0, 20000, 0});
            ask.afterBody = true;
            const Vec push = person.Step(world, ask, stage.Frame()).push;
            most = std::max(most, std::hypot(push.x, push.y));
        }
        CHECK(most > 50 && most < 401);
    }
}

TEST_CASE("Somebody in a narrow door does not lock him in")
{
    const std::string door = Box({-230, 0, 200}, {200, 10, 200}) + Box({230, 0, 200}, {200, 10, 200});
    for (int rate : RATES)
    {
        Stage stage(door, rate);
        Person person;
        person.SetDown({0, -150, ON});
        const JPH::BodyID one = stage.scene.Add(Person::BodyForOthers(20, TALL), TALL, {0, 0, ON});
        Known known;
        known.who = {{one, Meets::GivesWay}}; // But he does not go.
        World world = stage.scene.World();
        world.others = &known;
        while (stage.time < 4)
            person.Step(world, Asks({0, RUN, 0}), stage.Frame());
        CHECK(person.Now().place.y > 100);
    }
}

namespace
{
// An animal that lies on the floor: a capsule 70 long between its ends, along y when `turned` is 0.
JPH::RefConst<JPH::Shape> Lying(float radius, float turned)
{
    constexpr float UNIT = 1.0f / 70;
    return JPH::RotatedTranslatedShapeSettings(JPH::Vec3::sZero(), JPH::Quat::sRotation(JPH::Vec3::sAxisZ(), turned),
                                               new JPH::CapsuleShape(35 * UNIT, radius * UNIT))
        .Create()
        .Get();
}

// Walks him for so many seconds beside somebody, and looks that nothing holds him over the ground, that he makes no
// leap, and that he gets somewhere.
struct Watched
{
    Watched(Stage& s, const JPH::BodyID& one, Meets meets) : stage(s)
    {
        known.who = {{one, meets}};
        world = stage.scene.World();
        world.others = &known;
    }
    void Goes(Person& person, float seconds, const Wish& wish)
    {
        const Vec from = person.Now().place;
        for (const float end = stage.time + seconds; stage.time < end;)
        {
            const Vec was = person.Now().place;
            const float frame = stage.Frame();
            const Vec now = person.Step(world, wish(stage.time), frame).place;
            const bool hangs = now.z > ON + 1 && std::fabs(now.z - was.z) < 20 * frame;
            time = hangs ? time + frame : 0;
            hung = std::max(hung, time);
            // 14 in a frame of a 30th.
            leap = std::max(leap, (std::hypot(now.x - was.x, now.y - was.y) - 0.4f) / frame / 30);
            far = std::max(far, std::hypot(now.x - from.x, now.y - from.y));
            if (lands < 0 && person.Now().state == State::Ground && now.z < ON + 0.1f)
                lands = stage.time;
        }
    }
    Stage& stage;
    Known known;
    World world;
    float time = 0, hung = 0, leap = 0, far = 0, lands = -1;
};

constexpr float EIGHTH = 0.7853982f;
} // namespace

TEST_CASE("Down on somebody by a wall he slides off")
{
    for (int rate : RATES)
        for (const float radius : {20.0f, 30.0f, 40.0f})
            for (const int kind :
                 {0, 1, 2, 3}) // Along the wall, at 45 degrees, across it, and somebody who is upright.
                for (const float beside : {30.0f, 45.0f, 60.0f, 75.0f})
                    for (const Meets meets : {Meets::Stands, Meets::GivesWay})
                        for (const bool corner : {false, true})
                        {
                            Stage stage(Box({10, 0, 200}, {10, 900, 200}) +
                                            (corner ? Box({-200, 110, 200}, {200, 10, 200}) : ""),
                                        rate);
                            const bool upright = kind == 3;
                            const float turned = static_cast<float>(kind) * EIGHTH;
                            const float middle = radius + (upright ? 0 : 35 * std::sin(turned));
                            const float height = upright ? TALL : 2 * radius;
                            const JPH::BodyID one =
                                stage.scene.Add(upright ? Person::BodyForOthers(radius, TALL) : Lying(radius, turned),
                                                height, {-middle, 0, 0});
                            Watched watched(stage, one, meets);
                            Person person;
                            person.SetDown({std::min(-24.5f, beside - middle), 0, upright ? 160.0f : 130.0f}, false, 0,
                                           {0, 0, -1});
                            watched.Goes(person, 5,
                                         [](float time)
                                         {
                                             const float to = std::floor(time * 2) * EIGHTH;
                                             return Asks({RUN * std::cos(to), RUN * std::sin(to), 0});
                                         });
                            CHECK(watched.hung < 0.5f);
                            CHECK(watched.lands > 0 && watched.lands < 1.7f); // The fall alone takes 0.7 and 0.8.
                            CHECK(watched.leap < 14);
                            CHECK(watched.far > 50);
                        }
}

TEST_CASE("Out of somebody he gets without a leap")
{
    for (int rate : RATES)
        for (const float x : {0.0f, 10.0f, 30.0f, 50.0f})
            for (const float speed : {0.0f, RUN})
                for (const bool wall : {false, true})
                {
                    Stage stage(wall ? Box({x + 35, 0, 200}, {10, 900, 200}) : "", rate);
                    // Somebody appears where he is.
                    const JPH::BodyID one = stage.scene.Add(Person::BodyForOthers(51, 80), 80, {0, 0, 200});
                    Watched watched(stage, one, Meets::Stands);
                    Person person;
                    person.SetDown({x, 0, ON});
                    watched.Goes(person, 0.2f, [](float) { return Asks({}); });
                    stage.scene.Move(one, 80, {0, 0, ON});
                    watched.Goes(person, 1, [=](float) { return Asks({0, speed, 0}); });
                    const Vec now = person.Now().place;
                    CHECK(watched.leap < 14);
                    CHECK(std::hypot(now.x, now.y) > 74);
                    CHECK(!wall || now.x < x + 1.5f);
                    CHECK(std::fabs(now.z - ON) < 0.1f);
                }
}

TEST_CASE("An animal shuts nobody in, but it stands firm in a door")
{
    for (int rate : RATES)
    {
        // A corner in which he has room, with an animal before it.
        Stage corner(Box({10, 0, 200}, {10, 900, 200}) + Box({-200, 110, 200}, {200, 10, 200}), rate);
        const JPH::BodyID one = corner.scene.Add(Lying(40, 0), 80, {-80, 10, 0});
        Watched shut(corner, one, Meets::Stands);
        Person person;
        person.SetDown({-26, 74, ON});
        shut.Goes(person, 2.5f, [](float) { return Asks({0, -RUN, 0}); });
        CHECK(person.Now().place.y < -40);
        CHECK(shut.leap < 14);

        Stage door(Box({-240, 0, 200}, {200, 10, 200}) + Box({240, 0, 200}, {200, 10, 200}), rate);
        Watched stops(door, door.scene.Add(Person::BodyForOthers(39, 80), 80, {0, 0, ON}), Meets::Stands);
        Person other;
        other.SetDown({0, -150, ON});
        stops.Goes(other, 4, [](float) { return Asks({0, RUN, 0}); });
        CHECK(other.Now().place.y < -60);
    }
}

TEST_CASE("An animal has limits of its own")
{
    Settings horse;
    horse.shape.radius = 40;
    horse.shape.ahead = 78;
    horse.shape.feet = 60;
    horse.leans = true;
    for (int rate : RATES)
    {
        const auto step = [&](float height)
        {
            return Walk(Box({0, 500, height - 50}, {900, 500, 50}), {0, -300, ON}, 2, rate, Ahead(WALK * 3), horse)
                .last.z;
        };
        CHECK(std::fabs(step(28) - ON - 28) < 0.2f);
        CHECK(std::fabs(step(36) - ON) < 0.2f);
        const float wall = Walk(Box({0, 510, 200}, {900, 10, 200}), {0, 0, ON}, 4, rate, Ahead(RUN), horse).last.y;
        CHECK(std::fabs(wall - (500 - 118)) < 1);
        // He lies along the slope that he stands on.
        Stage stage(Slope(30), rate);
        Person person(horse);
        person.SetDown({0, 300, 300 * std::tan(30 * 3.14159265f / 180) + 40});
        while (stage.time < 2)
            person.Step(stage.scene.World(), {}, stage.Frame());
        CHECK(std::fabs(person.Now().lean - 30 * 3.14159265f / 180) < 0.03f);
    }
}

TEST_CASE("Floors that face down hold him too, and nothing holds him fast")
{
    const std::string floor = "body thin still\ntriangle 0 -500 -500 0 500 -500 0 0 900 0\n";
    const std::string turned = "body thin still\ntriangle 0 -500 -500 0 0 900 0 500 -500 0\n";
    for (int rate : RATES)
    {
        for (const std::string& one : {floor, turned})
        {
            Stage stage(one, rate, false);
            Person person;
            person.SetDown({0, 0, 60});
            while (stage.time < 1.5f)
                person.Step(stage.scene.World(), {}, stage.Frame());
            CHECK(std::fabs(person.Now().place.z - ON) < 0.1f);
        }
        // Put down in the middle of a block, he walks out of it.
        CHECK(Walk(Box({0, 0, 100}, {80, 80, 100}), {0, 0, ON}, 2, rate, Ahead(RUN)).last.y > 200);
    }
}

TEST_CASE("The game can ask whether there is room for him")
{
    Stage stage(Box({0, 200, 100}, {100, 50, 100}) + Box({300, 0, 200}, {100, 100, 70}), 60);
    const World world = stage.scene.World();
    Person person;
    person.SetDown({0, 0, ON});
    CHECK(person.HasRoom(world, {0, 100, ON}));
    CHECK(!person.HasRoom(world, {0, 160, ON}));
    CHECK(!person.HasRoom(world, {300, 0, ON})); // It hangs at 130.
    Vec place;
    CHECK(person.FindPlace(world, {0, 0, 150}, 200, place));
    CHECK(std::fabs(place.z - ON) < 0.1f);
    CHECK(!person.FindPlace(world, {0, 0, 150}, 100, place));
    CHECK(!person.FindPlace(world, {5000, 0, 50}, 100, place));
    CHECK(person.Now().place.y == 0.0f);
}

TEST_CASE("A narrow pit lets him out, and a cliff with notches does not let him up")
{
    const float a = 55 * 3.14159265f / 180, half = 35, thick = 20;
    const auto slope = [&](float side, Vec foot)
    {
        return Box({0, foot.y + side * (std::cos(a) * half + std::sin(a) * thick),
                    foot.z + std::sin(a) * half - std::cos(a) * thick},
                   {400, half, thick}, side * 55);
    };
    const float top = 2 * half * std::cos(a), deep = 2 * half * std::sin(a);
    const std::string pit = slope(1, {0, 0, -deep}) + slope(-1, {0, 0, -deep}) +
                            Box({0, top + 500, -200}, {400, 500, 200}) + Box({0, -top - 500, -200}, {400, 500, 200});
    // Thin plates that stand out from the cliff, so that a notch lies above each and nothing to stand on.
    std::string cliff = Slope(55) + "body notches still\n";
    for (int i = 1; i < 8; ++i)
    {
        const float z = 60.0f * static_cast<float>(i), y = z / std::tan(a);
        const std::string foot = Number(y) + Number(z), rim = Number(y - top) + Number(z + deep);
        cliff += "triangle 0 -400 " + foot + "400 " + foot + "-400 " + rim + "\n";
        cliff += "triangle 0 400 " + foot + "400 " + rim + "-400 " + rim + "\n";
    }
    for (int rate : RATES)
    {
        const auto climb = [&](const std::string& place, bool floor, Vec from)
        {
            Stage stage(place, rate, floor);
            Person person;
            person.SetDown(from);
            Vec highest{0, 0, -1000};
            while (stage.time < 12)
            {
                const float frame = stage.Frame();
                const Vec now =
                    person.Step(stage.scene.World(), Asks({0, 200, 0}, person.Now().mayJump ? 69.0f : 0.0f), frame)
                        .place;
                if (now.z > highest.z)
                    highest = now;
            }
            return std::make_pair(person.Now().place, highest);
        };
        CHECK(climb(pit, false, {0, 0, 5}).first.y > 200);
        // Who does not jump goes back to where he fell in.
        Stage stage(pit, rate, false);
        Person person;
        person.SetDown({0, -100, ON});
        while (stage.time < 5)
            person.Step(stage.scene.World(), Asks({0, stage.time < 2 ? 80.0f : -80.0f, 0}), stage.Frame());
        CHECK(person.Now().place.y < -60 && std::fabs(person.Now().place.z - ON) < 0.1f);
        CHECK(climb(cliff, true, {0, -100, ON}).second.z < 100);
    }
}

TEST_CASE("Out of a gap behind a leaning side he goes back, also slowly and at many frames")
{
    // The top of a slab on a slope of 20 degrees, and a wall close behind it. He jumps against the wall and falls into
    // the gap. So the way back to where he stood goes through the slab.
    const float a = 20 * 3.14159265f / 180, half = 220, thick = 60;
    const Vec edge{0, half * std::cos(a) - thick * std::sin(a), 60 + half * std::sin(a) + thick * std::cos(a)};
    int fell = 0;
    for (const float gap : {30.0f, 42.0f, 54.0f})
        for (int rate : {30, 144, 240})
        {
            Stage stage(Box({0, 0, 60}, {300, half, thick}, 20) + Box({0, edge.y + gap + 100, 300}, {300, 100, 500}),
                        rate);
            Person person;
            const Vec from{0, edge.y - 120, edge.z - 120 * std::tan(a) + ON + 2};
            person.SetDown(from);
            const auto step = [&](float wish, float jump)
            { return person.Step(stage.scene.World(), Asks({0, wish, 0}, jump), stage.Frame()).place; };
            step(0, 0);
            step(0, 0);
            step(330, 114);
            while (stage.time < 2.5f)
                step(330, 0);
            const bool in = person.Now().place.z < edge.z - 20;
            fell += in;
            while (stage.time < 9 && person.Now().place.y > from.y + 5)
                step(-90, 0);
            CHECK(person.Now().place.y < from.y + 6);
        }
    CHECK(fell > 5);
}

// A box of which the middle of the underside is at a place, and looks that way.
std::string Leans(Vec at, Vec out)
{
    const float length = std::hypot(out.x, out.y, out.z), flat = std::hypot(out.x, out.y);
    const float turn = std::acos(-out.z / length);
    const float sine = std::sin(turn / 2) / flat, thick = 20 / length;
    return "box 1 " + Number(at.x - out.x * thick) + Number(at.y - out.y * thick) + Number(at.z - out.z * thick) +
           "300 300 20 " + Number(out.y * sine) + Number(-out.x * sine) + "0 " + Number(std::cos(turn / 2)) + "\n";
}
// Between the corner of a table and two beams that lean over it. While he slides in there he still stands well.
TEST_CASE("Out of a crevice into which he slid he goes back too")
{
    std::mt19937 random(5);
    const auto any = [&](float from, float to)
    { return from + (to - from) * static_cast<float>(random() % 65536) / 65536.0f; };
    int back = 0;
    for (int n = 0; n < 600; ++n)
    {
        const Vec one{any(0.4f, 0.7f), -any(0.7f, 0.9f), -any(0, 0.2f)};
        const Vec two{any(0.7f, 0.9f), -any(0.3f, 0.6f), -any(0.2f, 0.5f)};
        const Vec first{any(-32, -24), any(33.5f, 41.5f), 150}, second{any(-40, -32), any(24, 32), 150};
        Stage stage(Box({100, -100, 29}, {100, 100, 29}) + Leans(first, one) + Leans(second, two), 60);
        Person person;
        Vec last{any(10, 60), any(-60, -10), 58 + ON}, wish;
        person.SetDown(last);
        float held = 0, longest = 0;
        for (int k = 0; k < 1200; ++k)
        {
            if (k % 40 == 0) // To the crevice, and then every way in turn: he goes back when he wants to go that way.
            {
                const float to = k < 80 ? 5.5f : static_cast<float>(k / 40) * 0.7853982f;
                const float speed = random() % 2 ? RUN : WALK;
                wish = {std::sin(to) * speed, std::cos(to) * speed, 0};
            }
            const Vec now = person.Step(stage.scene.World(), Asks(wish), stage.Frame()).place;
            back += person.Now().goesBack;
            held += 1 / 60.0f;
            if (std::hypot(now.x - last.x, now.y - last.y, now.z - last.z) > 8)
            {
                held = 0;
                last = now;
            }
            longest = std::max(longest, held);
        }
        CHECK(longest < 6);
    }
    CHECK(back > 0); // And he says so.
}

TEST_CASE("Stairs whose steps are less deep than he is wide")
{
    const auto up = [](float high, float deep, float speed, int rate)
    {
        std::string stairs;
        for (int i = 1; i <= 7; ++i)
        {
            const float z = high * static_cast<float>(i), y = deep * static_cast<float>(i);
            stairs += Box({0, y + 900, z / 2}, {200, 900, z / 2});
        }
        return Walk(stairs, {0, -100, ON}, 4, rate, Ahead(speed));
    };
    for (int rate : RATES)
    {
        for (const Vec step : {Vec{10, 10, 0}, Vec{14, 20, 0}, Vec{22, 16, 0}, Vec{24, 12, 0}, Vec{28, 16, 0}})
        {
            const Track track = up(step.x, step.y, RUN, rate);
            CHECK(std::fabs(track.last.z - 7 * step.x - ON) < 0.1f);
            CHECK(track.highest.z < 7 * step.x + 10);
        }
        CHECK(up(28, 9, RUN, rate).last.z < 60); // Steeper than any stairs.
        CHECK(up(32, 24, RUN, rate).last.z < 10);
    }
}

TEST_CASE("What is long turns only as far as there is room, and goes on")
{
    Settings horse;
    horse.shape.radius = 40;
    horse.shape.ahead = 78;
    horse.shape.feet = 60;
    const std::string passage = Box({60, 0, 200}, {10, 900, 200}) + Box({-60, 0, 200}, {10, 900, 200});
    for (int rate : RATES)
    {
        Stage stage(passage, rate);
        Person person(horse);
        person.SetDown({0, 0, ON});
        Ask ask = Asks({0, 0, 0});
        ask.heading = 1.5f;
        while (stage.time < 1)
            person.Step(stage.scene.World(), ask, stage.Frame());
        CHECK(std::fabs(person.Now().heading) < 0.5f);
        CHECK(person.HasRoom(stage.scene.World(), person.Now().place, person.Now().heading));
        ask = Asks({0, 200, 0});
        while (stage.time < 3)
            person.Step(stage.scene.World(), ask, stage.Frame());
        CHECK(person.Now().place.y > 300);
        CHECK(std::fabs(person.Now().place.x) < 11);
    }
}

TEST_CASE("A loose thing under his feet does not take him along")
{
    for (int rate : RATES)
    {
        Stage stage("", rate);
        const JPH::BodyID thing = stage.scene.Add(Person::BodyForOthers(60, 20), 20, {0, 0, 0}, true);
        Person person;
        person.SetDown({0, 0, 20 + ON});
        person.Step(stage.scene.World(), {}, 0.01f);
        CHECK(person.Now().standsOn == thing);
        stage.scene.Move(thing, 20, {30, 0, 0});
        person.Step(stage.scene.World(), {}, stage.Frame());
        CHECK(std::fabs(person.Now().place.x) < 0.1f);
    }
}

TEST_CASE("Who wanders about gets through nothing and stuck nowhere")
{
    // Rough ground of small triangles, half of them facing down, with blocks, slopes and beams strewn over it.
    std::mt19937 random(11);
    const auto any = [&](float from, float to)
    { return from + (to - from) * static_cast<float>(random() % 65536) / 65536.0f; };
    for (int place = 0; place < 4; ++place)
    {
        float height[25][25];
        for (auto& row : height)
            for (float& z : row)
                z = any(0, 18);
        std::string text = "body rough still\n";
        const auto corner = [&](int x, int y)
        {
            return Number(static_cast<float>(x - 12) * 60) + Number(static_cast<float>(y - 12) * 60) +
                   Number(height[x][y]);
        };
        for (int x = 0; x < 24; ++x)
            for (int y = 0; y < 24; ++y)
            {
                const std::string a = corner(x, y), b = corner(x + 1, y), c = corner(x, y + 1),
                                  d = corner(x + 1, y + 1);
                text += "triangle 0 " + a + ((x + y) % 2 ? b + c : c + b) + "\ntriangle 0 " + d +
                        (x % 2 ? b + c : c + b) + "\n";
            }
        for (int i = 0; i < 30; ++i)
            text += Box({any(-650, 650), any(-650, 650), any(0, 150)}, {any(5, 120), any(5, 120), any(5, 80)},
                        i % 3 ? 0.0f : any(-60, 60));
        for (const Vec wall : {Vec{730, 0, 700}, Vec{-730, 0, 700}, Vec{0, 730, 700}, Vec{0, -730, 700}})
            text += Box(wall, wall.x != 0 ? Vec{20, 750, 800} : Vec{750, 20, 800});
        Stage stage(text, 60, false);
        std::vector<Vec> starts;
        const Person person;
        while (starts.size() < 10)
        {
            const Vec at{any(-600, 600), any(-600, 600), any(20, 300)};
            if (Person(person).HasRoom(stage.scene.World(), at))
                starts.push_back(at);
        }
        scene::Report report;
        for (std::uint32_t seed = 1; seed <= 60; ++seed)
            scene::Wander(stage.scene, starts, Settings(), seed, 10, report);
        for (const std::string& what : report.first)
            std::printf("  place %d, %s\n", place, what.c_str());
        CHECK(report.Good());
    }
}

namespace
{
// A lump with eight sides, broadest halfway up. As a hull, or only its skin of triangles, open below.
std::string Rock(bool hull, Vec foot, float radius, float height)
{
    const Vec rings[] = {{0.9f * radius, 0, 0}, {radius, 0, height / 2}, {0.6f * radius, 0, height}};
    const auto corner = [&](int ring, int i)
    {
        const float turn = (static_cast<float>(i) + 0.3f * static_cast<float>(ring)) * 0.7853982f;
        return Number(foot.x + rings[ring].x * std::cos(turn)) + Number(foot.y + rings[ring].x * std::sin(turn)) +
               Number(foot.z + rings[ring].z);
    };
    std::string text = "body rock still\n";
    if (hull)
    {
        text += "hull 1 0 24 ";
        for (int ring = 0; ring < 3; ++ring)
            for (int i = 0; i < 8; ++i)
                text += corner(ring, i);
        return text + "\n";
    }
    for (int i = 0; i < 8; ++i)
    {
        for (int ring = 0; ring < 2; ++ring)
        {
            text += "triangle 1 " + corner(ring, i) + corner(ring, i + 1) + corner(ring + 1, i) + "\n";
            text += "triangle 1 " + corner(ring, i + 1) + corner(ring + 1, i + 1) + corner(ring + 1, i) + "\n";
        }
        if (i > 0 && i < 7)
            text += "triangle 1 " + corner(2, 0) + corner(2, i) + corner(2, i + 1) + "\n";
    }
    return text;
}
} // namespace

TEST_CASE("Set down inside a rock he is let out, near to where he was")
{
    double letsOut = 0, after = 0;
    int times = 0, steps = 0, more = 0;
    for (const bool hull : {true, false})
        for (const Vec size : {Vec{60, 0, 90}, Vec{90, 0, 200}, Vec{200, 0, 300}})
            for (const float in : {-10.0f, 0.0f, 15.0f, 30.0f, 0.5f * size.x, 0.9f * size.x})
                for (int side = 0; side < 5; ++side)
                {
                    const float turn = static_cast<float>(side) * 1.3f, out = size.x - in;
                    const Vec from{out * std::sin(turn), out * std::cos(turn), side == 4 ? 30 : ON};
                    Stage stage(Rock(hull, {}, size.x, size.z), 60);
                    const World world = stage.scene.World();
                    Person person;
                    if (person.HasRoom(world, from))
                        continue; // Beside a flat side.
                    person.SetDown(from);
                    // Where room is hard to find he stands still for some steps.
                    const auto begin = std::chrono::steady_clock::now();
                    Vec now = person.Step(world, {}, 1.0f / 60).place;
                    int looks = 0;
                    for (; looks < 10 && !person.HasRoom(world, now); ++looks)
                    {
                        CHECK(now.x == from.x && now.y == from.y && now.z == from.z);
                        CHECK(!person.Now().mayJump);
                        CHECK(person.Now().speed.x == 0 && person.Now().speed.z == 0);
                        now = person.Step(world, {}, 1.0f / 60).place;
                    }
                    const auto then = std::chrono::steady_clock::now();
                    CHECK(looks < 10);
                    more += looks > 0;
                    // To the side, or on top of it, whichever is nearer.
                    const float went = std::hypot(now.x - from.x, now.y - from.y, now.z - from.z);
                    CHECK(went < std::min(in + 40, size.z - from.z + 15));
                    CHECK(person.Now().speed.z > -10 && person.Now().speed.z < 10);
                    const auto second = std::chrono::steady_clock::now();
                    for (int i = 0; i < 60; ++i)
                        person.Step(world, {}, 1.0f / 60);
                    after +=
                        std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - second).count();
                    letsOut += std::chrono::duration<double, std::micro>(then - begin).count();
                    ++times;
                    steps += 60;
                    CHECK(person.Now().state == State::Ground);
                    // And he goes wherever he wants.
                    for (int i = 0; i < 108; ++i)
                        person.Step(world, Asks({RUN * std::sin(turn), RUN * std::cos(turn), 0}), 1.0f / 60);
                    const Vec last = person.Now().place;
                    CHECK(std::hypot(last.x, last.y) > size.x + 100 && std::fabs(last.z - ON) < 0.1f);
                }
    CHECK(times > 100 && more > 0);
    std::printf("  let out of a rock in %.0f microseconds, and %.1f for a step after it\n", letsOut / times,
                after / steps);
}

TEST_CASE("He is not let out through a wall, a floor or a ceiling")
{
    // A room 200 deep and 160 high; its walls are 10 thick. The rock fills one end and reaches through the wall there.
    const std::string room = Box({0, 105, 80}, {200, 5, 80}) + Box({0, -105, 80}, {200, 5, 80}) +
                             Box({205, 0, 80}, {5, 110, 80}) + Box({-205, 0, 80}, {5, 110, 80}) +
                             Box({0, 0, 165}, {210, 110, 5});
    for (const bool hull : {true, false})
        for (const float y : {40.0f, 60.0f, 80.0f, 99.0f})
            for (const float x : {-60.0f, 0.0f, 40.0f})
            {
                Stage stage(room + Rock(hull, {0, 90, 0}, 80, 190), 60);
                const World world = stage.scene.World();
                Person person;
                person.SetDown({x, y, ON});
                for (int i = 0; i < 60; ++i)
                {
                    const Vec now = person.Step(world, {}, 1.0f / 60).place;
                    CHECK(std::fabs(now.y) < 100 && std::fabs(now.x) < 200 && now.z < 30 && now.z > ON - 0.1f);
                }
                CHECK(person.HasRoom(world, person.Now().place));
            }
}

TEST_CASE("Set down behind a wall or under the ground he comes back")
{
    // The skin of a room, seen only from within, with its floor at 0: x and y from -200 to 200, and 180 high.
    const auto quad = [](Vec a, Vec b, Vec c, Vec d)
    {
        const auto text = [](Vec v) { return Number(v.x) + Number(v.y) + Number(v.z); };
        return "triangle 0 " + text(a) + text(b) + text(c) + "\ntriangle 0 " + text(a) + text(c) + text(d) + "\n";
    };
    const float s = 200, h = 180;
    const std::string room =
        "body room still\n" + quad({-s, -s, 0}, {s, -s, 0}, {s, s, 0}, {-s, s, 0}) +
        quad({-s, -s, h}, {-s, s, h}, {s, s, h}, {s, -s, h}) + quad({-s, -s, 0}, {-s, s, 0}, {-s, s, h}, {-s, -s, h}) +
        quad({s, s, 0}, {s, -s, 0}, {s, -s, h}, {s, s, h}) + quad({-s, s, 0}, {s, s, 0}, {s, s, h}, {-s, s, h}) +
        quad({s, -s, 0}, {-s, -s, 0}, {-s, -s, h}, {s, -s, h});
    for (const Vec from : {Vec{205, 0, ON}, Vec{210, 50, 10}, Vec{0, -215, ON}, Vec{0, 0, -90}, Vec{100, 20, 110}})
    {
        Stage stage(room, 60, false);
        Person person;
        person.SetDown(from);
        for (int i = 0; i < 60; ++i)
            person.Step(stage.scene.World(), {}, 1.0f / 60);
        const Vec now = person.Now().place;
        CHECK(std::fabs(now.x) < 177 && std::fabs(now.y) < 177 && std::fabs(now.z - ON) < 0.1f);
        CHECK(std::hypot(now.x - from.x, now.y - from.y) < 45);
    }
}

TEST_CASE("Where there is room he is put to the unit")
{
    // Between two rocks, in a hut of triangles that all face in, and under a floor that faces down.
    const std::string rocks = Rock(false, {-90, 0, 0}, 60, 200) + Rock(true, {90, 0, 0}, 60, 200);
    std::string hut = "body hut still\n";
    const auto plate = [&](Vec a, Vec b, Vec c, Vec d)
    {
        const auto text = [](Vec v) { return Number(v.x) + Number(v.y) + Number(v.z); };
        hut += "triangle 0 " + text(a) + text(b) + text(c) + "\ntriangle 0 " + text(a) + text(c) + text(d) + "\n";
    };
    const float s = 120, h = 180;
    plate({-s, -s, 0}, {-s, s, 0}, {-s, s, h}, {-s, -s, h});
    plate({s, s, 0}, {s, -s, 0}, {s, -s, h}, {s, s, h});
    plate({-s, s, 0}, {s, s, 0}, {s, s, h}, {-s, s, h});
    plate({s, -s, 0}, {-s, -s, 0}, {-s, -s, h}, {s, -s, h});
    plate({-s, -s, h}, {-s, s, h}, {s, s, h}, {s, -s, h});
    std::string loft = "body loft still\n";
    std::swap(hut, loft);
    plate({-400, -400, 300}, {-400, 400, 300}, {400, 400, 300}, {400, -400, 300});
    std::swap(hut, loft);
    for (const std::string& place : {rocks, hut, loft})
    {
        Stage stage(place, 60);
        Person person;
        person.SetDown({1, 2, ON});
        const Vec now = person.Step(stage.scene.World(), {}, 1.0f / 60).place;
        CHECK(now.x == 1.0f && now.y == 2.0f);
        CHECK(std::fabs(now.z - ON) < 0.05f);
    }
}

TEST_CASE("Set down in the middle of a fall he falls on")
{
    for (int rate : RATES)
    {
        Stage stage("", rate);
        const World world = stage.scene.World();
        Person falls;
        falls.SetDown({0, 0, 1500}, false, 0, {0, 0, -1});
        CHECK(falls.Now().state == State::Air);
        while (falls.Now().place.z > 700)
            falls.Step(world, Asks({0, 100, 0}), 1.0f / 240);
        // As a saved game knows it.
        const float speed = std::sqrt(2 * 515.0f * (1500 - falls.Now().place.z));
        Person loaded;
        loaded.SetDown(falls.Now().place, false, 0, {0, 100, -speed});
        float hard[2] = {}, at[2] = {};
        for (int i = 0; i < 2; ++i)
        {
            Person& one = i == 0 ? falls : loaded;
            float time = 0;
            while (one.Now().state != State::Ground && time < 5)
            {
                const float frame = 1.0f / 240;
                hard[i] += one.Step(world, Asks({0, 100, 0}), frame).hardTime;
                time += frame;
            }
            at[i] = time;
            CHECK(std::fabs(one.Now().place.z - ON) < 0.1f);
        }
        CHECK(std::fabs(at[0] - at[1]) < 0.01f);
        // What was too fast before the game was saved is not known any more: 300 units of it.
        CHECK(hard[1] > 0.3f && hard[1] < hard[0]);
        CHECK(std::fabs(falls.Now().place.y - loaded.Now().place.y) < 2);

        Person up;
        up.SetDown({0, 0, ON}, false, 0, {0, 0, 260});
        float highest = 0;
        while (stage.time < 2)
            highest = std::max(highest, up.Step(world, {}, stage.Frame()).place.z);
        CHECK(std::fabs(highest - 260 * 260 / 1030.0f) < 8); // The top may lie between two frames.
        CHECK(up.Now().state == State::Ground);
    }
}

namespace
{
// Somebody who may walk on water, or not, and the water at a height.
struct OnWater
{
    OnWater(const std::string& place, int rate, float water, bool floor = false)
        : stage(place, rate, floor), surface(water)
    {
    }

    // What he does at least and at most is kept from here on.
    void Goes(Vec speed, float seconds, float jump = 0)
    {
        lowest = 1e9f;
        highest = -1e9f;
        fastest = furthest = hard = air = 0;
        for (stage.time = 0; stage.time < seconds;)
        {
            const Outcome was = person.Now();
            Ask ask = Asks(speed, jump);
            ask.onWater = walks;
            ask.surface = surface;
            const float feet = Feet();
            ask.swims = surface - feet > (was.swims ? 95.0f : 100.0f);
            const float frame = stage.Frame();
            const Outcome& now = person.Step(stage.scene.World(), ask, frame);
            jump = 0;
            lowest = std::min(lowest, Feet());
            highest = std::max(highest, Feet());
            fastest = std::max(fastest, std::fabs(Feet() - feet) / frame);
            furthest = std::max(furthest, std::hypot(now.place.x - was.place.x, now.place.y - was.place.y) / frame);
            hard += now.hardTime;
            air += now.state == State::Air ? frame : 0;
        }
    }
    float Feet() const { return person.Now().place.z - (person.Now().swims ? 97.0f : 0.0f); }
    bool Wet() const { return person.Now().state == State::Water; }

    Stage stage;
    Person person;
    float surface;
    bool walks = true;
    float lowest = 0, highest = 0, fastest = 0, furthest = 0, hard = 0, air = 0;
};
const std::string DEEP = Box({0, 0, -650}, {2000, 2000, 50});
} // namespace

TEST_CASE("Who walks on water goes over it from the shore and back without a halt")
{
    for (int rate : RATES)
        for (const float speed : {100.0f, 334.0f})
            for (const float up : {0.0f, 500.0f, -500.0f}) // Where he looks does not count.
            {
                // A beach of 20 degrees; the water stands at 150.
                OnWater he(Slope(20), rate, 150, true);
                const float slope = std::tan(20 * 3.14159265f / 180), shore = 145 / slope;
                he.person.SetDown({0, shore + 100, (shore + 100) * slope});
                he.Goes({0, -speed, up}, 300 / speed);
                CHECK(he.Wet() && !he.person.Now().swims && he.person.Now().mayJump);
                CHECK(std::fabs(he.Feet() - 145) < 0.1f && he.lowest > 144.9f);
                CHECK(he.person.Now().place.y < shore - 150);
                CHECK((he.air == 0.0f || speed > 200)); // At a run down a slope he leaves the ground a moment.
                he.Goes({0, 0, up}, 1);
                CHECK(he.furthest < 0.01f && std::fabs(he.Feet() - 145) < 0.1f);
                he.Goes({0, speed, up}, 0.2f);
                CHECK(std::fabs(he.furthest - speed) < 0.2f);
                he.Goes({0, speed, up}, 300 / speed);
                CHECK(he.person.Now().state == State::Ground && he.air == 0.0f);
                CHECK(he.person.Now().place.y > shore + 50);
            }
}

TEST_CASE("Who walks on water jumps from it as on land, and a fall ends on it without harm")
{
    for (int rate : RATES)
        for (const float speed : {0.0f, 334.0f})
        {
            const float land = Walk("", {0, 0, ON}, 2, rate, JumpsOnce(69, {0, speed, 0})).highest.z - ON;
            OnWater he(DEEP, rate, 0);
            he.person.SetDown({0, -500, -5});
            he.Goes({}, 0.5f);
            CHECK(he.Wet() && std::fabs(he.Feet() + 5) < 0.1f);
            he.Goes({0, speed, 0}, 1.5f, 69);
            CHECK(std::fabs(he.highest + 5 - land) < (rate ? 2.0f : 12.0f));
            CHECK(he.Wet() && he.lowest > -5.1f && std::fabs(he.Feet() + 5) < 0.1f);
        }
    for (int rate : RATES)
        for (const float high : {50.0f, 400.0f, 1500.0f})
        {
            OnWater he(DEEP, rate, 0);
            he.person.SetDown({0, 0, high}, false, 0, {0, 0, -1});
            he.Goes({0, 100, 0}, 4);
            CHECK(he.Wet() && he.hard == 0.0f && he.air > 0.2f);
            CHECK(he.lowest > -5.1f && std::fabs(he.Feet() + 5) < 0.1f);
        }
}

TEST_CASE("Who begins to walk on water comes up slowly, and sinks when it ends")
{
    for (int rate : RATES)
        for (const float speed : {0.0f, 150.0f})
        {
            // He swims with his feet at 97 and deeper. His feet make no leap.
            OnWater he(DEEP, rate, 0);
            he.walks = false;
            he.person.SetDown({0, -1200, -20}, true);
            he.Goes({}, 0.5f);
            CHECK(he.person.Now().swims && std::fabs(he.Feet() + 117) < 0.1f);
            he.walks = true;
            he.Goes({0, speed, 0}, 3);
            CHECK(he.Wet() && !he.person.Now().swims && !he.person.Now().mayJump);
            CHECK(std::fabs(he.Feet() + 117 - 17 * 3) < 2 && he.fastest < 17.1f);
            he.Goes({0, speed, 0}, 4.5f);
            CHECK(std::fabs(he.Feet() + 5) < 0.1f && he.highest < -4.9f && he.person.Now().mayJump);
            // It ends: he sinks and goes on as asked, until he swims.
            he.walks = false;
            he.Goes({0, speed, 0}, 3);
            CHECK(he.Wet() && !he.person.Now().swims && !he.person.Now().mayJump);
            CHECK(std::fabs(he.Feet() + 5 + 17 * 3) < 2 && he.fastest < 17.1f);
            CHECK(std::fabs(he.furthest - speed) < 0.2f);
            he.Goes({}, 4);
            CHECK(he.person.Now().swims && he.Feet() < -98 && he.Feet() > -106);
            // It begins and ends again while he is deep: he swims on from there, and is not set at the surface.
            he.Goes({0, 0, -100}, 0.3f);
            const float deep = he.Feet();
            CHECK(deep < -125);
            he.walks = true;
            he.Goes({}, 0.3f);
            CHECK(!he.person.Now().swims);
            he.walks = false;
            he.Goes({}, 0.3f);
            CHECK(he.person.Now().swims && he.Feet() < deep + 17 * 0.4f + 0.1f);
        }
}

TEST_CASE("Who walks on water meets what stands in it")
{
    for (int rate : RATES)
    {
        // A quay 20 high, a wall, and a bank that lies 60 deep.
        const std::string place = DEEP + Box({0, 400, -40}, {900, 100, 60}) + Box({700, 0, 0}, {10, 2000, 300}) +
                                  Box({0, -400, -110}, {900, 100, 50});
        OnWater he(place, rate, 0);
        he.person.SetDown({0, 0, -5});
        he.Goes({0, 200, 0}, 2);
        CHECK(he.person.Now().state == State::Ground && std::fabs(he.Feet() - 20 - ON) < 0.1f);
        he.Goes({0, -200, 0}, 2.5f);
        CHECK(he.Wet() && std::fabs(he.Feet() + 5) < 0.1f && he.lowest > -5.1f);
        he.Goes({300, 0, 0}, 4);
        CHECK(he.Wet() && std::fabs(he.person.Now().place.x - 666) < 1);
        // It begins while he stands on the bank under water: he comes up.
        OnWater under(place, rate, 0);
        under.walks = false;
        under.person.SetDown({0, -400, -60 + ON});
        under.Goes({}, 0.5f);
        CHECK(under.person.Now().state == State::Ground);
        under.walks = true;
        under.Goes({}, 2);
        CHECK(under.Wet() && under.Feet() < -20 && under.fastest < 17.1f);
        under.Goes({}, 3);
        CHECK(std::fabs(under.Feet() + 5) < 0.1f);
        // It ends there: he sinks to the bank, and stands.
        under.walks = false;
        under.Goes({}, 5);
        CHECK(under.person.Now().state == State::Ground && std::fabs(under.Feet() + 60 - ON) < 0.1f);
        CHECK(under.fastest < 17.1f && under.hard == 0.0f);
    }
}

TEST_CASE("On land water walking changes nothing, and over the edge of the water he falls")
{
    for (int rate : RATES)
    {
        const std::string place = Box({0, 300, 10}, {900, 100, 10}) + Slope(20);
        OnWater with(place, rate, -5000, true), without(place, rate, -5000, true);
        without.walks = false;
        for (OnWater* he : {&with, &without})
        {
            he->person.SetDown({0, -200, ON});
            he->Goes({30, 200, 0}, 2);
            he->Goes({30, 200, 0}, 2, 69);
        }
        const Vec a = with.person.Now().place, b = without.person.Now().place;
        CHECK(a.x == b.x && a.y == b.y && a.z == b.z);
        // The water ends, as at the top of a fall of water: from there on it is 300 lower.
        OnWater he(DEEP, rate, 0);
        he.person.SetDown({0, 0, -5});
        he.Goes({0, 200, 0}, 1);
        he.surface = -300;
        he.Goes({0, 200, 0}, 3);
        CHECK(he.air > 0.5f && he.Wet() && std::fabs(he.Feet() + 305) < 0.1f && he.hard == 0.0f);
    }
}

TEST_CASE("Near the surface he jumps out of the water")
{
    for (int rate : RATES)
    {
        // A bank as high as the water, 400 deep before it.
        Stage stage(Box({0, 0, -450}, {900, 2000, 50}) + Box({0, 600, -200}, {900, 400, 200}), rate, false);
        Person person;
        person.SetDown({0, 100, -5}, true);
        int begins = 0;
        const auto goes = [&](Vec speed, float jump, float seconds)
        {
            for (stage.time = 0; stage.time < seconds;)
            {
                const Outcome was = person.Now();
                const bool in = was.state == State::Water;
                Ask ask = Asks(speed, jump);
                ask.surface = 0;
                ask.swims = -(was.place.z - (in ? 97.0f : 0.0f)) > (in ? 95.0f : 100.0f);
                begins += person.Step(stage.scene.World(), ask, stage.Frame()).state == State::JumpBegins;
                jump = 0;
            }
        };
        goes({0, 200, 0}, 0, 1.5f);
        CHECK(std::fabs(person.Now().place.y - 176) < 2 && person.Now().state == State::Water);
        CHECK(person.Now().mayJump);
        // Too low: he falls back, and swims.
        goes({0, 200, 0}, 40, 2);
        CHECK(begins == 1 && person.Now().state == State::Water && person.Now().place.y < 180);
        // Too deep.
        goes({0, 0, -100}, 0, 1);
        CHECK(!person.Now().mayJump);
        goes({0, 200, 0}, 114, 1);
        CHECK(begins == 1 && person.Now().state == State::Water);
        goes({0, 0, 100}, 0, 0.9f);
        CHECK(person.Now().mayJump);
        goes({0, 200, 0}, 114, 2);
        CHECK(begins == 2 && person.Now().state == State::Ground);
        CHECK(person.Now().place.y > 200 && std::fabs(person.Now().place.z - ON) < 0.1f);
    }
}

TEST_CASE("Nothing around him is no reason to fail")
{
    septim::jolt::Start();
    scene::Scene scene;
    std::istringstream text("");
    CHECK(scene.Read(text, "made up").empty());
    Person person;
    person.SetDown({1, 2, 3});
    CHECK(person.Step(scene.World(), {}, 0).place.z == 3.0f);
    for (int i = 0; i < 60; ++i)
        person.Step(scene.World(), {}, 1.0f / 60);
    CHECK(person.Now().state == State::Air);
    CHECK(!person.Now().mayJump);
    CHECK(person.Now().place.z < -240);
    std::istringstream wrong("body a still\nbox 1 2 3\n");
    CHECK(!scene.Read(wrong, "made up").empty());
}

namespace
{
float Dot(const Vec& a, const Vec& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

// Somebody who swims at an even depth where the water stands at 0, and is asked nothing up or down.
struct Swimmer
{
    Swimmer(const std::string& place, int rate, Vec at) : stage(place, rate, false), start(at)
    {
        person.SetDown(at, true);
    }

    // `way` is where he wants. `still` is the longest time that he stayed within 2 of a place.
    void Goes(Vec way, float seconds)
    {
        float waits = 0;
        Vec stays = At();
        for (stage.time = 0; stage.time < seconds;)
        {
            const Outcome was = person.Now();
            Ask ask = Asks(way);
            ask.surface = 0;
            const float feet = was.place.z - (was.swims ? 97.0f : 0.0f);
            ask.swims = -feet > (was.swims ? 95.0f : 100.0f);
            const float frame = stage.Frame();
            const Outcome& now = person.Step(stage.scene.World(), ask, frame);
            dry = dry || now.state != State::Water;
            highest = std::max(highest, now.place.z);
            lowest = std::min(lowest, now.place.z);
            const Vec gone = Plus(now.place, was.place, -1);
            const float came = std::sqrt(gone.x * gone.x + gone.y * gone.y + gone.z * gone.z);
            fastest = std::max(fastest, came / frame);
            // Back over more than a tenth of a unit, right after he went there.
            shakes += Dot(gone, last) < 0 && came > 0.1f && std::sqrt(Dot(last, last)) > 0.1f;
            last = gone;
            const Vec off = Plus(now.place, stays, -1);
            const bool moves = std::sqrt(off.x * off.x + off.y * off.y + off.z * off.z) > 2;
            waits = moves ? 0 : waits + frame;
            stays = moves ? now.place : stays;
            still = std::max(still, waits);
            // To the right of the line on which he began.
            const Vec from = Plus(now.place, start, -1);
            aside = std::max(aside, std::fabs(from.x * way.y - from.y * way.x) / std::hypot(way.x, way.y));
        }
    }
    Vec At() const { return person.Now().place; }

    Stage stage;
    Person person;
    Vec start;
    float highest = -1e9f, lowest = 1e9f, still = 0, aside = 0, fastest = 0;
    int shakes = 0;
    Vec last;         // How far he came in the last frame.
    bool dry = false; // He was out of the water.
};

// The bottom lies 480 deep.
const std::string BOTTOM = Box({0, 0, -530}, {3000, 3000, 50});

// A rounded rock of triangles on it, steeper the larger `round` is: with 2 it is half an egg.
std::string Boulder(float radius, float height, float round, Vec middle = {})
{
    constexpr int AROUND = 28, UP = 14;
    std::string text = "body boulder still\n";
    const auto point = [&](int up, int around)
    {
        const float a = 6.2831853f * static_cast<float>(around % AROUND) / AROUND;
        const float b = 1.5707963f * static_cast<float>(up) / UP;
        const float out = radius * std::pow(std::max(0.0f, std::cos(b)), 2 / round);
        // Not quite round, as in nature. Nowhere does it hang over.
        const float bent = 1 + 0.06f * std::sin(3 * a + 1) + 0.03f * std::sin(5 * a);
        return Number(middle.x + out * bent * std::sin(a)) + Number(middle.y + out * bent * std::cos(a)) +
               Number(middle.z - 480 + height * std::pow(std::sin(b), 2 / round));
    };
    for (int up = 0; up < UP; ++up)
        for (int around = 0; around < AROUND; ++around)
        {
            text += "triangle 1 " + point(up, around) + point(up, around + 1) + point(up + 1, around) + "\n";
            if (up + 1 < UP)
                text +=
                    "triangle 1 " + point(up, around + 1) + point(up + 1, around + 1) + point(up + 1, around) + "\n";
        }
    return text;
}
} // namespace

TEST_CASE("A swimmer comes over a rounded rock, however steep it is")
{
    const std::string place = BOTTOM + Boulder(250, 320, 2.5f);
    for (int rate : RATES)
        for (float degrees : {0.0f, 5.0f, -5.0f, 40.0f})
            for (float line : {0.0f, 16.0f, 24.0f, 36.0f, 52.0f})
            {
                const float turned = degrees * 3.14159265f / 180, s = std::sin(turned), c = std::cos(turned);
                Swimmer he(place, rate, {line * c - 400 * s, -line * s - 400 * c, -240});
                he.Goes({120 * s, 120 * c, 0}, 7.5f);
                CHECK(he.At().x * s + he.At().y * c > 250);
                CHECK(he.highest > -120 && he.highest < -60);
                // He nearly keeps his line, unless the rock stands aslant to him.
                CHECK(he.aside < (degrees < 40 ? 45.0f : 70.0f) && he.still < 0.35f && !he.dry);
                CHECK(he.shakes < 4);
                // After the rock he keeps his height.
                CHECK(std::fabs(he.At().z - he.highest) < 0.1f);
            }
}

TEST_CASE("Nowhere does a rock hold up who swims")
{
    // Steeper and smaller ones, on lines on which he does not always come over it.
    for (int rate : RATES)
        for (const Vec& size : {Vec{150, 320, 2}, Vec{150, 320, 3}, Vec{110, 320, 4}})
        {
            const std::string place = BOTTOM + Boulder(size.x, size.y, size.z);
            for (float line : {-36.0f, 0.0f, 16.0f, 24.0f, 36.0f, 52.0f})
            {
                Swimmer he(place, rate, {line, -300, -240});
                he.Goes({0, 120, 0}, 6);
                CHECK(he.still < 0.6f && he.At().y > -size.x && !he.dry);
                CHECK(he.highest > -238 && he.lowest > -240.1f);
            }
        }
}

TEST_CASE("At an upright wall a swimmer stops, or goes along it at his height")
{
    const std::string place = BOTTOM + Box({0, 300, -240}, {900, 100, 240});
    for (int rate : RATES)
        for (float degrees : {0.0f, 5.0f, 40.0f})
        {
            const float turned = degrees * 3.14159265f / 180;
            Swimmer he(place, rate, {0, 0, -240});
            he.Goes({120 * std::sin(turned), 120 * std::cos(turned), 0}, 4);
            CHECK(std::fabs(he.At().y - 176) < 0.7f && std::fabs(he.At().z + 240) < 0.1f);
            CHECK(std::fabs(he.At().x - 120 * std::sin(turned) * he.stage.time) < 1);
        }
}

TEST_CASE("A steep rock does not take a swimmer out of the water")
{
    // It ends 120 over the water.
    const std::string place = BOTTOM + Boulder(200, 600, 2.5f);
    for (int rate : RATES)
        for (float line : {0.0f, 24.0f, 52.0f, 120.0f})
        {
            Swimmer he(place, rate, {line, -320, -120});
            he.Goes({0, 120, 0}, 8);
            CHECK(!he.dry && he.highest < -4.9f);
        }
}

TEST_CASE("What hangs over turns a swimmer down, and a steep bottom takes him down along it")
{
    for (int rate : RATES)
    {
        // A wall whose top leans 30 degrees towards him.
        Swimmer under(BOTTOM + Box({0, 200, -200}, {900, 50, 400}, 30), rate, {0, -150, -150});
        under.Goes({0, 120, 0}, 3);
        CHECK(under.lowest < -200 && under.highest < -149.9f && under.still < 0.35f);
        Swimmer down(BOTTOM + Box({0, 200, -300}, {900, 50, 400}, -30), rate, {0, 100, -150});
        const Vec from = down.At();
        down.Goes({0, 0, -120}, 6);
        CHECK(std::fabs(down.At().z - (-480 + ON + 97)) < 1 && down.At().y < from.y - 50);
    }
}

TEST_CASE("A walker still climbs no steep rock")
{
    const std::string place = Boulder(150, 320, 3, {0, 0, 480});
    for (int rate : RATES)
        for (float line : {0.0f, 24.0f, 52.0f})
            CHECK(Walk(place, {line, -300, ON}, 5, rate, Ahead(120)).highest.z < 30);
}

TEST_CASE("A swimmer does not climb over somebody, but may swim up beside him")
{
    for (int rate : RATES)
        for (const bool rises : {false, true})
        {
            Stage stage(BOTTOM, rate, false);
            Person person;
            person.SetDown({0, -150, -240}, true);
            const float feet = -240 - 97;
            const JPH::BodyID one = stage.scene.Add(Person::BodyForOthers(20, TALL), TALL, {0, 0, feet});
            Known known;
            known.who = {{one, Meets::Stands}};
            World world = stage.scene.World();
            world.others = &known;
            while (stage.time < 4)
            {
                Ask ask = Asks({0, 120, rises ? 30.0f : 0.0f});
                ask.swims = true;
                person.Step(world, ask, stage.Frame());
            }
            const Vec at = person.Now().place;
            CHECK(std::fabs(at.z - (rises ? -240 + 30 * stage.time : -240)) < 0.5f);
            CHECK(rises || at.y < -40);
        }
}
