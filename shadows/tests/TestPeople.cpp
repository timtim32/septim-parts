// Who has a shadow and where his lamp stands. The numbers that are expected are those of "The shadow of a person" in
// BEHAVIOUR.md.
#include "Check.h"
#include "septim/shadows/People.h"

#include <cmath>
#include <cstdio>
#include <vector>

using namespace septim::shadows;

namespace
{
constexpr float DEGREE = 3.14159265f / 180;

bool Near(float a, float b, float room)
{
    if (std::fabs(a - b) <= room)
        return true;
    std::printf("  got %g, not %g\n", static_cast<double>(a), static_cast<double>(b));
    return false;
}

// Somebody of the usual size, with his feet at a place.
Person Somebody(std::uint64_t id, float x, float y, float z = 0)
{
    return {id, {x, y, z + 64}, {20, 20, 65}, 0, false, true};
}
Around Outside(float heading, float up, float light = 3)
{
    Around a{};
    a.toSun[0] = std::sin(heading * DEGREE) * std::cos(up * DEGREE);
    a.toSun[1] = std::cos(heading * DEGREE) * std::cos(up * DEGREE);
    a.toSun[2] = std::sin(up * DEGREE);
    for (float& part : a.sunColour)
        part = light / 3;
    return a;
}
float Heading(const float* way)
{
    const float h = std::atan2(way[0], way[1]) / DEGREE;
    return h < 0 ? h + 360 : h;
}
float Height(const float* way) { return std::asin(way[2]) / DEGREE; }

// What the rule leaves of the light at a place that he hides, in clear air.
float Left(const Thrown& t, float x, float y, float z)
{
    const float way[3] = {x - t.lamp[0], y - t.lamp[1], z - t.lamp[2]};
    const float far = way[0] * way[0] + way[1] * way[1] + way[2] * way[2];
    return 1 - t.strength * std::fmax(1 - far / (t.reach * t.reach), 0.0f);
}
Thrown One(const Person& person, const Around& around)
{
    Throwers throwers;
    Thrown to[MOST_SLOTS]{};
    CHECK(throwers.Choose(&person, 1, around, 2, 1, to) == 1u);
    return to[0];
}
} // namespace

TEST_CASE("people: the lamp of somebody outdoors, and what it leaves of the light")
{
    // The market at noon and at 17 h, one woman.
    const Person woman = Somebody(1, 32344, 69757, 3511);
    Around around = Outside(113, 62);
    around.eye[0] = 32257, around.eye[1] = 69578, around.eye[2] = 3931;
    Thrown t = One(woman, around);
    CHECK(Near(t.away, 162.5f, 0.01f));
    CHECK(Near(t.reach, 487.5f, 0.01f));
    CHECK(Near(Left(t, 32325, 69762, 3514), 0.531f, 0.02f));
    CHECK(Near(Left(t, 32270, 69774, 3514), 0.567f, 0.02f));

    around = Outside(264, 12, 2.25f); // 0.9 of the light. A low sun: the lamp stays at 37 degrees.
    around.eye[0] = 32257, around.eye[1] = 69578, around.eye[2] = 3931;
    t = One(woman, around);
    CHECK(Near(Height(PullOn(woman, around).way), 36.9f, 1.0f));
    CHECK(Near(Heading(PullOn(woman, around).way), 264, 0.1f));
    CHECK(Near(Left(t, 32379, 69759, 3514), 0.581f, 0.02f));
    CHECK(Near(Left(t, 32438, 69753, 3514), 0.630f, 0.02f));
    CHECK(Near(Left(t, 32508, 69759, 3514), 0.715f, 0.02f));
    CHECK(Near(Left(t, 32598, 69786, 3514), 0.843f, 0.02f));
}

TEST_CASE("people: lamps pull, by how near they are")
{
    // An inn with three lamps. The light of the room goes to the east and is black.
    const Person keeper = Somebody(1, 119, -438, -190);
    const PullingLamp lamps[] = {{{58, -461, 7}, 350, {1, 0.8f, 0.5f}},
                                 {{278, -610, 78}, 384, {1, 0.8f, 0.5f}},
                                 {{135, -123, -36}, 300, {1, 0.8f, 0.5f}}};
    Around around{};
    around.eye[0] = 119, around.eye[1] = -548, around.eye[2] = 50;
    around.toSun[0] = -1;
    around.lamps = lamps;
    around.lampCount = 3;
    const Pull pull = PullOn(keeper, around);
    CHECK(Near(Heading(pull.way) - 180, 78, 0.5f)); // So the shadow goes there.
    PullingLamp dark[3] = {lamps[0], lamps[1], lamps[2]};
    for (PullingLamp& lamp : dark)
        for (float& part : lamp.colour)
            part /= 3;
    around.lamps = dark;
    const Thrown t = One(keeper, around);
    CHECK(Near(Left(t, 157, -438, -190), 0.620f, 0.05f));
    CHECK(Near(Left(t, 220, -423, -190), 0.642f, 0.05f));
    CHECK(Near(Left(t, 260, -420, -166), 0.698f, 0.05f));

    // Too far away to pull; and one that he stands in pulls wholly.
    const PullingLamp far = {{119, 400, 0}, 300, {9, 9, 9}}, close = {{119, -438, -60}, 300, {0.7f, 0.7f, 0.7f}};
    around.lamps = &far;
    around.lampCount = 1;
    CHECK(PullOn(keeper, around).way[0] < -0.7f);
    CHECK_EQ(PullOn(keeper, around).counts, 0.8f);
    around.lamps = &close;
    CHECK(Near(PullOn(keeper, around).way[2], 1, 0.001f));
    CHECK(Near(PullOn(keeper, around).counts, 0.84f, 0.01f));
}

TEST_CASE("people: how much the light counts is kept between 0.8 and 1")
{
    const Person p = Somebody(1, 0, 0);
    CHECK_EQ(PullOn(p, Outside(90, 60, 0)).counts, 0.8f);
    CHECK(Near(PullOn(p, Outside(90, 60, 2.25f)).counts, 0.9f, 1e-5f));
    CHECK_EQ(PullOn(p, Outside(90, 60, 7)).counts, 1.0f);
}

TEST_CASE("people: the sun goes down and the lamp does not")
{
    const Person p = Somebody(1, 0, 0);
    // Along the shadow of a low sun: what is lost at the feet and further away, by night light.
    const Thrown low = One(p, Outside(270, 3, 1));
    const float places[][2] = {{0, 0.38f}, {112, 0.32f}, {177, 0.25f}, {245, 0.16f}, {320, 0.02f}};
    for (const auto& place : places)
        CHECK(Near(1 - Left(low, place[0], 0, 0), place[1], 0.03f));
    for (float up = 80; up > -20; up -= 1)
    {
        const Thrown t = One(p, Outside(270, up));
        const float way[3] = {-t.toMiddle[0], -t.toMiddle[1], -t.toMiddle[2]};
        CHECK(Height(way) > 36.8f);
        CHECK(up < 49 || Near(Height(way), up, 0.1f));
        CHECK(t.strength > 0.58f);
    }
}

TEST_CASE("people: it ends by the way from the eye to the lamp")
{
    Around around = Outside(113, 62);
    const float heights[][2] = {{1300, 0.46f}, {1400, 0.41f}, {1450, 0.29f}, {1500, 0.18f}, {1550, 0.06f}, {1600, 0}};
    for (const auto& h : heights)
    {
        around.eye[2] = h[0];
        CHECK(Near(1 - Left(One(Somebody(1, 0, 0), around), 0, 0, 0), h[1], 0.05f));
    }
    CHECK_EQ(LeftAt(65, 1175), 1.0f);
    CHECK_EQ(LeftAt(65, 1275), 0.5f);
    CHECK_EQ(LeftAt(65, 1375), 0.0f);
}

TEST_CASE("people: small and large")
{
    Person rat = {1, {0, 0, 8}, {8, 20, 8}, 0, false, true}, giant = {2, {0, 0, 300}, {100, 100, 300}, 0, false, true};
    const Thrown small = One(rat, Outside(90, 60)), large = One(giant, Outside(90, 60));
    CHECK(Near(small.away, 50, 0.01f));
    CHECK(Near(small.reach, 150, 0.01f));
    CHECK_EQ(large.away, 640.0f);
    CHECK(Near(large.reach, 2250, 0.1f));
    CHECK(large.round < large.away);
}

TEST_CASE("people: as many as the player asks for, the player first and then who is nearest to him")
{
    std::vector<Person> people;
    for (std::uint64_t i = 0; i < 30; ++i)
        people.push_back(Somebody(i, 50 * static_cast<float>((i * 7) % 30 + 1), 0)); // 7 of 30 meets each place once.
    people[4].throws = false;  // The nearest but one of them all, at 1450, and not at all near.
    people[13].throws = false; // At 100, and invisible.
    Around around = Outside(90, 60);
    Throwers throwers;
    Thrown to[MOST_SLOTS];
    CHECK(throwers.Choose(people.data(), people.size(), around, 2, 1, to) == 2u);
    CHECK_EQ(to[0].id, 0u);  // At 50.
    CHECK_EQ(to[1].id, 26u); // At 150.
    CHECK(to[0].strength > 0.58f && to[1].strength > 0.58f);

    CHECK(throwers.Choose(people.data(), people.size(), around, 0, 0.01f, to) == 0u);

    CHECK(throwers.Choose(people.data(), people.size(), around, 10, 1, to) == 10u);
    std::uint32_t slots = 0;
    for (int i = 0; i < 10; ++i)
    {
        CHECK(to[i].strength > 0);
        CHECK(i == 0 || people[to[i].person].middle[0] > people[to[i - 1].person].middle[0]);
        CHECK_EQ(people[to[i].person].id, to[i].id);
        slots |= 1u << to[i].slot;
    }
    int different = 0;
    for (; slots; slots &= slots - 1)
        ++different;
    CHECK_EQ(different, 10);
    CHECK(throwers.Choose(people.data(), people.size(), around, 99, 1, to) == 10u);

    people[20].player = true; // He stands far away from what counts as the player here.
    throwers.Choose(people.data(), people.size(), around, 1, 1, to);
    CHECK_EQ(to[0].id, 20u);
    CHECK(throwers.Choose(nullptr, 0, around, 2, 1, to) == 0u);
}

TEST_CASE("people: a shadow comes in a second and goes in a second")
{
    Person people[] = {Somebody(1, 100, 0), Somebody(2, 200, 0)};
    const Around around = Outside(90, 60);
    Throwers throwers;
    Thrown to[MOST_SLOTS];
    float last = 0;
    for (int i = 1; i <= 10; ++i)
    {
        CHECK(throwers.Choose(people, 2, around, 1, 0.1f, to) == 1u);
        CHECK(Near(to[0].strength - last, 0.059f, 1e-4f));
        last = to[0].strength;
    }
    const std::uint32_t slot = to[0].slot;
    people[1].middle[0] = 20; // Now he is nearer.
    for (int i = 1; i <= 9; ++i)
    {
        CHECK(throwers.Choose(people, 2, around, 1, 0.1f, to) == 2u);
        CHECK_EQ(to[0].id, 2u);
        CHECK_EQ(to[1].id, 1u);
        CHECK_EQ(to[1].slot, slot);
        CHECK(to[0].slot != slot);
        CHECK(Near(to[0].strength + to[1].strength, 0.59f, 1e-4f));
    }
    throwers.Choose(people, 2, around, 1, 0.1f, to);
    CHECK(throwers.Choose(people, 2, around, 1, 0.1f, to) == 1u);
    // Gone from the world: at once.
    CHECK(throwers.Choose(people, 1, around, 1, 0.1f, to) == 1u);
    CHECK_EQ(to[0].id, 1u);
}

TEST_CASE("people: two who stand as far do not take turns")
{
    Person people[] = {Somebody(1, 100, 0), Somebody(2, 0, 100)};
    const Around around = Outside(90, 60);
    Throwers throwers;
    Thrown to[MOST_SLOTS];
    throwers.Choose(people, 2, around, 1, 1, to);
    const std::uint64_t id = to[0].id;
    for (int i = 0; i < 50; ++i)
    {
        people[0].middle[0] = i % 2 ? 98.0f : 102.0f;
        CHECK(throwers.Choose(people, 2, around, 1, 0.02f, to) == 1u);
        CHECK_EQ(to[0].id, id);
    }
}

TEST_CASE("people: more come and go than there are slots")
{
    const Around around = Outside(90, 60);
    Throwers throwers;
    Thrown to[MOST_SLOTS];
    std::vector<Person> people;
    for (std::uint64_t i = 0; i < 100; ++i)
        people.push_back(Somebody(i, 1000, static_cast<float>(i)));
    for (int step = 0; step < 100; ++step)
    {
        for (std::size_t i = 0; i < people.size(); ++i)
            people[i].middle[0] = static_cast<float>((i * 37 + static_cast<std::size_t>(step) * 10) % 100 * 20);
        const std::uint32_t n = throwers.Choose(people.data(), people.size(), around, 10, 0.1f, to);
        CHECK(n >= 10 && n <= MOST_SLOTS);
        std::uint32_t slots = 0;
        for (std::uint32_t i = 0; i < n; ++i)
        {
            CHECK(to[i].slot < MOST_SLOTS && !(slots & 1u << to[i].slot));
            slots |= 1u << to[i].slot;
        }
    }
}

TEST_CASE("people: who walks from one lamp to another has a shadow that turns smoothly")
{
    const PullingLamp lamps[] = {{{-300, 60, 150}, 350, {1, 0.8f, 0.5f}}, {{300, 60, 150}, 350, {0.4f, 0.4f, 0.4f}}};
    Around around{};
    around.toSun[0] = -1;
    around.lamps = lamps;
    around.lampCount = 2;
    Throwers throwers;
    Thrown to[MOST_SLOTS];
    float last[3] = {}, strength = 0, most = 0, mostStrength = 0, first = 0, end = 0;
    for (int i = 0; i <= 600; ++i) // At 120 a second, 60 pictures a second.
    {
        const Person p = Somebody(1, -600 + 2 * static_cast<float>(i), 0);
        CHECK(throwers.Choose(&p, 1, around, 1, i == 0 ? 1.0f : 1 / 60.0f, to) == 1u);
        const float* way = to[0].toMiddle;
        if (i > 0)
        {
            const float same = way[0] * last[0] + way[1] * last[1] + way[2] * last[2];
            most = std::fmax(most, std::acos(std::fmin(same, 1.0f)) / DEGREE);
            mostStrength = std::fmax(mostStrength, std::fabs(to[0].strength - strength));
        }
        if (i == 100)
            first = way[0];
        if (i == 240)
            end = way[0];
        for (int k = 0; k < 3; ++k)
            last[k] = way[k];
        strength = to[0].strength;
    }
    CHECK(most < 3);
    CHECK(mostStrength < 0.01f);
    CHECK(first * end < 0); // The first lamp was before him, and then behind him.
    // A jump of the light itself does not become one of the shadow.
    const Person p = Somebody(1, 600, 0);
    around.lampCount = 0;
    around.toSun[0] = 1;
    throwers.Choose(&p, 1, around, 1, 1 / 60.0f, to);
    CHECK(to[0].toMiddle[0] * last[0] + to[0].toMiddle[1] * last[1] + to[0].toMiddle[2] * last[2] > 0.98f);
    for (int i = 0; i < 60; ++i)
        throwers.Choose(&p, 1, around, 1, 1 / 60.0f, to);
    CHECK(Near(to[0].toMiddle[0], -PullOn(p, around).way[0], 1e-4f));
}

TEST_CASE("people: all of a body lies in its outline, between the nearest and the farthest")
{
    for (int h = 0; h < 360; h += 15)
        for (int up = 0; up <= 90; up += 10)
        {
            const Person p = {1, {500, -300, 90}, {30, 60, 80}, 0, false, true};
            const Thrown t = One(p, Outside(static_cast<float>(h), static_cast<float>(up)));
            float m[4][4];
            SetOutline(m, t);
            for (int c = 0; c < 8; ++c)
            {
                const float at[3] = {c & 1 ? 530.0f : 470.0f, c & 2 ? -240.0f : -360.0f, c & 4 ? 170.0f : 10.0f};
                float s[4];
                for (int r = 0; r < 4; ++r)
                    s[r] = m[r][0] * at[0] + m[r][1] * at[1] + m[r][2] * at[2] + m[r][3];
                CHECK(s[3] > 0 && std::fabs(s[0]) < s[3] && std::fabs(s[1]) < s[3] && s[2] > 0 && s[2] < s[3]);
            }
        }
}

TEST_CASE("people: the part of the picture that he can darken")
{
    const Thrown t = One(Somebody(1, 0, 1000), Outside(90, 60));
    // To the north, 90 degrees wide, on 1000 x 1000.
    const float toScreen[4][4] = {{1, 0, 0, 0}, {0, 0, 1, 0}, {0, 1.0001f, 0, -10}, {0, 1, 0, 0}};
    const Viewport view = ViewportFor(0, 0, 1000, 1000);
    Part part = PartOf(t, toScreen, view);
    CHECK(part.width > 200 && part.width < 900 && part.height > 200 && part.height < 900);
    CHECK(part.x < 400 && part.x + static_cast<int>(part.width) > 520);
    // Far away it is small; behind the eye nothing; with the eye in it, all.
    part = PartOf(One(Somebody(1, 0, 10000), Outside(90, 60)), toScreen, view);
    CHECK(part.width < 110 && part.height < 110);
    CHECK_EQ(PartOf(One(Somebody(1, 0, -1000), Outside(90, 60)), toScreen, view).width, 0u);
    part = PartOf(One(Somebody(1, 0, 60, -100), Outside(90, 60)), toScreen, view);
    CHECK(part.width == 1000 && part.x == 0 && part.y >= 0 && part.y + part.height <= 1000);
}
