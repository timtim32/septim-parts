// The shadows of people on a graphics card, in a made-up world. Without a card everything passes, unless SEPTIM_CARD is
// set.
#include "PeopleScene.h"

using namespace people;
using made::Here;
using made::Near;

namespace
{
constexpr float WIDE = 2000;

Piece Floor(float z = 0, std::uint8_t mark = MARK_GROUND, const Three& colour = {0.6f, 0.6f, 0.6f}, float x0 = -WIDE,
            float x1 = WIDE)
{
    Piece floor;
    floor.mark = mark;
    floor.colour = colour;
    floor.Flat({x0, -WIDE, z}, {x1, -WIDE, z}, {x1, WIDE, z}, {x0, WIDE, z});
    return floor;
}
// Right above a place, north up.
World Above(float high, std::uint32_t side = 256)
{
    World w;
    w.width = w.height = side;
    w.eye[0] = w.eye[1] = 0;
    w.eye[2] = high;
    w.down = 90;
    w.high = 60;
    Shine(w, 270, 62);
    return w;
}
// What is left of green at a pixel.
float Left(const Picture& p, std::size_t i) { return p.after[i][1] / p.before[i][1]; }
// Of the pixel nearest to a place on a piece.
std::size_t At(const Picture& p, float x, float y, int piece = -1)
{
    std::size_t best = 0;
    float least = 1e30f;
    for (std::size_t i = 0; i < p.place.size(); ++i)
    {
        const float far = std::hypot(p.place[i][0] - x, p.place[i][1] - y);
        if (p.piece[i] >= 0 && (piece < 0 || p.piece[i] == piece) && far < least)
        {
            least = far;
            best = i;
        }
    }
    CHECK(least < 5);
    return best;
}
// What the rule leaves where he hides everything.
float Rule(const World& w, const Picture& p, std::size_t i, std::size_t who = 0)
{
    const Thrown& t = p.thrown[who];
    float far = 0;
    for (int k = 0; k < 3; ++k)
        far += std::pow(p.place[i][static_cast<std::size_t>(k)] - w.eye[k] - t.lamp[k], 2.0f);
    return 1 - t.strength * std::max(1 - far / (t.reach * t.reach), 0.0f) * (1 - p.fog[i]);
}
} // namespace

TEST_CASE("people: a shadow at noon, as long and as dark as in the game")
{
    card::Card* card = Here();
    if (!card)
        return;
    World w = Above(700, 512);
    w.pieces.push_back(Floor());
    Stand(w, 0, 0, 0);
    const Picture p = DrawWorld(*card, w);
    REQUIRE(p.good);
    // To the east, 123 long.
    float longest = 0, wide = 0;
    for (std::size_t i = 0; i < p.place.size(); ++i)
        if (p.piece[i] == 0 && Left(p, i) < 0.8f)
        {
            longest = std::max(longest, p.place[i][0]);
            wide = std::max(wide, std::fabs(p.place[i][1]));
        }
    CHECK(Near(longest, 126, 5)); // In the game 123; this one has a rounder head.
    CHECK(wide < 40);
    for (const float x : {30.0f, 60.0f, 90.0f})
    {
        const std::size_t i = At(p, x, 0, 0);
        CHECK(Near(Left(p, i), Rule(w, p, i), 0.002f));
        CHECK(p.after[i][0] / p.before[i][0] == Left(p, i));
    }
    CHECK(Near(Left(p, At(p, 30, 0, 0)), 0.54f, 0.02f));
    // Beside it nothing changes at all, and he does not shade himself.
    std::size_t darker = 0;
    for (std::size_t i = 0; i < p.place.size(); ++i)
    {
        darker += p.after[i] != p.before[i];
        CHECK(p.after[i] == p.before[i] || (p.piece[i] == 0 && p.place[i][0] > -20 && p.place[i][0] < 133));
    }
    CHECK(darker > 200);
}

TEST_CASE("people: the edge is as soft as the player wants")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const float softness : {0.0f, 1.0f})
    {
        World w = Above(110, 512); // A quarter of a unit for each pixel.
        w.eye[0] = 60;
        w.look.softness = softness;
        w.pieces.push_back(Floor());
        Piece wall; // Straight, to the north.
        wall.person = 0;
        wall.Box({-3, -40, 0}, {3, 40, 60});
        w.pieces.push_back(wall);
        w.persons.push_back({1, {0, 0, 64.5f}, {22, 40, 65}, 0, false, true});
        const Picture p = DrawWorld(*card, w);
        REQUIRE(p.good);
        float from = -1, to = -1;
        for (std::size_t x = 0; x < w.width; ++x) // From the west to the east, out of the shadow.
        {
            const std::size_t i = std::size_t{w.height / 2} * w.width + x;
            if (p.piece[i] != 0 || p.place[i][0] < 6)
                continue;
            const float part = (1 - Left(p, i)) / (1 - Rule(w, p, i));
            if (part > 0.9f)
                from = p.place[i][0];
            if (to < 0 && part < 0.1f)
                to = p.place[i][0];
        }
        std::printf("  softness %g: %g wide\n", static_cast<double>(softness), static_cast<double>(to - from));
        CHECK(softness > 0 ? to - from > 1.9f && to - from < 2.9f : to - from < 0.8f);
    }
}

TEST_CASE("people: the same share of a white floor, a red one, and of ground and rock in clear air")
{
    card::Card* card = Here();
    if (!card)
        return;
    World w = Above(600);
    w.pieces.push_back(Floor(0, MARK_GROUND, {1, 1, 1}, -WIDE, 60));
    w.pieces.push_back(Floor(0, MARK_THING, {0.8f, 0.1f, 0.05f}, 60, WIDE));
    Stand(w, 0, 0, 0);
    const Picture p = DrawWorld(*card, w);
    REQUIRE(p.good);
    for (std::size_t i = 0; i < p.place.size(); ++i)
        for (std::size_t k = 0; k < 3; ++k)
            CHECK(std::fabs(p.after[i][k] / p.before[i][k] - Left(p, i)) < 1e-5f);
    const std::size_t a = At(p, 57, 0, 0), b = At(p, 63, 0, 1);
    CHECK(Near(Left(p, a), Rule(w, p, a), 0.002f));
    CHECK(Near(Left(p, b), Rule(w, p, b), 0.002f));
    CHECK(Near(Left(p, a), Left(p, b), 0.01f));
}

TEST_CASE("people: in fog, on a thing over it and on the ground under it")
{
    card::Card* card = Here();
    if (!card)
        return;
    float left[2] = {};
    for (const std::uint8_t mark : {MARK_THING, MARK_GROUND})
    {
        World w = Above(520);
        w.fog = true;
        w.fogFrom = 0;
        w.fogTo = 1300;
        w.pieces.push_back(Floor(0, mark));
        Stand(w, 0, 0, 0);
        const Picture p = DrawWorld(*card, w);
        REQUIRE(p.good);
        for (const float x : {30.0f, 50.0f, 90.0f})
        {
            const std::size_t i = At(p, x, 0, 0);
            CHECK(p.fog[i] > 0.35f && p.fog[i] < 0.45f);
            for (std::size_t k = 0; k < 3; ++k)
            {
                const float mist = w.fogColour[k] * p.fog[i], light = p.before[i][k] - mist, rule = Rule(w, p, i);
                CHECK(Near(p.after[i][k], mark == MARK_GROUND ? light * rule + mist : (light + mist) * rule, 0.002f));
            }
            left[mark == MARK_GROUND] = Left(p, i);
        }
    }
    CHECK(left[1] > left[0] + 0.05f);
}

TEST_CASE("people: two shadows over each other multiply, and nobody shades another")
{
    card::Card* card = Here();
    if (!card)
        return;
    World w = Above(700, 512);
    w.pieces.push_back(Floor());
    Stand(w, -60, 0, 0);
    Stand(w, 0, 0, 0); // Wholly in the shadow of the first.
    const Picture both = DrawWorld(*card, w);
    REQUIRE(both.good && both.thrown.size() == 2);
    const std::size_t i = At(both, 40, 0, 0);
    CHECK(Near(Left(both, i), Rule(w, both, i, 0) * Rule(w, both, i, 1), 0.003f));
    for (std::size_t k = 0; k < both.place.size(); ++k)
        CHECK(both.piece[k] <= 0 || both.after[k] == both.before[k]);
    w.most = 1;
    const Picture one = DrawWorld(*card, w);
    CHECK(one.thrown.size() == 1);
    w.most = 0;
    const Picture none = DrawWorld(*card, w);
    CHECK(none.good && none.thrown.empty() && none.after == none.before);
}

TEST_CASE("people: ten at a time, each on his own spot")
{
    card::Card* card = Here();
    if (!card)
        return;
    World w = Above(1000, 512);
    w.look.side = 512;
    w.pieces.push_back(Floor());
    for (int i = 0; i < 12; ++i)
        Stand(w, static_cast<float>(i % 4 * 200 - 400), static_cast<float>(i / 4 * 200 - 200), 0);
    const Picture p = DrawWorld(*card, w);
    REQUIRE(p.good && p.thrown.size() == 10);
    int dark = 0;
    for (const Person& person : w.persons)
        dark += Left(p, At(p, person.middle[0] + 40, person.middle[1], 0)) < 0.7f;
    CHECK_EQ(dark, 10);
}

TEST_CASE("people: what stands between him and the lamp stays light, a wall behind him does not")
{
    card::Card* card = Here();
    if (!card)
        return;
    World w;
    w.eye[0] = -60, w.eye[1] = -350, w.eye[2] = 260;
    w.down = 32;
    Shine(w, 270, 40);
    w.pieces.push_back(Floor());
    Piece wall, table;
    wall.Box({60, -200, 0}, {70, 200, 300});
    table.Box({-80, -15, 60}, {-50, 15, 90}); // Right on the way to his lamp.
    w.pieces.push_back(wall);
    w.pieces.push_back(table);
    Stand(w, 0, 0, 0);
    const Picture p = DrawWorld(*card, w);
    REQUIRE(p.good);
    std::size_t onWall = 0;
    float highest = 0;
    for (std::size_t i = 0; i < p.place.size(); ++i)
    {
        CHECK(p.piece[i] != 2 || p.after[i] == p.before[i]);
        if (p.piece[i] == 1 && p.after[i] != p.before[i])
        {
            ++onWall;
            highest = std::max(highest, p.place[i][2]);
        }
    }
    CHECK(onWall > 50);
    CHECK(highest > 60 && highest < 129);
}

TEST_CASE("people: on himself only when asked, on the side away from the lamp and without spots")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const float heading : {180.0f, 0.0f}) // The lamp behind the eye, and across from it.
    {
        World w;
        w.width = 256, w.height = 256;
        w.eye[1] = -200, w.eye[2] = 60;
        w.down = 0;
        w.himself = true;
        Shine(w, heading, 30);
        Piece ball;
        ball.person = 0;
        ball.Ball({0, 0, 60}, {55, 55, 55}, 48);
        w.pieces.push_back(ball);
        w.persons.push_back({1, {0, 0, 60}, {55, 55, 55}, 0, false, true});
        const Picture p = DrawWorld(*card, w);
        REQUIRE(p.good);
        std::size_t seen = 0, dark = 0;
        const float* to = p.thrown[0].toMiddle;
        for (std::size_t i = 0; i < p.place.size(); ++i)
        {
            if (p.piece[i] < 0)
                continue;
            // How far it faces the lamp.
            float way[3], length = 0, facing = 0;
            for (std::size_t k = 0; k < 3; ++k)
            {
                way[k] = p.thrown[0].lamp[k] + w.eye[k] - p.place[i][k];
                length += way[k] * way[k];
            }
            const float middle[3] = {0, 0, 60};
            for (std::size_t k = 0; k < 3; ++k)
                facing += (p.place[i][k] - middle[k]) / 55 * way[k] / std::sqrt(length);
            const bool darker = p.after[i] != p.before[i];
            if (facing > 0.35f)
                CHECK(!darker);
            if (facing < -0.35f)
                CHECK(Near(Left(p, i), Rule(w, p, i), 0.002f));
            ++seen;
            dark += darker;
        }
        CHECK(to[2] < 0);
        CHECK(heading > 0 ? dark * 2 < seen : dark * 2 > seen);
    }
}

TEST_CASE("people: holes and veils let light through")
{
    card::Card* card = Here();
    if (!card)
        return;
    World w = Above(400, 512);
    w.pieces.push_back(Floor());
    // Two leaves side by side at 100 high: the west half of the first is a hole, the second lets 0.7 through.
    const card::Picture half = made::PictureOf(2, 1, std::vector<Four>{{0, 0, 0, 0}, {0, 0, 0, 1}});
    Piece net, veil;
    net.person = veil.person = 0;
    net.Flat({-40, 0, 100}, {40, 0, 100}, {40, 30, 100}, {-40, 30, 100});
    net.holes = &half;
    veil.Flat({-40, -30, 100}, {40, -30, 100}, {40, 0, 100}, {-40, 0, 100});
    veil.veil = 0.3f;
    w.pieces.push_back(net);
    w.pieces.push_back(veil);
    w.persons.push_back({1, {0, 0, 64.5f}, {22, 22, 65}, 0, false, true});
    Shine(w, 0, 90);
    const Picture p = DrawWorld(*card, w);
    REQUIRE(p.good);
    // The lamp stands 162.5 above the middle: at the floor all is 1.79 times as large.
    const std::size_t open = At(p, -40, 25, 0), shut = At(p, 55, 40, 0), under = At(p, 50, -40, 0);
    CHECK(Left(p, open) == 1);
    CHECK(Near(Left(p, shut), Rule(w, p, shut), 0.002f));
    CHECK(Near(1 - Left(p, under), 0.3f * (1 - Rule(w, p, under)), 0.002f));
}

TEST_CASE("people: nothing gets darker under the water, and far from the eye it is over")
{
    card::Card* card = Here();
    if (!card)
        return;
    World w = Above(700);
    w.pieces.push_back(Floor());
    Stand(w, 0, 0, 0);
    w.look.lowest = 10 - w.eye[2]; // Around the eye, as all places.
    const Picture wet = DrawWorld(*card, w);
    CHECK(wet.good && wet.after == wet.before);
    w.look.lowest = -10 - w.eye[2];
    const Picture dry = DrawWorld(*card, w);
    CHECK(dry.after != dry.before);
    w.eye[2] = 1700;
    w.high = 25;
    const Picture far = DrawWorld(*card, w);
    CHECK(far.good && far.after == far.before);
}

TEST_CASE("people: far from the middle of the world nothing is other")
{
    card::Card* card = Here();
    if (!card)
        return;
    std::vector<float> left[2];
    for (int k = 0; k < 2; ++k)
    {
        const float x = k ? 131072.0f : 0.0f, y = k ? -65536.0f : 0.0f;
        World w = Above(500);
        w.eye[0] = x, w.eye[1] = y;
        Piece floor;
        floor.mark = MARK_GROUND;
        floor.Flat({x - 1024, y - 1024, 0}, {x + 1024, y - 1024, 0}, {x + 1024, y + 1024, 0}, {x - 1024, y + 1024, 0});
        w.pieces.push_back(floor);
        Stand(w, x, y, 0);
        const Picture p = DrawWorld(*card, w);
        REQUIRE(p.good);
        for (std::size_t i = 0; i < p.place.size(); ++i)
            left[k].push_back(Left(p, i));
    }
    std::size_t other = 0;
    for (std::size_t i = 0; i < left[0].size(); ++i)
        other += std::fabs(left[0][i] - left[1][i]) > 0.02f;
    CHECK(other < left[0].size() / 200);
}
