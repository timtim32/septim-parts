// The shaders on a graphics card, with a made-up sky and made-up drops. Without a card everything passes, unless
// SEPTIM_CARD is set.
#include "Card.h"
#include "Check.h"
#include "septim/sky/Sky.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>

using namespace septim::sky;

namespace
{
card::Card* Here()
{
    static std::string error;
    static const std::unique_ptr<card::Card> found = card::Card::Find(SKY_COMPILED, error);
    static const bool told = []
    {
        std::printf("%s\n", found ? found->Name().c_str() : ("skipped: " + error).c_str());
        return true;
    }();
    static_cast<void>(told);
    if (!found)
    {
        const char* must = std::getenv("SEPTIM_CARD");
        CHECK(!must || !*must);
    }
    return found.get();
}

using Three = std::array<float, 3>;
using Four = std::array<float, 4>;
constexpr std::uint32_t SIDE = 16; // Of the pictures that are drawn here.

struct Row
{
    Three place;
    float picturePlace[2];
    Four corner;
    Three start;
};

enum class Shape
{
    Dome,
    Picture,
    Drops
};

card::Mesh MeshOf(const std::vector<Row>& rows, Shape shape)
{
    card::Mesh m;
    m.rowBytes = sizeof(Row);
    m.values.push_back({PLACE, 3, offsetof(Row, place)});
    if (shape != Shape::Dome)
        m.values.push_back({PICTURE_PLACE, 2, offsetof(Row, picturePlace)});
    m.values.push_back(shape == Shape::Drops ? card::Value{START, 3, offsetof(Row, start)}
                                             : card::Value{CORNER_COLOUR, 4, offsetof(Row, corner)});
    m.rows.resize(rows.size() * sizeof(Row));
    std::memcpy(m.rows.data(), rows.data(), m.rows.size());
    for (std::size_t i = 0; i + 3 < rows.size(); i += 4)
        for (const std::size_t k : {0, 1, 2, 2, 1, 3})
            m.triangles.push_back(static_cast<std::uint16_t>(i + k));
    return m;
}

// A square over the whole picture, in the plane of x and z from -1 to 1, seen from the front. `depth`: its y.
std::vector<Row> Square(Four corner = {1, 0, 0, 1}, float depth = 0.5f)
{
    std::vector<Row> rows;
    for (const auto& [u, v] : {std::array<float, 2>{0, 0}, {0, 1}, {1, 0}, {1, 1}})
        rows.push_back({{2 * u - 1, depth, 1 - 2 * v}, {u, v}, corner, {}});
    return rows;
}

// x across, z up, y the depth.
template <class T> void Flat(T& numbers)
{
    const float rows[4][4] = {{1, 0, 0, 0}, {0, 0, 1, 0}, {0, 1, 0, 0}, {0, 0, 0, 1}};
    std::memcpy(numbers.toScreen, rows, sizeof(rows));
}

template <class T> card::Draw DrawOf(const card::Mesh& mesh, const char* shape, const T& numbers)
{
    card::Draw d;
    d.vertex = std::string(shape) + ".vert";
    d.pixel = std::string(shape) + ".frag";
    d.mesh = &mesh;
    d.numbers.resize(sizeof(numbers));
    std::memcpy(d.numbers.data(), &numbers, sizeof(numbers));
    return d;
}

card::Draw DropsOf(const card::Mesh& mesh, const Drops& drops, const card::Picture* picture)
{
    DropsNumbers numbers{};
    Flat(numbers);
    std::vector<float> all(100, 1e9f);
    Rows rows(all.data(), all.size() * 4);
    rows.Put(Drops{}); // Something else comes first.
    numbers.drops = rows.Put(drops);
    card::Draw d = DrawOf(mesh, "drops", numbers);
    d.rows = all;
    d.pictures = {picture};
    d.laid = card::Laid::Mixes;
    return d;
}

card::Picture OneDot(Four colour)
{
    card::Picture p;
    p.kind = card::Kind::Floats;
    p.width = p.height = 1;
    p.bytes.resize(sizeof(colour));
    std::memcpy(p.bytes.data(), colour.data(), sizeof(colour));
    return p;
}

struct Seen
{
    std::vector<float> colour, depth, alpha;
    bool good = false;
    Three At(std::uint32_t x, std::uint32_t y) const
    {
        const std::size_t i = 3 * (std::size_t{y} * SIDE + x);
        return {colour.at(i), colour.at(i + 1), colour.at(i + 2)};
    }
};

Seen Render(card::Card& card, const std::vector<card::Draw>& draws, float ground = 0)
{
    Seen s;
    std::string error;
    s.good = card.Render(SIDE, SIDE, {0, 0, SIDE, SIDE}, draws, &s.colour, s.depth, error, &s.alpha, &ground);
    if (!s.good)
        std::printf("%s\n", error.c_str());
    return s;
}

bool Close(float a, float b, float by = 0.002f) { return std::fabs(a - b) <= by; }
bool Close(const Three& a, const Three& b, float by = 0.002f)
{
    return Close(a[0], b[0], by) && Close(a[1], b[1], by) && Close(a[2], b[2], by);
}
bool AllAtFarEnd(const Seen& s)
{
    return std::all_of(s.depth.begin(), s.depth.end(), [](float z) { return z >= 1 && z <= 1; });
}

// What the vertex half gives for each corner: its place, as "to screen" is nothing here, and then the rest.
constexpr std::uint32_t FLOATS = 7;
bool Corners(card::Card& card, card::Draw draw, std::vector<float>& seen)
{
    const float same[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    std::memcpy(draw.numbers.data(), same, sizeof(same));
    draw.vertex = "seen_" + draw.vertex;
    std::string error;
    const bool good = card.Corners(draw, FLOATS, seen, error);
    if (!good)
        std::printf("%s\n", error.c_str());
    return good;
}
} // namespace

TEST_CASE("The dome adds up the three colours of the sky, and holds nothing at 1")
{
    card::Card* const card = Here();
    if (!card)
        return;
    DomeNumbers numbers{};
    Flat(numbers);
    const struct
    {
        Four corner;
        float brightness;
        Three want;
    } tries[] = {{{0.2f, 0.5f, 0.3f, 1}, 1, {0.2f, 0.5f, 0.3f}},
                 {{0.2f, 0.5f, 0.3f, 1}, 1.5f, {0.3f, 0.75f, 0.45f}},
                 {{1, 1, 0, 1}, 1, {1, 1, 0}},
                 {{1, 1, 0, 1}, 1.5f, {1.5f, 1.5f, 0}}};
    for (const auto& t : tries)
    {
        SetColours(numbers, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, t.brightness);
        const card::Mesh mesh = MeshOf(Square(t.corner), Shape::Dome);
        const Seen s = Render(*card, {DrawOf(mesh, "dome", numbers)});
        REQUIRE(s.good);
        CHECK(Close(s.At(8, 8), t.want));
    }
}

TEST_CASE("The rim of the dome lets the ground through, and its bands run into each other")
{
    card::Card* const card = Here();
    if (!card)
        return;
    DomeNumbers numbers{};
    Flat(numbers);
    SetColours(numbers, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, 1);
    std::vector<Row> rows = Square({0, 0, 1, 1});
    rows[1].corner = rows[3].corner = {1, 0, 0, 0}; // Below.
    const card::Mesh mesh = MeshOf(rows, Shape::Dome);
    card::Draw d = DrawOf(mesh, "dome", numbers);
    d.laid = card::Laid::Mixes;
    const Seen s = Render(*card, {d}, 0.5f);
    REQUIRE(s.good);
    for (std::uint32_t y = 0; y < SIDE; ++y)
    {
        // Pixel y lies y / 16 from the top.
        const float down = static_cast<float>(y) / SIDE, alpha = 1 - down;
        CHECK(Close(s.At(5, y), {down * alpha + 0.5f * down, 0.5f * down, alpha * alpha + 0.5f * down}));
    }
}

TEST_CASE("The sky stands at exactly the far end, whatever its corners say, and only where nothing else is")
{
    card::Card* const card = Here();
    if (!card)
        return;
    DomeNumbers dome{};
    PictureNumbers picture;
    // An eye that looks along y, and corners at all kinds of distances.
    const float rows[4][4] = {{1, 0, 0, 0}, {0, 0, 1, 0}, {0, 1.0001f, 0, -0.1f}, {0, 1, 0, 0}};
    std::memcpy(dome.toScreen, rows, sizeof(rows));
    std::memcpy(picture.toScreen, rows, sizeof(rows));
    SetColours(dome, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, 1);
    std::vector<Row> corners = Square();
    const float far[4] = {0.013f, 7, 3331, 91234.5f};
    for (int i = 0; i < 4; ++i)
        for (const int k : {0, 1, 2})
            corners[static_cast<std::size_t>(i)].place[static_cast<std::size_t>(k)] =
                k == 1 ? far[i]
                       : 1.3f * far[i] * corners[static_cast<std::size_t>(i)].place[static_cast<std::size_t>(k)];
    const card::Mesh domeMesh = MeshOf(corners, Shape::Dome), pictureMesh = MeshOf(corners, Shape::Picture);
    const card::Picture grey = OneDot({0.25f, 0.25f, 0.25f, 1});
    card::Draw second = DrawOf(pictureMesh, "picture", picture);
    second.pictures = {&grey, &grey};
    second.laid = card::Laid::AddsByAlpha;
    const Seen s = Render(*card, {DrawOf(domeMesh, "dome", dome), second});
    REQUIRE(s.good);
    CHECK(AllAtFarEnd(s));
    for (const std::uint32_t x : {0u, 7u, 15u})
        CHECK(Close(s.At(x, x), {1.25f, 0.25f, 0.25f}));

    // A thing before it: drops write their depth here.
    Drops thing{};
    SetBox(thing, {-1, 0, -1}, {1, 1, 1}, {0, 0, 0});
    StandUpright(thing, {0, -10, 0});
    std::vector<Row> half = Square();
    for (Row& r : half)
    {
        r.place = {r.place[0] < 0 ? -1.0f : 0.0f, 0, r.place[2]};
        r.start = {0, 0.5f, 0};
    }
    const card::Mesh thingMesh = MeshOf(half, Shape::Drops);
    const card::Picture white = OneDot({1, 1, 1, 1});
    const Seen covered = Render(*card, {DropsOf(thingMesh, thing, &white), DrawOf(domeMesh, "dome", dome), second});
    REQUIRE(covered.good);
    // The square goes from the left edge to the middle, or from the middle to the right edge.
    int sky = 0, things = 0;
    for (std::size_t i = 0; i < covered.depth.size(); ++i)
        (covered.depth[i] < 1 ? things : sky) += Close(covered.colour[3 * i + 1], covered.depth[i] < 1 ? 1 : 0.25f);
    CHECK(sky >= 112 && things >= 112);
    CHECK_EQ(sky + things, 256);
}

TEST_CASE("A picture in the sky: tint, solid, brightness, and the change into a second one")
{
    card::Card* const card = Here();
    if (!card)
        return;
    const struct
    {
        Four first, second;
        float share;
        Three tint;
        float solid, brightness, corner;
        Three want;
        float alpha;
    } tries[] = {{{0.5f, 0.5f, 0.5f, 1}, {}, 0, {1, 1, 1}, 1, 1, 1, {0.5f, 0.5f, 0.5f}, 1},
                 {{0.5f, 0.5f, 0.5f, 1}, {}, 0, {1, 0.5f, 0.25f}, 1, 1, 1, {0.5f, 0.25f, 0.125f}, 1},
                 {{0.5f, 0.5f, 0.5f, 1}, {}, 0, {1, 1, 1}, 0.5f, 1.5f, 1, {0.75f, 0.75f, 0.75f}, 0.5f},
                 {{0.5f, 1, 0.5f, 0.8f}, {}, 0, {1, 1, 1}, 0.5f, 3, 0.25f, {1.5f, 3, 1.5f}, 0.1f},
                 {{0.2f, 0.4f, 0.6f, 0.8f},
                  {1, 1, 1, 0},
                  0.25f,
                  {1, 0.5f, 0.25f},
                  1,
                  1.11f,
                  1,
                  {0.444f, 0.30525f, 0.19425f},
                  0.6f},
                 {{0.2f, 0.4f, 0.6f, 0.8f}, {1, 0, 1, 0.1f}, 1, {1, 1, 1}, 1, 1, 1, {1, 0, 1}, 0.1f}};
    for (const auto& t : tries)
    {
        PictureNumbers numbers;
        Flat(numbers);
        SetTint(numbers, {t.tint[0], t.tint[1], t.tint[2]}, t.brightness);
        numbers.solid = t.solid;
        numbers.second = t.share;
        const card::Mesh mesh = MeshOf(Square({1, 0, 0, t.corner}), Shape::Picture);
        const card::Picture first = OneDot(t.first), second = OneDot(t.second);
        card::Draw d = DrawOf(mesh, "picture", numbers);
        d.pictures = {&first, &second};
        const Seen plain = Render(*card, {d});
        REQUIRE(plain.good);
        CHECK(Close(plain.At(3, 9), t.want));
        CHECK(Close(plain.alpha[100], t.alpha));
        // Over a ground of 2: once added, once mixed.
        for (const bool adds : {true, false})
        {
            d.laid = adds ? card::Laid::AddsByAlpha : card::Laid::Mixes;
            const Seen laid = Render(*card, {d}, 2);
            REQUIRE(laid.good);
            const float left = adds ? 2 : 2 * (1 - t.alpha);
            Three want{};
            for (std::size_t k = 0; k < 3; ++k)
                want[k] = t.want[k] * t.alpha + left;
            CHECK(Close(laid.At(3, 9), want, 0.004f));
        }
    }
}

TEST_CASE("Clouds move along the second part of the picture place and repeat, and only the largest size is read")
{
    card::Card* const card = Here();
    if (!card)
        return;
    // Four rows of grey in the largest size; the smaller ones are red.
    card::Picture p;
    p.width = p.height = 4;
    p.levels = 3;
    for (int i = 0; i < 16 + 4 + 1; ++i)
    {
        const std::uint8_t grey = static_cast<std::uint8_t>(i / 4 * 60);
        for (const std::uint8_t b : {i < 16 ? grey : std::uint8_t{255}, i < 16 ? grey : std::uint8_t{0},
                                     i < 16 ? grey : std::uint8_t{0}, std::uint8_t{255}})
            p.bytes.push_back(b);
    }
    std::vector<Row> rows = Square();
    for (Row& r : rows)
        for (float& x : r.picturePlace)
            x *= 32; // Small on the screen: 8 dots of the picture for one pixel.
    const card::Mesh many = MeshOf(rows, Shape::Picture), once = MeshOf(Square(), Shape::Picture);
    PictureNumbers numbers;
    Flat(numbers);
    card::Draw d = DrawOf(many, "picture", numbers);
    d.pictures = {&p, &p};
    const Seen small = Render(*card, {d});
    REQUIRE(small.good);
    for (std::uint32_t i = 0; i < SIDE; ++i)
        CHECK(Close(small.At(i, 5)[0], small.At(i, 5)[1]));

    // A pixel is a quarter of a dot: pixel 2 of each four lies on the middle of a dot. The sizes from 0.25 on move it
    // by whole dots.
    for (const int by : {0, 1, 3, 5})
    {
        numbers.movesUpBy = 0.25f * static_cast<float>(by);
        card::Draw moved = DrawOf(once, "picture", numbers);
        moved.pictures = {&p, &p};
        const Seen s = Render(*card, {moved});
        REQUIRE(s.good);
        for (int dot = 0; dot < 4; ++dot)
            CHECK(Close(s.At(6, static_cast<std::uint32_t>(4 * dot + 2))[0],
                        static_cast<float>((dot + by) % 4 * 60) / 255, 0.004f));
    }
}

TEST_CASE("Stars come in above the horizon")
{
    card::Card* const card = Here();
    if (!card)
        return;
    PictureNumbers numbers;
    SetFade(numbers, {0, 0, 1, 0}, 0);
    numbers.solid = 0.5f;
    std::vector<Row> rows = Square();
    const float heights[8] = {-3, 0, 1, 3.5f, 5, 7, 9, 100}, want[8] = {0, 0, 1 / 7.0f, 0.5f, 5 / 7.0f, 1, 1, 1};
    rows.resize(8, rows[0]);
    for (std::size_t i = 0; i < 8; ++i)
        rows[i].place = {1, 2, heights[i]};
    const card::Mesh mesh = MeshOf(rows, Shape::Picture);
    std::vector<float> seen;
    REQUIRE(Corners(*card, DrawOf(mesh, "picture", numbers), seen));
    for (std::size_t i = 0; i < 8; ++i)
        CHECK(Close(seen[FLOATS * i + 6], 0.5f * want[i]));
}

TEST_CASE("Drops stand where plain mathematics puts them")
{
    card::Card* const card = Here();
    if (!card)
        return;
    std::mt19937 random(7);
    const auto any = [&](double from, double to)
    { return from + (to - from) * static_cast<double>(random()) / 4294967296.0; };
    using V = std::array<double, 3>;
    const auto dot = [](const V& a, const V& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    const auto unit = [&](V a)
    {
        const double length = std::sqrt(dot(a, a));
        return V{a[0] / length, a[1] / length, a[2] / length};
    };
    for (int layer = 0; layer < 24; ++layer)
    {
        const bool upright = layer % 2 == 0, turns = layer % 3 == 0;
        float low[3], high[3], eye[3], up[3];
        double moved[3];
        for (int i = 0; i < 3; ++i)
        {
            low[i] = static_cast<float>(any(-900, -100));
            high[i] = static_cast<float>(any(100, 900));
            eye[i] = static_cast<float>(any(-50, 50));
            moved[i] = any(-1e6, 1e6);
        }
        const V upWant = upright ? V{0, 0, 1} : unit({any(-0.3, 0.3), any(-0.3, 0.3), 1});
        for (std::size_t i = 0; i < 3; ++i)
            up[i] = static_cast<float>(upWant[i]);
        const double turned = turns ? any(-100, 100) : 0;
        Drops drops{};
        SetBox(drops, low, high, moved);
        if (upright)
            StandUpright(drops, eye);
        else
            FaceEye(drops, eye, up);
        if (turns)
            SetTurned(drops, turned);

        std::vector<Row> rows;
        for (int i = 0; i < 100; ++i)
        {
            Row r{};
            for (std::size_t k = 0; k < 3; ++k)
            {
                r.place[k] = static_cast<float>(any(-40, 40));
                r.start[k] = static_cast<float>(any(-900, 900));
            }
            r.picturePlace[0] = static_cast<float>(i);
            rows.push_back(r);
        }
        const card::Mesh mesh = MeshOf(rows, Shape::Drops);
        std::vector<float> seen;
        REQUIRE(Corners(*card, DropsOf(mesh, drops, nullptr), seen));
        double worst = 0, worstShown = 0;
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            V drop, away, toEye;
            for (std::size_t k = 0; k < 3; ++k)
            {
                const double size = double{high[k]} - low[k], from = rows[i].start[k] + moved[k] - low[k];
                drop[k] = low[k] + from - size * std::floor(from / size);
                away[k] = (drop[k] - low[k]) / size - 0.5;
                toEye[k] = eye[k] - drop[k];
            }
            if (upright)
                toEye[2] = 0;
            toEye = unit(toEye);
            const V right =
                unit({upWant[1] * toEye[2] - upWant[2] * toEye[1], upWant[2] * toEye[0] - upWant[0] * toEye[2],
                      upWant[0] * toEye[1] - upWant[1] * toEye[0]});
            const double angle = turns ? turned + rows[i].start[0] : 0, c = std::cos(angle), s = std::sin(angle);
            const double x = rows[i].place[0], y = rows[i].place[1], z = rows[i].place[2];
            for (std::size_t k = 0; k < 3; ++k)
            {
                const double want = drop[k] + right[k] * (x * c + z * s) + toEye[k] * y + upWant[k] * (z * c - x * s);
                worst = std::max(worst, std::fabs(want - seen[FLOATS * i + k]));
            }
            const double left = std::max(1 - std::sqrt(dot(away, away)), 0.0);
            worstShown = std::max(worstShown, std::fabs(left * left - seen[FLOATS * i + 6]));
            CHECK_EQ(seen[FLOATS * i + 4], static_cast<float>(i));
        }
        CHECK(worst < 0.02);
        CHECK(worstShown < 1e-4);
    }
}

TEST_CASE("A flake that turned by 0.5 goes to the right and down, and drops get thin toward the walls of the box")
{
    card::Card* const card = Here();
    if (!card)
        return;
    Drops drops{};
    SetBox(drops, {-10, -10, -10}, {10, 10, 10}, {0, 0, 0});
    // The eye looks from y = -1000, so x is to the right.
    FaceEye(drops, {0, -1000, 0}, {0, 0, 1});
    SetTurned(drops, 0.5);
    Row r{};
    r.place = {1, 0, 0};
    std::vector<Row> rows(8, r);
    const float at[8] = {0, 0.1f, 0.25f, 0.4f, 0.499999f, 0, 0, 0},
                want[8] = {1, 0.81f, 0.5625f, 0.36f, 0.25f, 1, 1, 1};
    for (std::size_t i = 0; i < 8; ++i)
        rows[i].start[2] = 20 * at[i];
    rows[7].start = {9.99999f, 9.99999f, 9.99999f};
    const card::Mesh mesh = MeshOf(rows, Shape::Drops);
    std::vector<float> seen;
    REQUIRE(Corners(*card, DropsOf(mesh, drops, nullptr), seen));
    CHECK(Close(seen[0], 0.8776f));
    CHECK(Close(seen[2], -0.4794f));
    for (std::size_t i = 0; i < 7; ++i)
        CHECK(Close(seen[FLOATS * i + 6], want[i]));
    CHECK(Close(seen[FLOATS * 7 + 6], 0.0179f));
}

TEST_CASE("The colour of a drop: the picture and the light of the sky, held at 1; and a program can make it thinner")
{
    card::Card* const card = Here();
    if (!card)
        return;
    // One drop over the whole picture, in the middle of a box that begins here.
    Drops drops{};
    SetBox(drops, {-1, 0, -1}, {1, 1, 1}, {0, 0, 0});
    StandUpright(drops, {0, -10, 0});
    const float sky[3] = {0.3f, 0.3f, 0.3f};
    std::memcpy(drops.skyLight, sky, sizeof(sky));
    std::vector<Row> rows = Square();
    for (Row& r : rows)
    {
        r.place[1] = 0;
        r.start = {0, 0.5f, 0};
    }
    const card::Mesh mesh = MeshOf(rows, Shape::Drops);
    const card::Picture p = OneDot({0.4f, 0.5f, 0.9f, 0.5f});
    card::Draw d = DropsOf(mesh, drops, &p);
    d.laid = card::Laid::Covers;
    const Seen s = Render(*card, {d});
    REQUIRE(s.good);
    CHECK(Close(s.At(8, 8), {0.7f, 0.8f, 1}));
    CHECK(Close(s.alpha[100], 0.5f));
    CHECK(Close(s.depth[100], 0.5f));

    // Two of them over a ground of 0, the far one last: without written depth both are seen.
    for (Row& r : rows)
        r.start[1] = 0.75f;
    const card::Mesh behind = MeshOf(rows, Shape::Drops);
    card::Draw two[2] = {DropsOf(mesh, drops, &p), DropsOf(behind, drops, &p)};
    two[0].writesDepth = two[1].writesDepth = false;
    const Seen both = Render(*card, {two[0], two[1]});
    REQUIRE(both.good);
    const float first = 0.5f, second = 0.5f * 0.5625f; // Three quarters of the box: a quarter from its middle.
    CHECK(Close(both.At(8, 8)[0], 0.7f * (first * (1 - second) + second)));
    CHECK(AllAtFarEnd(both));

    // The wall of tests/openings stands at 100. Everything as far away as w says.
    for (const float far : {20.0f, 75.0f, 90.0f, 120.0f})
    {
        card::Draw opened = d;
        const float toScreen[4][4] = {{far, 0, 0, 0}, {0, 0, far, 0}, {0, 0, 0, 0.5f * far}, {0, 0, 0, far}};
        std::memcpy(opened.numbers.data(), toScreen, sizeof(toScreen));
        opened.pixel = "opened_drops.frag";
        const Seen thin = Render(*card, {opened});
        REQUIRE(thin.good);
        CHECK(Close(thin.At(8, 8), {0.7f, 0.8f, 1}));
        CHECK(Close(thin.alpha[100], 0.5f * std::min(std::max((100 - far) / 50, 0.0f), 1.0f)));
    }
}
