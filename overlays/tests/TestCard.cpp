// The shaders on a graphics card, with made-up small things. Without a card everything passes, unless SEPTIM_CARD is
// set.
#include "Card.h"
#include "Check.h"
#include "septim/overlays/Overlays.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace septim::overlays;

namespace
{
card::Card* Here()
{
    static std::string error;
    static const std::unique_ptr<card::Card> found = card::Card::Find(OVERLAYS_COMPILED, error);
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
constexpr std::uint32_t SIDE = 16;

struct Row
{
    Three place, facing;
    float picturePlace[2];
    Four colour;
};

// A square over the whole picture, seen from the front: x across, z up, y the depth from 0 to 1.
std::vector<Row> Square(float depth = 0.5f, Four colour = {1, 1, 1, 1}, Three facing = {0, -1, 0})
{
    std::vector<Row> rows;
    for (const auto& [u, v] : {std::array<float, 2>{0, 0}, {0, 1}, {1, 0}, {1, 1}})
        rows.push_back({{2 * u - 1, depth, 1 - 2 * v}, facing, {u, v}, colour});
    return rows;
}

card::Mesh MeshOf(const std::vector<Row>& rows)
{
    card::Mesh m;
    m.rowBytes = sizeof(Row);
    m.values = {{PLACE, 3, offsetof(Row, place)},
                {PICTURE_PLACE, 2, offsetof(Row, picturePlace)},
                {FACING, 3, offsetof(Row, facing)},
                {CORNER_COLOUR, 4, offsetof(Row, colour)}};
    m.rows.resize(rows.size() * sizeof(Row));
    std::memcpy(m.rows.data(), rows.data(), m.rows.size());
    for (std::size_t i = 0; i + 3 < rows.size(); i += 4)
        for (const std::size_t k : {0, 1, 2, 2, 1, 3})
            m.triangles.push_back(static_cast<std::uint16_t>(i + k));
    return m;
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

// `far`: the w of everything.
card::Draw DrawOf(const card::Mesh& mesh, const card::Picture& picture, std::uint32_t has, const Small* small = nullptr,
                  const Light* light = nullptr, float far = 1)
{
    SmallNumbers numbers{};
    const float rows[4][4] = {{far, 0, 0, 0}, {0, 0, far, 0}, {0, far, 0, 0}, {0, 0, 0, far}};
    std::memcpy(numbers.toScreen, rows, sizeof(rows));
    numbers.has = has;
    card::Draw d;
    d.rows.assign(100, 1e9f);
    Rows all(d.rows.data(), d.rows.size() * 4);
    all.Put(Small{}); // Something else comes first.
    if (light)
        numbers.light = all.Put(*light);
    if (small)
        numbers.small = all.Put(*small);
    d.numbers.resize(sizeof(numbers));
    std::memcpy(d.numbers.data(), &numbers, sizeof(numbers));
    d.vertex = "small.vert";
    d.pixel = "small.frag";
    d.mesh = &mesh;
    d.pictures.push_back(&picture);
    return d;
}

struct Seen
{
    std::vector<float> colour, depth, alpha;
    bool good = false;
    Four At(std::uint32_t x, std::uint32_t y) const
    {
        const std::size_t i = std::size_t{y} * SIDE + x;
        return {colour.at(3 * i), colour.at(3 * i + 1), colour.at(3 * i + 2), alpha.at(i)};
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

bool Close(float a, float b) { return std::fabs(a - b) <= 0.002f; }
bool Close(const Four& a, const Four& b)
{
    return Close(a[0], b[0]) && Close(a[1], b[1]) && Close(a[2], b[2]) && Close(a[3], b[3]);
}
} // namespace

TEST_CASE("The colour and alpha of a small thing, lit or not, with corner colours or without")
{
    card::Card* const card = Here();
    if (!card)
        return;
    const card::Picture white = OneDot({1, 1, 1, 1}), half = OneDot({0.5f, 1, 0.5f, 0.5f});
    const card::Mesh mesh = MeshOf(Square(0.5f, {0.5f, 0.25f, 1, 0.6f}));
    Small small;
    small.ownColour[0] = 0.1f;
    small.ownColour[1] = 0.9f;
    small.solid = 0.3f;
    small.sunWay[1] = -0.5f; // At 60 degrees.
    small.sunWay[2] = 0.8660254f;
    Light light{};
    const float sky[3] = {0.2f, 0.4f, 0.1f}, sun[3] = {0.4f, 0.4f, 1};
    std::memcpy(light.sky, sky, sizeof(sky));
    std::memcpy(light.sun, sun, sizeof(sun));
    const struct
    {
        std::uint32_t has;
        const Light* light;
        Four want; // Before the picture.
    } tries[] = {{0, &light, {1, 1, 1, 1}},
                 {CORNER_COLOURS, &light, {0.5f, 0.25f, 1, 0.6f}},
                 {LIT, &light, {0.5f, 1, 0.6f, 0.3f}}, // Green is held at 1.
                 {LIT | CORNER_COLOURS, &light, {0.3f, 1, 0.6f, 0.6f}},
                 {LIT, nullptr, {0.1f, 0.9f, 0, 0.3f}}, // As a flame: only its own colour.
                 {LIT | CORNER_COLOURS, nullptr, {0.1f, 0.9f, 0, 0.6f}}};
    for (const auto& t : tries)
    {
        const Seen plain = Render(*card, {DrawOf(mesh, white, t.has, &small, t.light)});
        const Seen seen = Render(*card, {DrawOf(mesh, half, t.has, &small, t.light)});
        REQUIRE(plain.good && seen.good);
        CHECK(Close(plain.At(8, 8), t.want));
        CHECK(Close(seen.At(8, 8), {0.5f * t.want[0], t.want[1], 0.5f * t.want[2], 0.5f * t.want[3]}));
    }

    // A facing that looks away from the sun gets only the sky.
    const card::Mesh away = MeshOf(Square(0.5f, {1, 1, 1, 1}, {0, 1, 0}));
    small.ownColour[0] = small.ownColour[1] = 0;
    const Seen dark = Render(*card, {DrawOf(away, white, LIT, &small, &light)});
    REQUIRE(dark.good);
    CHECK(Close(dark.At(8, 8), {0.2f, 0.4f, 0.1f, 0.3f}));
}

TEST_CASE("The places in the picture turn and shift")
{
    card::Card* const card = Here();
    if (!card)
        return;
    // Four dots: black, red, green, and red with green.
    card::Picture p;
    p.width = p.height = 2;
    for (int i = 0; i < 4; ++i)
        for (const int b : {i & 1 ? 255 : 0, i & 2 ? 255 : 0, 0, 255})
            p.bytes.push_back(static_cast<std::uint8_t>(b));
    const card::Mesh mesh = MeshOf(Square());
    Small small;
    const float turned[2][4] = {{0, 1, 0, 0}, {-1, 0, 1, 0}}; // Across comes from down, down from across turned round.
    std::memcpy(small.pictureTurned, turned, sizeof(turned));
    const Seen plain = Render(*card, {DrawOf(mesh, p, 0)}),
               other = Render(*card, {DrawOf(mesh, p, PICTURE_TURNED, &small)});
    REQUIRE(plain.good && other.good);
    // Pixels 4 and 12 lie on the middles of the dots.
    CHECK(Close(plain.At(12, 4), {1, 0, 0, 1}));
    CHECK(Close(plain.At(4, 12), {0, 1, 0, 1}));
    CHECK(Close(other.At(4, 4), {0, 1, 0, 1}));
    CHECK(Close(other.At(12, 4), {0, 0, 0, 1}));
    CHECK(Close(other.At(4, 12), {1, 1, 0, 1}));
    CHECK(Close(other.At(12, 12), {1, 0, 0, 1}));
}

TEST_CASE("Small things in one draw lie over each other in their order, and hide behind nearer things")
{
    card::Card* const card = Here();
    if (!card)
        return;
    const card::Picture white = OneDot({1, 1, 1, 1});
    // The near one comes first: the far one still lies over it.
    std::vector<Row> rows = Square(0.3f, {1, 0, 0, 0.5f}), second = Square(0.6f, {0, 1, 0, 0.5f});
    rows.insert(rows.end(), second.begin(), second.end());
    const card::Mesh two = MeshOf(rows), wall = MeshOf(Square(0.4f, {0, 0, 1, 1}));
    card::Draw d = DrawOf(two, white, CORNER_COLOURS);
    d.writesDepth = false;
    const struct
    {
        card::Laid laid;
        Three open, behind; // Over nothing, and where a blue wall stands between the two.
    } tries[] = {{card::Laid::Mixes, {0.25f, 0.5f, 0}, {0.5f, 0, 0.5f}},
                 {card::Laid::AddsByAlpha, {0.5f, 0.5f, 0}, {0.5f, 0, 1}},
                 {card::Laid::Adds, {1, 1, 0}, {1, 0, 1}}};
    for (const auto& t : tries)
    {
        d.laid = t.laid;
        const Seen open = Render(*card, {d}), behind = Render(*card, {DrawOf(wall, white, CORNER_COLOURS), d});
        REQUIRE(open.good && behind.good);
        const Four a = open.At(8, 8), b = behind.At(8, 8);
        CHECK(Close(a, {t.open[0], t.open[1], t.open[2], a[3]}));
        CHECK(Close(b, {t.behind[0], t.behind[1], t.behind[2], b[3]}));
        CHECK(std::all_of(open.depth.begin(), open.depth.end(), [](float z) { return z >= 1; }));
    }
}

TEST_CASE("The cut-off leaves out that alpha and less, and a program can thin small things")
{
    card::Card* const card = Here();
    if (!card)
        return;
    const card::Picture white = OneDot({1, 1, 1, 1});
    for (const int alpha : {83, 84, 85})
    {
        const card::Mesh mesh = MeshOf(Square(0.5f, {1, 1, 1, static_cast<float>(alpha) / 255}));
        card::Draw d = DrawOf(mesh, white, CORNER_COLOURS);
        const float cutOff = CutOffFor(84);
        std::memcpy(d.numbers.data() + offsetof(SmallNumbers, cutOff), &cutOff, sizeof(cutOff));
        d.pixel = "small_holes.frag";
        const Seen s = Render(*card, {d});
        REQUIRE(s.good);
        CHECK_EQ(s.depth[100] < 1, alpha > 84);
    }
    // tests/openings: a wall at 100, and no alpha from a half on.
    for (const float far : {20.0f, 75.0f, 120.0f})
        for (const float alpha : {0.4f, 0.6f})
        {
            const card::Mesh mesh = MeshOf(Square(0.5f, {1, 1, 1, alpha}));
            card::Draw d = DrawOf(mesh, white, CORNER_COLOURS, nullptr, nullptr, far);
            d.pixel = "opened_small.frag";
            const Seen s = Render(*card, {d});
            REQUIRE(s.good);
            CHECK_EQ(s.depth[100] < 1, alpha < 0.5f);
            if (alpha < 0.5f)
                CHECK(Close(s.alpha[100], alpha * std::min(std::max((100 - far) / 50, 0.0f), 1.0f)));
        }
}
