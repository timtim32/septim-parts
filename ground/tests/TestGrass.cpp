// Grass on a graphics card, with made-up tufts. Without a card everything that draws passes, unless SEPTIM_CARD is set.
// The numbers that are expected stand in the tables of ground/BEHAVIOUR.md, or follow from what it says.
#include "CardTest.h"
#include "septim/ground/Grass.h"

#include <cmath>
#include <cstddef>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace septim::ground;
using namespace made;

namespace
{
constexpr std::uint32_t SIDE = 9;
constexpr float TURN = 6.28318531f;
constexpr std::uint32_t WRITTEN = 14;

Three Cross(const Three& a, const Three& b)
{
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

struct Row
{
    Three place;
    float picture[2];
    Three facing;
    Four colour;
};

Stands Upright()
{
    Stands s{};
    s.right[0] = s.up[2] = s.slope[2] = 1;
    return s;
}

card::Picture Dots(std::uint32_t side, const std::vector<float>& of)
{
    card::Picture p = PictureOf(side, side, of);
    p.repeats = false;
    return p;
}

// A tuft that is one square of 2 by 2 on the flat, seen from above, with x to the right and y up. The eye for the
// fading is apart from that.
struct Tuft
{
    Row rows[4];
    GrassNumbers numbers{};
    Light light{};
    Grass grass{};
    std::vector<Stands> copies{Upright()};
    Four colour{1, 1, 1, 1};
    const card::Picture* picture = nullptr;
    const card::Picture *mask = nullptr, *pattern = nullptr; // Of the shadow of tree crowns, when they are there.
    Crowns crowns{};
    std::string vertex = "grass.vert", pixel = "grass.frag";

    Tuft()
    {
        for (int i = 0; i < 4; ++i)
        {
            const float x = i & 1 ? 1.0f : -1.0f, y = i & 2 ? 1.0f : -1.0f;
            rows[i] = {{x, y, 0}, {(x + 1) / 2, (1 - y) / 2}, {0, 0, 1}, {1, 1, 1, 0}};
        }
        numbers.toScreen[0][0] = numbers.toScreen[1][1] = numbers.toScreen[3][3] = 1;
        numbers.toScreen[2][3] = 0.5f;
        numbers.cutOff = septim::common::CutOffFor(64);
        grass.sunWay[2] = 1;
        light.sun[0] = light.sun[1] = light.sun[2] = 1;
        grass.windWay[1] = 1;
        SetFade(grass, 0, 0, 7000, 8000);
        SetFog(light, 1000, 5000);
    }

    struct Given
    {
        card::Mesh mesh, copies;
        card::Picture dot;
        card::Draw draw;
    };
    std::unique_ptr<Given> Give()
    {
        auto g = std::make_unique<Given>();
        g->mesh = SquareOf(rows, {{PLACE, 3, offsetof(Row, place)},
                                  {PICTURE_PLACE, 2, offsetof(Row, picture)},
                                  {FACING, 3, offsetof(Row, facing)},
                                  {CORNER_COLOUR, 4, offsetof(Row, colour)}});
        std::vector<Copy> packed;
        for (const Stands& s : copies)
            packed.push_back(Pack(s));
        g->copies = MeshOf(packed, {{COPY_PLACE, 3, offsetof(Copy, place)},
                                    {COPY_TURN, card::SIGNED_16, offsetof(Copy, turn)},
                                    {COPY_SIZE, card::PARTS_16, offsetof(Copy, size)},
                                    {COPY_LIGHT, card::SIGNED_8, offsetof(Copy, slope)}});
        g->dot = Dots(1, {colour[0], colour[1], colour[2], colour[3]});

        card::Draw& draw = g->draw;
        draw.rows.assign(100, 1e9f);
        Rows to(draw.rows.data(), draw.rows.size() * 4);
        to.Put(Light{});
        if (mask)
            SetCrowns(grass, to.Put(crowns));
        numbers.grass = to.Put(grass);
        numbers.light = to.Put(light);
        draw.numbers = BytesOf(numbers);
        draw.vertex = vertex;
        draw.pixel = pixel;
        draw.pictures = {picture ? picture : &g->dot};
        if (mask)
        {
            draw.pictures.insert(draw.pictures.end(), {mask, pattern});
            if (draw.pixel == "grass.frag")
                draw.pixel = "grass_crowns.frag";
        }
        draw.mesh = &g->mesh;
        draw.copies = &g->copies;
        return g;
    }
};

// Colour and alpha of one pixel, counted from the left and from the top; -1 where nothing was drawn.
Four Seen(card::Card& card, Tuft tuft, std::size_t x = SIDE / 2, std::size_t y = SIDE / 2)
{
    return Pixel(card, tuft.Give()->draw, SIDE, x, y);
}

// Where each corner of each copy lands. The camera changes nothing in a test that asks for it.
std::vector<Three> Lands(card::Card& card, Tuft tuft)
{
    for (int k = 0; k < 4; ++k)
        for (int i = 0; i < 4; ++i)
            tuft.numbers.toScreen[k][i] = k == i ? 1.0f : 0.0f;
    tuft.vertex = "seen_" + tuft.vertex;
    const auto given = tuft.Give();
    std::vector<float> seen;
    std::vector<Three> lands;
    std::string error;
    if (!CHECK(Good(card.Corners(given->draw, WRITTEN, seen, error), error)))
        seen.assign(4 * WRITTEN * tuft.copies.size(), -2);
    for (std::size_t i = 0; i < seen.size(); i += WRITTEN)
        lands.push_back({seen[i], seen[i + 1], seen[i + 2]});
    return lands;
}
} // namespace

TEST_CASE("each copy stands, leans and is as large as it says")
{
    card::Card* card = Here();
    if (!card)
        return;
    Tuft tuft;
    tuft.copies.clear();
    std::vector<Three> want;
    for (int i = 0; i < 40; ++i)
    {
        // Turns of all kinds, also half a round, where a careless way to pack a turn divides by nothing.
        const float a = TURN * static_cast<float>(i) / 8, b = TURN * static_cast<float>(i / 8) / 8,
                    c = 0.3f * static_cast<float>(i % 3);
        Three right{std::cos(a), std::sin(a), 0};
        const Three flat{-std::sin(a), std::cos(a), 0};
        Three up{std::sin(b) * flat[0], std::sin(b) * flat[1], std::cos(b)};
        const float longRight = 1 + c, longUp = 1.5f - c;
        for (std::size_t k = 0; k < 3; ++k)
        {
            right[k] *= longRight;
            up[k] *= longUp;
        }
        Stands s = Upright();
        Set(s.right, right);
        Set(s.up, up);
        Set(s.place, {100.0f * static_cast<float>(i), 50, -25});
        s.wide = 0.5f + c;
        s.high = 2;
        tuft.copies.push_back(s);
        const Three forward = Cross(up, right);
        for (int k = 0; k < 4; ++k)
        {
            const Three corner{k & 1 ? 10.0f : -10.0f, k & 2 ? 20.0f : -20.0f, 7.0f * static_cast<float>(k)};
            tuft.rows[k].place = corner;
            Three at;
            for (std::size_t j = 0; j < 3; ++j)
                at[j] =
                    s.place[j] + s.wide * (corner[0] * right[j] + corner[1] * forward[j]) + s.high * corner[2] * up[j];
            want.push_back(at);
        }
    }
    const std::vector<Three> lands = Lands(*card, tuft);
    CHECK(lands.size() == want.size());
    float worst = 0;
    for (std::size_t i = 0; i < want.size() && i < lands.size(); ++i)
        for (std::size_t k = 0; k < 3; ++k)
            worst = std::fmax(worst, std::fabs(lands[i][k] - want[i][k]));
    CHECK(Near(worst, 0, 0.02f));
}

TEST_CASE("the wind pushes the tip and leaves the root")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float sways[][2] = {{0, 0}, {0.25f, 6.25f}, {0.5f, 25}, {0.75f, 56.25f}, {1, 100}};
    for (const auto& s : sways)
    {
        Tuft tuft;
        tuft.grass.windStrength = 100;
        tuft.grass.moment = 0.25f;
        tuft.rows[0] = {{0, 0, 3}, {}, {0, 0, 1}, {1, 1, 1, s[0]}};
        const Three at = Lands(*card, tuft)[0];
        CHECK(Near(at[0], 0) && Near(at[1], s[1], 0.01f) && Near(at[2], 3));
    }
    const float moments[][2] = {{0, 0}, {0.125f, 70.71f}, {0.25f, 100}, {0.5f, 0}, {0.75f, -100}, {7.25f, 100}};
    for (const auto& m : moments)
        for (const float late : {0.0f, 0.125f, 0.75f})
        {
            Tuft tuft;
            tuft.grass.windStrength = 100;
            tuft.grass.moment = m[0] - late;
            tuft.copies[0].late = late;
            tuft.rows[0] = {{0, 0, 0}, {}, {0, 0, 1}, {1, 1, 1, 1}};
            CHECK(Near(Lands(*card, tuft)[0][1], m[1], 0.02f));
        }
}

TEST_CASE("grass is lit as the slope below it")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][2] = {{0, 1}, {30, 0.87f}, {60, 0.5f}, {90, 0}, {120, 0}};
    for (const auto& t : table)
    {
        const float angle = t[0] * TURN / 360;
        Tuft tuft;
        Set(tuft.copies[0].slope, {std::sin(angle), 0, std::cos(angle)});
        CHECK(Near(Seen(*card, tuft), t[1]));
        // By the corner's own facing, that turns along with the tuft.
        tuft.vertex = "grass_own.vert";
        CHECK(Near(Seen(*card, tuft), 1));
        for (Row& row : tuft.rows)
            row.facing = {std::sin(angle), 0, std::cos(angle)};
        Set(tuft.copies[0].slope, {1, 0, 0});
        Set(tuft.grass.sunWay, {0, 0, 1});
        CHECK(Near(Seen(*card, tuft), t[1]));
        Set(tuft.copies[0].right, {0, 1, 0});
        Set(tuft.grass.sunWay, {0, 1, 0});
        CHECK(Near(Seen(*card, tuft), std::fmax(std::sin(angle), 0.0f)));
    }
}

TEST_CASE("the sky takes neither the corner colour nor the brightness, and light has no limit")
{
    card::Card* card = Here();
    if (!card)
        return;
    Tuft tuft;
    tuft.copies[0].brightness = 0.5f;
    CHECK(Near(Seen(*card, tuft), 0.5f));
    for (Row& row : tuft.rows)
        row.colour = {0.5f, 1, 0, 0};
    CHECK(Near(Seen(*card, tuft), 0.25f, 0.5f, 0));
    tuft.light.sky[0] = tuft.light.sky[1] = tuft.light.sky[2] = 1;
    CHECK(Near(Seen(*card, tuft), 1.25f, 1.5f, 1));
    Tuft bright;
    bright.light.sun[0] = 1.4f;
    bright.light.sky[0] = 1.5f;
    bright.colour = {0.5f, 0.5f, 0.5f, 1};
    CHECK(Near(Seen(*card, bright), 1.45f, 0.5f, 0.5f));
    bright.light.sky[1] = -3;
    CHECK(Near(Seen(*card, bright), 1.45f, 0, 0.5f));
}

TEST_CASE("the picture has holes, and the rest is solid")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const int alpha : {0, 63, 64, 65, 128, 255})
    {
        Tuft tuft;
        tuft.colour[3] = static_cast<float>(alpha) / 255;
        const Four seen = Seen(*card, tuft);
        CHECK(alpha > 64 ? seen[3] == 1 && Near(seen, 1) : seen[3] == -1);
    }
}

// This is where the part differs from the game, on purpose: there the "distance" counts the depth twice, so grass comes
// and goes at the edges of the picture when the player turns.
TEST_CASE("grass comes and goes by its true distance, on every side alike")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][2] = {{400, 0},      {499.99f, 0}, {750, 0.5f},   {1000, 1},    {2000, 1},
                              {2250, 0.75f}, {2500, 0.5f}, {2750, 0.25f}, {3000.01f, 0}};
    const auto from = [&](float distance, int side)
    {
        const float turn = TURN * static_cast<float>(side) / 4 + 0.3f;
        Tuft tuft;
        SetFade(tuft.grass, 500, 1000, 2000, 3000);
        Set(tuft.grass.eye, {distance * std::cos(turn) * 0.8f, distance * std::sin(turn) * 0.8f, distance * 0.6f});
        return Seen(*card, tuft);
    };
    for (int side = 0; side < 4; ++side)
    {
        for (const auto& t : table)
        {
            const Four seen = from(t[0], side);
            if (t[1] == 0)
                CHECK(seen[3] == -1); // Nothing is drawn at all.
            else
                CHECK(Near(seen[3], t[1]) && Near(seen, 1));
        }
        // Right on the edge a rounding decides whether it is there. In parts of 2^-24 the distance can be off by 5 from
        // the numbers of the eye above, by 1.5 from the sum of three squares, and by 9 from the root, for which Vulkan
        // allows 2 steps and a division of 2.5 steps. That is less than 16, so less than 0.003 at 3000. The tuft goes
        // over 1000 units, so less than 0.000003 of it is left: a screen of 8 bits shows nothing below 0.00196. And
        // 0.01 farther it must be gone, as the table asks.
        CHECK(from(3000, side)[3] <= 3e-6f);
    }
    // No near end: all of it, also at the eye.
    Tuft tuft;
    CHECK(Seen(*card, tuft)[3] == 1);
    // The numbers of the game: 7000 to 8000 begins at 4950 and ends at 5660.
    CHECK(Near(GameFade(7000), 4950, 1) && Near(GameFade(8000), 5657, 1));
}

TEST_CASE("fog lies over the light of grass and leaves its alpha")
{
    card::Card* card = Here();
    if (!card)
        return;
    Tuft tuft;
    tuft.numbers.has = FOG;
    tuft.light.fog[2] = 1;
    tuft.colour = {1, 0, 0, 1};
    for (int k = 0; k < 4; ++k)
        tuft.numbers.toScreen[k][k == 2 ? 3 : k] *= 2000;
    const float share = (2000 * std::sqrt(3.0f) - 1000) / 4000; // At every corner alike.
    const Four seen = Seen(*card, tuft);
    CHECK(Near(seen, 1 - share, 0, share));
    // The card spreads alpha / depth and 1 / depth over the triangle and divides the two. Both are the same sum here,
    // of three terms with two roundings each and two more to add them up: 4 parts of 2^-24 each at most. With 5 for the
    // division that is 13, so less than 0.000001, when the card works in floats of 32 bits. A screen of 8 bits shows
    // nothing below 0.00196.
    CHECK(Near(seen[3], 1, 1e-6f));
}

TEST_CASE("a program can put its shadow of the sun on grass")
{
    card::Card* card = Here();
    if (!card)
        return;
    const auto make = [](int show)
    {
        Tuft tuft;
        tuft.light.sky[0] = tuft.light.sky[1] = tuft.light.sky[2] = 0.2f;
        tuft.colour = {0.5f, 0.5f, 0.5f, 1};
        tuft.pixel = "opened" + std::to_string(show) + "_grass.frag";
        return tuft;
    };
    CHECK(Near(Seen(*card, make(0), 6), 0.6f));
    CHECK(Near(Seen(*card, make(0), 2), 0.225f, 0.35f, 0.475f));
    CHECK(Near(Seen(*card, make(1), 2), 0.25f, 0.5f, 0.75f));
    CHECK(Near(Seen(*card, make(2), 2), 0.45f, 0.7f, 0.95f));
    CHECK(Near(Seen(*card, make(3), 2), 1));
    CHECK(Near(Seen(*card, make(5), 2), 0.25f, 1, 0));
}

TEST_CASE("crowns of trees take light of the sun from grass, and not of the sky")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][4] = {{0, 0, 1, 1.2f},        {1, 0, 1, 0.2f},    {1, 0.5f, 1, 0.7f}, {1, 1, 1, 1.2f},
                              {0.5f, 0.5f, 1, 0.95f}, {1, 0, 0, 1.2f},    {1, 0, 0.5f, 0.7f}, {0.5f, 0, 0.5f, 0.95f},
                              {0.8f, 0.25f, 1, 0.6f}, {0.8f, 1, 0, 1.2f}, {0, 1, 0.5f, 1.2f}};
    for (const auto& t : table)
    {
        const card::Picture mask = Dots(1, {t[0], 1000, 1000, 1}), pattern = Dots(1, {t[1], t[1], t[1], 1});
        Tuft tuft;
        tuft.light.sky[0] = tuft.light.sky[1] = tuft.light.sky[2] = 0.2f;
        tuft.mask = &mask;
        tuft.pattern = &pattern;
        tuft.crowns = septim::common::CrownsOf({-10, -10}, 20, {0, 0}, 4, t[2]);
        CHECK(Near(Seen(*card, tuft), t[3]));
        // And with a shadow of the program, that takes three quarters of the red on the left.
        tuft.pixel = "opened_crowns_grass.frag";
        CHECK(Near(Seen(*card, tuft, 2)[0], 0.2f + (t[3] - 0.2f) / 4));
    }
}

// The recordings do not notice the difference, because a tuft is small beside a spot of the mask.
TEST_CASE("the shadow of crowns falls on each spot of a blade, after its turn and the wind, and not on the whole tuft")
{
    card::Card* card = Here();
    if (!card)
        return;
    // Dark in the east half of a square of 100, that begins at -50, -50. Its two dots are sharp.
    card::Picture mask = Dots(2, {0, 0, 0, 1, 1, 0, 0, 1, 0, 0, 0, 1, 1, 0, 0, 1});
    const card::Picture pattern = Dots(1, {0, 0, 0, 1});
    const auto make = [&](float root)
    {
        Tuft tuft;
        tuft.mask = &mask;
        tuft.pattern = &pattern;
        tuft.crowns = septim::common::CrownsOf({-50, -50}, 100, {0, 0}, 4);
        Set(tuft.copies[0].place, {root, 0, 0});
        for (Row& row : tuft.rows)
            row.place[0] -= root; // So the blade is seen where it always is, around 0.
        return tuft;
    };
    for (const float root : {-20.0f, 0.0f, 20.0f})
    {
        const Tuft tuft = make(root);
        CHECK(Near(Seen(*card, tuft, 2), 1)); // One tuft, half in the light.
        CHECK(Near(Seen(*card, tuft, 7), 0));
    }
    // A tuft that is turned: what is north of its root in the mesh is west of it in the world.
    for (const float root : {-20.0f, 20.0f})
    {
        Tuft tuft = make(0);
        Set(tuft.copies[0].place, {root, 0, 0});
        Set(tuft.copies[0].right, {0, 1, 0});
        for (Row& row : tuft.rows)
            row.place = {row.place[1], root - row.place[0], 0};
        CHECK(Near(Seen(*card, tuft, 2), 1));
        CHECK(Near(Seen(*card, tuft, 7), 0));
    }
    // The wind blows the tips 30 to the east, out of the light, or to the west and into it.
    for (const float way : {-1.0f, 1.0f})
    {
        Tuft tuft = make(0);
        tuft.grass.windStrength = 30;
        tuft.grass.moment = 0.25f;
        tuft.grass.windWay[0] = way;
        tuft.grass.windWay[1] = 0;
        for (Row& row : tuft.rows)
            row.colour[3] = 1;
        tuft.numbers.toScreen[0][3] = -30 * way;
        for (const std::size_t x : {2u, 7u})
            CHECK(Near(Seen(*card, tuft, x), way < 0 ? 1.0f : 0.0f));
    }
}

TEST_CASE("the pattern of leaves repeats over grass, and the picture of the tuft does not")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Picture mask = Dots(1, {1, 1, 1, 1});
    card::Picture pattern = Places(1, 256);
    // Solid on the left and a hole on the right: repeated, the hole would show at the left edge.
    card::Picture blade = Dots(2, {1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 0});
    blade.smooth = true;
    for (const float shift : {0.0f, 40.0f, -40.0f}) // Whole repeats of the pattern.
    {
        Tuft tuft;
        tuft.mask = &mask;
        tuft.pattern = &pattern;
        tuft.picture = &blade;
        tuft.crowns = septim::common::CrownsOf({-50, -50}, 100, {1 + double{shift}, 1 + double{shift}}, 4);
        for (Row& row : tuft.rows)
            row.picture[0] = row.picture[0] / 2 - 0.25f; // From a quarter left of the picture to its middle fourth.
        const Four seen = Seen(*card, tuft, 1);
        // Pixel 1 lies at x = 2 / 9 - 1, and row 4 at y = 1 / 9.
        CHECK(Near(seen[0] + 0.5f / 256, (1 + 2.0f / 9 - 1) / 4, 0.0005f));
        CHECK(Near(seen[1] + 0.5f / 256, (1 + 1.0f / 9) / 4, 0.0005f));
        CHECK(seen[3] == 1);
    }
}

TEST_CASE("a copy that makes no sense is packed as something that does no harm")
{
    Stands s{};
    s.wide = std::nanf("");
    s.high = 1e30f;
    s.brightness = -5;
    s.late = -0.25f;
    const Copy c = Pack(s);
    CHECK(c.size[0] == 0 && c.brightness == 0);
    CHECK(c.late == 49151);
    float length = 0;
    for (const std::int16_t part : c.turn)
        length += static_cast<float>(part) * static_cast<float>(part);
    CHECK(Near(std::sqrt(length) / 32767, 1));
}
