// Grass on a graphics card, with made-up tufts. Without a card everything that draws passes, unless SEPTIM_CARD is set.
// The numbers that are expected stand in the tables of ground/BEHAVIOUR.md, or follow from what it says.
#include "Card.h"
#include "Check.h"
#include "septim/ground/Grass.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace septim::ground;

namespace
{
card::Card* Here()
{
    static std::string error;
    static const std::unique_ptr<card::Card> found = card::Card::Find(GROUND_COMPILED, error);
    if (!found)
    {
        const char* must = std::getenv("SEPTIM_CARD");
        CHECK(!must || !*must);
    }
    return found.get();
}

using Three = std::array<float, 3>;
using Four = std::array<float, 4>;

constexpr std::uint32_t SIDE = 9;
constexpr float TURN = 6.28318531f;
constexpr std::uint32_t WRITTEN = 14;

void Set(float (&to)[3], const Three& from) { std::memcpy(to, from.data(), sizeof(to)); }
Three Cross(const Three& a, const Three& b)
{
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

bool Near(float a, float b, float room = 0.006f)
{
    const bool good = std::fabs(a - b) <= room;
    if (!good)
        std::printf("  got %g, not %g\n", static_cast<double>(a), static_cast<double>(b));
    return good;
}
bool Near(const Four& a, float r, float g, float b)
{
    const bool red = Near(a[0], r), green = Near(a[1], g), blue = Near(a[2], b);
    return red && green && blue;
}
bool Near(const Four& a, float all) { return Near(a, all, all, all); }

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
    card::Picture p;
    p.kind = card::Kind::Floats;
    p.width = p.height = side;
    p.repeats = false;
    p.bytes.resize(of.size() * 4);
    std::memcpy(p.bytes.data(), of.data(), p.bytes.size());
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
        g->mesh.rowBytes = sizeof(Row);
        g->mesh.rows.resize(sizeof(rows));
        std::memcpy(g->mesh.rows.data(), rows, sizeof(rows));
        g->mesh.values = {{PLACE, 3, offsetof(Row, place)},
                          {PICTURE_PLACE, 2, offsetof(Row, picture)},
                          {FACING, 3, offsetof(Row, facing)},
                          {CORNER_COLOUR, 4, offsetof(Row, colour)}};
        g->mesh.triangles = {0, 1, 2, 3};
        g->mesh.strip = true;
        std::vector<Copy> packed;
        for (const Stands& s : copies)
            packed.push_back(Pack(s));
        g->copies.rowBytes = sizeof(Copy);
        g->copies.rows.resize(packed.size() * sizeof(Copy));
        std::memcpy(g->copies.rows.data(), packed.data(), g->copies.rows.size());
        g->copies.values = {{COPY_PLACE, 3, offsetof(Copy, place)},
                            {COPY_TURN, card::SIGNED_16, offsetof(Copy, turn)},
                            {COPY_SIZE, card::PARTS_16, offsetof(Copy, size)},
                            {COPY_LIGHT, card::SIGNED_8, offsetof(Copy, slope)}};
        g->dot = Dots(1, {colour[0], colour[1], colour[2], colour[3]});

        card::Draw& draw = g->draw;
        draw.rows.assign(100, 1e9f);
        Rows to(draw.rows.data(), draw.rows.size() * 4);
        to.Put(Light{});
        numbers.grass = to.Put(grass);
        numbers.light = to.Put(light);
        draw.numbers.resize(sizeof(numbers));
        std::memcpy(draw.numbers.data(), &numbers, sizeof(numbers));
        draw.vertex = vertex;
        draw.pixel = pixel;
        draw.pictures = {picture ? picture : &g->dot};
        draw.mesh = &g->mesh;
        draw.copies = &g->copies;
        return g;
    }
};

// Colour and alpha of one pixel, counted from the left and from the top; -1 where nothing was drawn.
Four Seen(card::Card& card, Tuft tuft, std::size_t x = SIDE / 2, std::size_t y = SIDE / 2)
{
    const auto given = tuft.Give();
    std::vector<float> seen, depth, alpha;
    std::string error;
    if (!card.Render(SIDE, SIDE, {0, 0, SIDE, SIDE}, {given->draw}, &seen, depth, error, &alpha))
    {
        std::printf("%s\n", error.c_str());
        CHECK(false);
        return {-2, -2, -2, -2};
    }
    const std::size_t at = y * SIDE + x;
    if (!(depth[at] < 1))
        return {-1, -1, -1, -1};
    return {seen[3 * at], seen[3 * at + 1], seen[3 * at + 2], alpha[at]};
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
    if (!card.Corners(given->draw, WRITTEN, seen, error))
    {
        std::printf("%s\n", error.c_str());
        CHECK(false);
        seen.assign(4 * WRITTEN * tuft.copies.size(), -2);
    }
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
    const float table[][2] = {{400, 0},      {750, 0.5f},  {1000, 1},     {2000, 1},
                              {2250, 0.75f}, {2500, 0.5f}, {2750, 0.25f}, {3000, 0}};
    for (const auto& t : table)
        for (int side = 0; side < 4; ++side)
        {
            const float turn = TURN * static_cast<float>(side) / 4 + 0.3f;
            Tuft tuft;
            SetFade(tuft.grass, 500, 1000, 2000, 3000);
            Set(tuft.grass.eye, {t[0] * std::cos(turn) * 0.8f, t[0] * std::sin(turn) * 0.8f, t[0] * 0.6f});
            const Four seen = Seen(*card, tuft);
            if (t[1] == 0)
                CHECK(seen[3] == -1); // Nothing is drawn at all.
            else
                CHECK(Near(seen[3], t[1]) && Near(seen, 1));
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
    CHECK(seen[3] == 1);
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
