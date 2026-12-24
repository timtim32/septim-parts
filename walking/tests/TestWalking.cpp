// Made-up places, each walked through at an even 30, 60 and 144 frames a second and at uneven frames.
#include "Check.h"
#include "Scene.h"

#include <Jolt/Physics/Body/BodyFilter.h>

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
           Settings settings = Settings())
{
    static const bool started = (scene::StartJolt(), true);
    CHECK(started);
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

TEST_CASE("From ground that is too steep he jumps only when the settings say so")
{
    const float z = 200 * std::tan(55 * 3.14159265f / 180);
    Settings settings;
    for (int rate : RATES)
    {
        CHECK(Walk(Slope(55), {0, 200, z + 5}, 1, rate, JumpsOnce(69, {}), settings).highest.z < z + 6);
        settings.jumpsFromSteepGround = true;
        CHECK(Walk(Slope(55), {0, 200, z + 5}, 1, rate, JumpsOnce(69, {}), settings).highest.z > z + 40);
        settings.jumpsFromSteepGround = false;
    }
}

TEST_CASE("A world in other units gives the same")
{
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
        static const bool started = (scene::StartJolt(), true);
        CHECK(started);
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

TEST_CASE("Nothing around him is no reason to fail")
{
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
