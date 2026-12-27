// Somebody who is saved as bytes and given back goes on to the last bit.
#include "Check.h"
#include "Scene.h"
#include "septim/jolt/Start.h"

#include <cmath>
#include <random>
#include <sstream>

using namespace septim::walking;

namespace
{
using Bytes = std::vector<std::uint8_t>;
Bytes Saved(const Person& person)
{
    Bytes bytes;
    person.Save(bytes);
    return bytes;
}

std::string Line(const char* what, std::initializer_list<float> numbers)
{
    std::string text = what;
    for (const float number : numbers)
        text += " " + std::to_string(number);
    return text + "\n";
}

// Something of everything: stairs, a slope too steep, a crevice between leaning sides, a pit, a floor that turns and a
// lift, a door, a pole that gives way, and water in one corner.
struct Place
{
    Place()
    {
        septim::jolt::Start();
        std::string text = "body floor still\n" + Line("box 1", {0, 0, -50, 900, 900, 50, 0, 0, 0, 1});
        for (int i = 0; i < 8; ++i)
        {
            const float up = 12 * static_cast<float>(i + 1);
            text += Line("box 1", {-300, 100 + 14 * static_cast<float>(i), up / 2, 80, 7, up / 2, 0, 0, 0, 1});
        }
        text += Line("box 1", {250, 300, 40, 150, 100, 50, std::sin(0.5f), 0, 0, std::cos(0.5f)});
        text += Line("box 1", {-60, -300, 80, 60, 10, 120, std::sin(0.2f), 0, 0, std::cos(0.2f)});
        text += Line("box 1", {-60, -240, 80, 60, 10, 120, std::sin(-0.15f), 0, 0, std::cos(-0.15f)});
        for (const float side : {-1.0f, 1.0f})
        {
            text += Line("box 1", {side * 600, 0, 100, 20, 620, 100, 0, 0, 0, 1});
            text += Line("box 1", {0, side * 600, 100, 620, 20, 100, 0, 0, 0, 1});
        }
        text +=
            "body turns moves STATIC made-up 100 -100 0 0 0 0 1\n" + Line("box 1", {0, 0, 4, 90, 90, 4, 0, 0, 0, 1});
        text += "body lift moves STATIC made-up 300 -200 0 0 0 0 1\n" + Line("box 1", {0, 0, 2, 60, 60, 2, 0, 0, 0, 1});
        text += "body door moves STATIC made-up 0 150 0 0 0 0 1\n" + Line("box 1", {60, 0, 80, 60, 5, 80, 0, 0, 0, 1});
        std::istringstream in(text);
        CHECK(scene.Read(in, "made up").empty());
    }
    void Go(int step)
    {
        const float t = static_cast<float>(step) / 60;
        const auto put = [&](const char* name, Vec at, float turned)
        {
            const float place[3] = {at.x, at.y, at.z};
            const float turn[4] = {0, 0, std::sin(turned / 2), std::cos(turned / 2)};
            scene.Place(name, place, turn);
        };
        put("turns", {100, -100, 0}, t * 0.8f);
        put("lift", {300, -200, 50 - 50 * std::cos(t)}, 0);
        put("door", {0, 150, 0}, 0.8f + 0.8f * std::sin(t * 1.5f));
    }
    scene::Scene scene;
};
} // namespace

TEST_CASE("somebody who is given back goes on to the last bit, wherever he is and whatever he does")
{
    std::vector<Settings> all(2);
    all[1].shape = Shape::Of(30, 160); // A horse, about.
    all[1].leans = true;
    int air = 0, water = 0, inside = 0, held = 0;
    for (unsigned seed = 0; seed < 40; ++seed)
    {
        std::mt19937 random(seed);
        const auto any = [&](float from, float to)
        { return from + (to - from) * static_cast<float>(random() % 65536) / 65536.0f; };
        Place place;
        const Settings& his = all[seed % 5 == 0];
        Person one(his), other(his);
        one.SetDown({any(-500, 500), any(-500, 500), any(-3, 150)});
        Ask ask;
        int apart = 0;
        for (int step = 0; step < 1500; ++step)
        {
            place.Go(step);
            if (step % 50 == 0)
            {
                ask = {};
                ask.heading = any(0, 6.2831853f);
                const float speeds[] = {0, 110, 330, 330};
                const float speed = speeds[random() % 4];
                ask.speed = {speed * std::sin(ask.heading), speed * std::cos(ask.heading), 0};
                ask.afterBody = random() % 12 == 0;
            }
            const bool isNew = random() % 200 == 0;
            if (isNew) // Often in something.
                one.SetDown({any(-560, 560), any(-560, 560), any(-3, 150)});
            const Vec at = one.Now().place;
            ask.surface = 130;
            ask.swims = at.x < -200 && at.y < -200 && at.z < 130 - 90;
            ask.onWater = !ask.swims && at.x < -200 && at.y > 200;
            ask.jump = one.Now().mayJump && random() % 40 == 0 ? any(60, 160) : 0;
            ask.knockTime = random() % 200 == 0 ? 0.3f : 0;
            ask.knock = {any(-300, 300), any(-300, 300), any(0, 100)};
            ask.push = random() % 100 == 0 ? Vec{any(-100, 100), any(-100, 100), 0} : Vec{};
            if (isNew || random() % 20 == 0)
            {
                air += one.Now().state == State::Air ? 1 : 0;
                water += one.Now().swims ? 1 : 0;
                inside += one.HasRoom(place.scene.World(), at, one.Now().heading) ? 0 : 1;
                held += std::hypot(one.Now().speed.x, one.Now().speed.y) < 5 && ask.speed.x != 0 ? 1 : 0;
                const Bytes bytes = Saved(one);
                std::string wrong = "?";
                CHECK(other.Restore(bytes.data(), bytes.size(), &wrong));
                CHECK_EQ(wrong, "");
            }
            const float frame = step % 3 == 0 ? 1.0f / 40 : 1.0f / 60;
            one.Step(place.scene.World(), ask, frame);
            other.Step(place.scene.World(), ask, frame);
            if (step >= 100)
                apart += Saved(one) == Saved(other) ? 0 : 1;
            else
                other = one;
        }
        CHECK_EQ(apart, 0);
    }
    std::printf("saved in the air %d times, in water %d, in something %d, held %d\n", air, water, inside, held);
    CHECK(air > 50 && water > 50 && inside > 20 && held > 20);
}

TEST_CASE("bytes of somebody else, damaged or cut off are refused, and he stays who he was")
{
    Place place;
    Person one;
    one.SetDown({0, 0, 0});
    Ask ask;
    ask.speed = {0, 300, 0};
    for (int i = 0; i < 30; ++i)
        one.Step(place.scene.World(), ask, 1.0f / 60);
    const Bytes good = Saved(one);
    one.Step(place.scene.World(), ask, 1.0f / 60);
    const Bytes now = Saved(one);
    const auto refused = [&](const Bytes& bytes)
    {
        std::string wrong;
        return !one.Restore(bytes.data(), bytes.size(), &wrong) && !wrong.empty() && Saved(one) == now;
    };
    for (std::size_t i = 0; i < good.size(); ++i)
    {
        Bytes bad = good;
        bad[i] ^= 4;
        CHECK(refused(bad));
        CHECK(refused(Bytes(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(i))));
    }
    Settings small;
    small.shape.radius = 15;
    CHECK(refused(Saved(Person(small))));
    CHECK(one.Restore(good.data(), good.size()));
    CHECK(Saved(one) == good);
}
