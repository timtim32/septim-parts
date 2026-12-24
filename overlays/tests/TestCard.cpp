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

// ---- What is a thing drawn once more ----

namespace
{
struct ThingRow
{
    Three place, facing, right, up, colour;
    float picturePlace[2];
    float weights[3];
    std::uint8_t bones[4];
};

// A square of `half` units to each side that fills the picture, seen from the front as Square is. It faces the eye,
// turned by so many degrees to the right: only its facing, not its place.
card::Mesh Wall(float half, float degrees = 0, Three colour = {1, 1, 1})
{
    const float turn = degrees * 3.14159265f / 180, c = std::cos(turn), s = std::sin(turn);
    std::vector<ThingRow> rows;
    for (const auto& [u, v] : {std::array<float, 2>{0, 0}, {0, 1}, {1, 0}, {1, 1}})
        rows.push_back({{half * (2 * u - 1), 0.5f, half * (1 - 2 * v)},
                        {s, -c, 0},
                        {c, s, 0},
                        {0, 0, 1},
                        colour,
                        {u, v},
                        {1, 0, 0},
                        {0, 0, 0, 0}});
    card::Mesh m;
    m.rowBytes = sizeof(ThingRow);
    m.values = {{PLACE, 3, offsetof(ThingRow, place)},           {PICTURE_PLACE, 2, offsetof(ThingRow, picturePlace)},
                {FACING, 3, offsetof(ThingRow, facing)},         {septim::things::RIGHT, 3, offsetof(ThingRow, right)},
                {septim::things::UP, 3, offsetof(ThingRow, up)}, {CORNER_COLOUR, 3, offsetof(ThingRow, colour)}};
    m.rows.resize(rows.size() * sizeof(ThingRow));
    std::memcpy(m.rows.data(), rows.data(), m.rows.size());
    m.triangles = {0, 1, 2, 2, 1, 3};
    return m;
}

// `put` gives the row of what lies over the thing.
template <class F>
card::Draw Over(const card::Mesh& mesh, float half, const char* vertex, const char* pixel,
                std::vector<const card::Picture*> pictures, F put, std::uint32_t has = 0, float far = 1)
{
    ThingNumbers numbers{};
    const float a = far / half;
    const float rows[4][4] = {{a, 0, 0, 0}, {0, 0, a, 0}, {0, far, 0, 0}, {0, 0, 0, far}};
    std::memcpy(numbers.toScreen, rows, sizeof(rows));
    card::Draw d;
    d.rows.assign(400, 1e9f);
    Rows all(d.rows.data(), d.rows.size() * 4);
    Light light{};
    light.fog[1] = 1;
    SetFog(light, 10, 30);
    numbers.light = all.Put(light);
    numbers.thing = put(all);
    const float bone[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    numbers.firstBone = all.PutBones(bone, 1);
    numbers.has = has;
    d.numbers.resize(sizeof(numbers));
    std::memcpy(d.numbers.data(), &numbers, sizeof(numbers));
    d.vertex = vertex;
    d.pixel = pixel;
    d.mesh = &mesh;
    d.pictures = std::move(pictures);
    return d;
}

const Four FLAT = {0.5f, 0.5f, 1, 1}; // Bumps.

// Dots of floats, read without smoothing.
card::Picture Dots(std::uint32_t width, std::uint32_t height, const std::vector<Four>& dots, std::uint32_t levels = 1)
{
    card::Picture p;
    p.kind = card::Kind::Floats;
    p.width = width;
    p.height = height;
    p.levels = levels;
    p.bytes.resize(dots.size() * sizeof(Four));
    std::memcpy(p.bytes.data(), dots.data(), p.bytes.size());
    return p;
}
} // namespace

TEST_CASE("The edge of a glow by its angle, below 0 too, with the pattern on top")
{
    card::Card* const card = Here();
    if (!card)
        return;
    const card::Picture flat = OneDot(FLAT), pattern = OneDot({0.5f, 0, 0.25f, 0.5f});
    Glow glow;
    const Four edge = {-0.8f, 0.4f, 0, 0.5f};
    std::memcpy(glow.edge, edge.data(), sizeof(edge));
    glow.eye[1] = -100000; // So far away that the way to it is the same everywhere.
    // From the front, and with the facing turned away: that is as from the front.
    const struct
    {
        float degrees, narrow, want;
    } tries[] = {{0, 1, 0},  {60, 1, 0.5f},  {60, 2, 0.25f}, {60, 0.75f, 0.595f},
                 {90, 3, 1}, {120, 1, 0.5f}, {180, 1, 0}};
    for (const auto& t : tries)
    {
        const card::Mesh mesh = Wall(1, t.degrees);
        glow.edgeNarrow = t.narrow;
        glow.fill[3] = 0;
        const auto put = [&](Rows& rows) { return rows.Put(glow); };
        const Seen s = Render(*card, {Over(mesh, 1, "glow_thing.vert", "glow.frag", {nullptr, &flat, &pattern}, put)});
        REQUIRE(s.good);
        CHECK(Close(s.At(8, 8), {-0.8f * t.want, 0.4f * t.want, 0, 0.5f * t.want}));

        glow.fill[0] = 0.1f;
        glow.fill[3] = 0.4f; // A strength of 0.2 with that of the picture.
        const Seen on = Render(*card, {Over(mesh, 1, "glow_thing.vert", "glow.frag", {nullptr, &flat, &pattern}, put)});
        REQUIRE(on.good);
        CHECK(Close(on.At(8, 8), {-0.8f * t.want + 0.12f, 0.4f * t.want, 0.05f, 0.5f * t.want + 0.2f}));
    }
    // Fog takes the colour, not the alpha. It is all there from 30 on.
    glow.fill[3] = 0;
    glow.edgeNarrow = 1;
    const card::Mesh mesh = Wall(1, 60);
    const Seen s = Render(*card, {Over(
                                     mesh, 1, "glow_thing.vert", "glow.frag", {nullptr, &flat, &pattern},
                                     [&](Rows& rows) { return rows.Put(glow); }, septim::things::FOG, 40)});
    REQUIRE(s.good);
    CHECK(Close(s.At(8, 8), {0, 1, 0, 0.25f}));
}

TEST_CASE("A glow lands on the corners of the thing or the body, to the last bit")
{
    card::Card* const card = Here();
    if (!card)
        return;
    // Numbers that do not come out round, and two bones that turn.
    card::Mesh mesh = Wall(1);
    std::vector<ThingRow> rows(300);
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        const float a = static_cast<float>(i) * 0.731f;
        ThingRow& r = rows[i];
        r = {};
        r.place = {17.3f * std::sin(a), 9.1f * std::cos(1.7f * a), 0.377f * static_cast<float>(i)};
        r.facing = {std::sin(a), std::cos(a), 0};
        r.right = {std::cos(a), -std::sin(a), 0};
        r.up = {0, 0, 1};
        r.weights[0] = 0.5f + 0.5f * std::sin(3 * a);
        r.weights[1] = 1 - r.weights[0];
        r.bones[1] = 1;
    }
    mesh.rows.resize(rows.size() * sizeof(ThingRow));
    std::memcpy(mesh.rows.data(), rows.data(), mesh.rows.size());
    mesh.values.push_back({WEIGHTS, 3, offsetof(ThingRow, weights)});
    mesh.values.push_back({BONES, 0, offsetof(ThingRow, bones)});
    for (const bool body : {false, true})
    {
        card::Draw d = Over(mesh, 1, "", "", {}, [](Rows& r) { return r.Put(Glow{}); });
        Rows more(d.rows.data(), d.rows.size() * 4);
        const float bones[24] = {0.8f, -0.6f, 0,    3.1f, 0.6f, 0.8f, 0, -7.7f, 0,     0, 1,    0.1f,
                                 0.6f, 0,     0.8f, 1.3f, 0,    1,    0, 2.9f,  -0.8f, 0, 0.6f, 5.3f};
        ThingNumbers numbers;
        std::memcpy(&numbers, d.numbers.data(), sizeof(numbers));
        more.Put(Light{});
        numbers.thing = more.Put(Glow{});
        numbers.firstBone = more.PutBones(bones, 2);
        const float toScreen[4][4] = {{0.813871562f, 0.0867464468f, 0, 13.7f},
                                      {-0.0402735062f, 0.377845883f, 1.40458643f, 3.3f},
                                      {-0.102310374f, 0.959896743f, -0.261154056f, 290.1f},
                                      {-0.102306761f, 0.959862888f, -0.261144847f, 300.1f}};
        std::memcpy(numbers.toScreen, toScreen, sizeof(toScreen));
        std::memcpy(d.numbers.data(), &numbers, sizeof(numbers));
        std::vector<float> glow, thing;
        std::string error;
        d.vertex = body ? "seen_glow_body.vert" : "seen_glow_thing.vert";
        REQUIRE(card->Corners(d, 28, glow, error));
        d.vertex = body ? "seen_body.vert" : "seen_thing.vert";
        REQUIRE(card->Corners(d, 22, thing, error));
        int other = 0;
        for (std::size_t i = 0; i < rows.size(); ++i)
            other += std::memcmp(&glow[28 * i], &thing[22 * i], 16) != 0;
        CHECK_EQ(other, 0);
        CHECK(glow[28 * 7] != glow[28 * 8]);
        CHECK(std::memcmp(&glow[28 * 7 + 22], rows[7].place.data(), 12) == 0); // Before the bones.
    }
}

TEST_CASE("The pattern of a glow lies around the thing, and closes without a seam")
{
    card::Card* const card = Here();
    if (!card)
        return;
    // Four dots around and two up, each with a colour of its own. Every smaller level is white.
    std::vector<Four> dots;
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 4; ++x)
            dots.push_back({0.1f * static_cast<float>(x), 0.1f * static_cast<float>(y), 0, 1});
    dots.insert(dots.end(), {{1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1, 1, 1}});
    const card::Picture pattern = Dots(4, 2, dots, 3), flat = OneDot(FLAT);
    // Seen from above, with the middle of the thing in the middle of the picture: x to the right, y up. The height is
    // the same everywhere.
    std::vector<ThingRow> rows;
    for (const auto& [u, v] : {std::array<float, 2>{0, 0}, {0, 1}, {1, 0}, {1, 1}})
        rows.push_back({{2 * u - 1, 1 - 2 * v, 10}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}, {1, 1, 1}, {u, v}, {1, 0, 0}, {}});
    card::Mesh mesh = Wall(1);
    std::memcpy(mesh.rows.data(), rows.data(), mesh.rows.size());
    Glow glow;
    glow.fill[3] = 1;
    glow.eye[2] = 100;
    for (const float moved : {0.0f, 0.5f})
    {
        glow.patternMoved[0] = moved;
        glow.patternMoved[1] = moved;
        card::Draw d = Over(mesh, 1, "glow_thing.vert", "glow.frag", {nullptr, &flat, &pattern},
                            [&](Rows& r) { return r.Put(glow); });
        ThingNumbers numbers;
        std::memcpy(&numbers, d.numbers.data(), sizeof(numbers));
        const float up[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 0, 0.5f}, {0, 0, 0, 1}};
        std::memcpy(numbers.toScreen, up, sizeof(up));
        std::memcpy(d.numbers.data(), &numbers, sizeof(numbers));
        const Seen s = Render(*card, {d});
        REQUIRE(s.good);
        for (std::uint32_t y = 0; y < SIDE; ++y)
            for (std::uint32_t x = 0; x < SIDE; ++x)
            {
                // The card draws half a pixel to the right and down.
                const float px = static_cast<float>(x) / 8 - 1, py = 1 - static_cast<float>(y) / 8;
                if (x < 1 || y < 1 || px * px + py * py < 0.2f)
                    continue; // Close to the middle it does get smaller.
                // Twice in a full turn: from +y by +x to -y it goes from 0 to 1.
                const float around = std::atan2(px, py) / 3.14159265f + 2 + moved,
                            place = 4 * (around - std::floor(around));
                if (std::fabs(place - std::round(place)) < 0.01f)
                    continue; // Between two dots.
                const float want = 0.1f * std::floor(place),
                            high = moved > 0 ? 0.1f : 0; // Up: 0.25, and what it moved.
                CHECK(Close(s.At(x, y), {want, high, 0, 1}));
            }
    }
}

TEST_CASE("A mirror counts the alpha of the bumps, its strength and the corner colour")
{
    card::Card* const card = Here();
    if (!card)
        return;
    card::Picture around = OneDot({0.8f, 0.4f, 2, 1});
    around.cube = true;
    const card::Picture bumps = OneDot({0.5f, 0.5f, 1, 0.5f});
    const card::Mesh mesh = Wall(1, 0, {1, 0.5f, 0.25f});
    Mirror mirror{};
    mirror.toWorld[0][0] = mirror.toWorld[1][1] = mirror.toWorld[2][2] = 1;
    mirror.eye[1] = -10;
    mirror.strength = 0.5f;
    for (const bool colours : {false, true})
    {
        const Seen s =
            Render(*card, {Over(
                              mesh, 1, "thing.vert", "mirror.frag", {nullptr, &bumps, &around}, [&](Rows& rows)
                              { return rows.Put(mirror); }, colours ? septim::things::CORNER_COLOURS : 0)});
        REQUIRE(s.good);
        const Four a = s.At(8, 8);
        CHECK(Close(a, colours ? Four{0.2f, 0.05f, 0.125f, a[3]} : Four{0.2f, 0.1f, 0.5f, a[3]}));
    }

    // Which way it looks. Every side of the cube has a left half in red and a right half in green. The way straight
    // back at the eye, along -y, lies between them; one that leans to +x is to the right on that side.
    card::Picture halves = Dots(2, 2, {{1, 0, 0, 1}, {0, 1, 0, 1}, {1, 0, 0, 1}, {0, 1, 0, 1}});
    halves.cube = true;
    mirror.strength = 1;
    mirror.eye[1] = -1000;
    // The wall leans by 5 degrees, and the bumps lean the other way: by 26.6 degrees as they stand, by 2.9 as a tenth.
    // So the wall wins.
    const card::Picture against = OneDot({0.25f, 0.5f, 1, 1});
    for (const float degrees : {-5.0f, 5.0f})
    {
        const card::Mesh leans = Wall(1, degrees);
        const card::Picture other = degrees > 0 ? against : OneDot({0.75f, 0.5f, 1, 1});
        const Seen s = Render(*card, {Over(leans, 1, "thing.vert", "mirror.frag", {nullptr, &other, &halves},
                                           [&](Rows& rows) { return rows.Put(mirror); })});
        REQUIRE(s.good);
        CHECK(Close(s.At(8, 8)[degrees > 0 ? 1 : 0], 1));
    }
}

TEST_CASE("Blood on a body: its quarter, and an alpha by the strength twice")
{
    card::Card* const card = Here();
    if (!card)
        return;
    const card::Picture four = Dots(2, 2, {{0.8f, 0, 0, 1}, {0, 0.8f, 0, 1}, {0, 0, 0.8f, 1}, {0.4f, 0.4f, 0, 0.5f}});
    struct BloodRow
    {
        Three place, stain, weights;
        std::uint8_t bones[4];
    };
    std::vector<BloodRow> rows;
    // The stain goes further than its edge: there the edge goes on.
    for (const auto& [u, v] : {std::array<float, 2>{0, 0}, {0, 1}, {1, 0}, {1, 1}})
        rows.push_back({{2 * u - 1, 0.5f, 1 - 2 * v}, {3 * u - 1, 3 * v - 1, 0.5f}, {1, 0, 0}, {1, 0, 0, 0}});
    card::Mesh mesh;
    mesh.rowBytes = sizeof(BloodRow);
    mesh.values = {{PLACE, 3, offsetof(BloodRow, place)},
                   {PICTURE_PLACE, 3, offsetof(BloodRow, stain)},
                   {WEIGHTS, 3, offsetof(BloodRow, weights)},
                   {BONES, 0, offsetof(BloodRow, bones)}};
    mesh.rows.resize(rows.size() * sizeof(BloodRow));
    std::memcpy(mesh.rows.data(), rows.data(), mesh.rows.size());
    mesh.triangles = {0, 1, 2, 2, 1, 3};
    BloodNumbers numbers{};
    const float toScreen[4][4] = {{1, 0, 0, 0}, {0, 0, 1, 0}, {0, 1, 0, 0}, {0, 0, 0, 1}};
    std::memcpy(numbers.toScreen, toScreen, sizeof(toScreen));
    card::Draw d;
    d.rows.assign(100, 1e9f);
    Rows all(d.rows.data(), d.rows.size() * 4);
    // The second bone moves everything to the right by half of the picture.
    const float bones[24] = {1, 0, 0, 9, 0, 1, 0, 9, 0, 0, 1, 9, 1, 0, 0, 1, 0, 1, 0, 0, 0, 0, 1, 0};
    numbers.firstBone = all.PutBones(bones, 2);
    d.vertex = "blood.vert";
    d.pixel = "blood.frag";
    d.mesh = &mesh;
    d.pictures = {nullptr, nullptr, &four};
    const Four want[] = {{0.8f, 0, 0, 1}, {0, 0.8f, 0, 1}, {0, 0, 0.8f, 1}, {0.4f, 0.4f, 0, 0.5f}};
    for (std::uint32_t q = 0; q < 4; ++q)
    {
        numbers.quarter = q;
        numbers.strength = 0.8f; // 0.4 with that of the corners.
        d.numbers.resize(sizeof(numbers));
        std::memcpy(d.numbers.data(), &numbers, sizeof(numbers));
        d.laid = card::Laid::Covers;
        const Seen s = Render(*card, {d});
        REQUIRE(s.good);
        CHECK(s.depth[8 * SIDE + 4] >= 1); // The bone has moved it.
        for (const std::uint32_t x : {9u, 12u, 15u})
            CHECK(Close(s.At(x, 8), {0.4f * want[q][0], 0.4f * want[q][1], 0.4f * want[q][2], 0.16f * want[q][3]}));
        d.laid = card::Laid::Darkens;
        const Seen dark = Render(*card, {d}, 0.5f);
        REQUIRE(dark.good);
        CHECK(Close(dark.At(12, 8)[0], 0.5f * (0.4f * want[q][0] + 1 - 0.16f * want[q][3])));
        CHECK(Close(dark.At(4, 8)[0], 0.5f));
    }
    // Where nothing is left, nothing is drawn.
    numbers.strength = 0;
    std::memcpy(d.numbers.data(), &numbers, sizeof(numbers));
    d.laid = card::Laid::Covers;
    const Seen none = Render(*card, {d});
    REQUIRE(none.good);
    CHECK(none.depth[8 * SIDE + 12] >= 1);
}

TEST_CASE("Blood on a wall: its size, its distance, its angle, the order of stains and holes")
{
    card::Card* const card = Here();
    if (!card)
        return;
    // Quarter 0 is red with a clear edge, quarter 3 green. In dots of 1/8 of a stain.
    std::vector<Four> dots;
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x)
        {
            const bool first = x < 8 && y < 8, last = x >= 8 && y >= 8;
            const bool edge = x % 8 == 0 || x % 8 == 7 || y % 8 == 0 || y % 8 == 7;
            dots.push_back({first ? 1.0f : 0, last ? 1.0f : 0, 0, edge ? 0 : first ? 1.0f : 0.5f});
        }
    card::Picture stains = Dots(16, 16, dots);
    stains.repeats = false;
    const card::Mesh wall = Wall(80);
    Stain stain{};
    stain.hit[1] = 0.5f;
    stain.right[0] = 1;
    stain.down[2] = -1;
    stain.way[1] = 1; // Straight at the wall.
    std::vector<Stain> all(1, stain);
    const auto draw = [&](const card::Mesh& mesh, const char* pixel, const card::Picture* own)
    {
        const std::uint32_t count = static_cast<std::uint32_t>(all.size());
        return Render(*card, {Over(
                                 mesh, 80, "thing.vert", pixel, {own, nullptr, &stains},
                                 [&](Rows& rows) { return rows.Put(all.data(), count); }, HasStains(count))});
    };
    const Seen s = draw(wall, "stains.frag", nullptr);
    REQUIRE(s.good);
    // 10 units a pixel: 80 are 8 pixels, and the clear edge takes one from each side.
    int covered = 0;
    for (const float z : s.depth)
        covered += z < 1;
    CHECK(covered >= 25 && covered <= 49);
    CHECK(Close(s.At(8, 8), {1, 0, 0, 1}));

    // Weaker away from where it struck, before and behind.
    for (const float away : {-128.0f, 64.0f, 256.0f, 300.0f})
    {
        all[0].hit[1] = 0.5f + away;
        const Seen far = draw(wall, "stains.frag", nullptr);
        REQUIRE(far.good);
        const float left = std::max(1 - std::fabs(away) / 256, 0.0f);
        if (left > 0)
            CHECK(Close(far.At(8, 8), {left, 0, 0, left}));
        else
            CHECK(far.depth[8 * SIDE + 8] >= 1);
    }
    all[0].hit[1] = 0.5f;
    // By the angle between the facing and the way: 180 is straight on.
    for (const auto& [angle, left] : {std::array<float, 2>{180, 1}, {92, 1}, {85, 0.40f}, {80, 0.15f}, {70, 0.015f}})
    {
        const card::Mesh turned = Wall(80, 180 - angle);
        const Seen side = draw(turned, "stains.frag", nullptr);
        REQUIRE(side.good);
        CHECK(std::fabs(side.At(8, 8)[3] - left) < 0.005f);
    }

    // A second one over the first, mixed by its strength; the alpha is their sum, at most 1.
    all.push_back(stain);
    all[1].quarter = 3;
    all[0].strength = 0.4f;
    const Seen two = draw(wall, "stains.frag", nullptr);
    all[0].strength = 1;
    const Seen full = draw(wall, "stains.frag", nullptr);
    const card::Picture half = OneDot({1, 1, 1, 0.5f}), none = OneDot({1, 1, 1, 0});
    const Seen holes = draw(wall, "stains_holes.frag", &half), hole = draw(wall, "stains_holes.frag", &none);
    REQUIRE(two.good && full.good && holes.good && hole.good);
    CHECK(Close(two.At(8, 8), {0.2f, 0.5f, 0, 0.9f}));
    CHECK(Close(full.At(8, 8), {0.5f, 0.5f, 0, 1}));
    CHECK(Close(holes.At(8, 8), {0.5f, 0.5f, 0, 0.5f}));
    CHECK(hole.depth[8 * SIDE + 8] >= 1);
}

TEST_CASE("Stains and bones that do not fit are refused")
{
    std::vector<float> memory(4 * 4 * MOST_STAINS);
    Rows rows(memory.data(), memory.size() * 4);
    const std::vector<Stain> stains(MOST_STAINS + 1);
    CHECK_EQ(rows.Put(stains.data(), MOST_STAINS + 1), NONE);
    CHECK_EQ(rows.Put(stains.data(), 0), NONE);
    CHECK_EQ(rows.Put(nullptr, 1), NONE);
    CHECK_EQ(rows.BytesUsed(), std::size_t{0});
    const std::uint32_t first = rows.Put(stains.data(), MOST_STAINS);
    CHECK_EQ(first, 0u);
    const std::uint32_t second = rows.Put(Glow{});
    CHECK_EQ(second, NONE);
}

TEST_CASE("How far a bending thing shifts the picture")
{
    card::Card* const card = Here();
    if (!card)
        return;
    Bending bending{};
    bending.right[0] = 1;
    bending.up[2] = 1;
    bending.strength = 0.5f;
    const auto put = [&](Rows& rows) { return rows.Put(bending); };
    const card::Picture flat = OneDot(FLAT), leans = OneDot({0.52f, 0.4f, 1, 1});
    const struct
    {
        float degrees, far;
        const card::Picture* bumps;
        float across, down;
    } tries[] = {{0, 100, &flat, 0, 0},
                 {2, 100, &flat, -0.0349f, 0},
                 {-40, 100, &flat, 0.1f, 0},
                 {0, 100, &leans, -0.036f, -0.09f},
                 {40, 900, &leans, -0.068f, -0.045f}}; // Half as far at 900.
    for (const auto& t : tries)
    {
        const card::Mesh mesh = Wall(1, t.degrees);
        const Seen s = Render(*card, {Over(mesh, 1, "thing.vert", "bend.frag", {nullptr, t.bumps}, put, 0, t.far)});
        REQUIRE(s.good);
        CHECK(Close(s.At(8, 8), {0.5f * t.across, 0.5f * t.down, 0, 1}));
    }

    // Air: only the direction of the bumps counts, and the angle to the eye.
    bending.eye[1] = -100000;
    const float slant = 0.25f * 0.70710678f;
    const card::Picture right = OneDot({0.9f, 0.5f, 1, 1}), both = OneDot({0.51f, 0.51f, 1, 1});
    const struct
    {
        float degrees, far;
        const card::Picture* bumps;
        float across, down, share;
    } airs[] = {{0, 100, &right, -0.25f, 0, 1},
                {0, 100, &both, -slant, slant, 1},
                {60, 100, &right, -0.25f, 0, 0.0625f},
                {0, 30000, &right, -0.25f, 0, 0.5f},
                {120, 100, &right, -0.25f, 0, 0}};
    for (const auto& t : airs)
    {
        const card::Mesh mesh = Wall(1, t.degrees);
        const Seen s = Render(*card, {Over(mesh, 1, "thing.vert", "bend_air.frag", {nullptr, t.bumps}, put, 0, t.far)});
        REQUIRE(s.good);
        CHECK(Close(s.At(8, 8), {t.across, t.down, 0, 0.5f * t.share}));
    }
}

TEST_CASE("The picture bends only where both places bend")
{
    card::Card* const card = Here();
    if (!card)
        return;
    // Each dot of the picture tells where it is. What bends lies from pixel 4 to 11, and shifts by 3 to the right and 1
    // up.
    std::vector<Four> dots, shifts;
    const auto inside = [](int x, int y) { return x >= 4 && x < 12 && y >= 4 && y < 12; };
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x)
        {
            dots.push_back({static_cast<float>(x), static_cast<float>(y), 3, 1});
            shifts.push_back(inside(x, y) ? Four{3.0f / 16, -1.0f / 16, 0, 1} : Four{0.1f, 0.1f, 0, 0});
        }
    const card::Picture picture = Dots(16, 16, dots), shift = Dots(16, 16, shifts);
    card::Mesh mesh = Wall(1); // Nothing reads it, but the test card wants one.
    mesh.triangles = {0, 1, 2};
    card::Draw d;
    d.vertex = "bent.vert";
    d.pixel = "bent.frag";
    d.numbers.assign(4, 0);
    d.rows.assign(4, 0.0f);
    d.mesh = &mesh;
    d.pictures = {&picture, &shift};
    const Seen s = Render(*card, {d});
    REQUIRE(s.good);
    for (int y = 1; y < 16; ++y)
        for (int x = 1; x < 16; ++x)
        {
            const bool moves = inside(x, y) && inside(x + 3, y - 1);
            CHECK(Close(s.At(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y)),
                        {static_cast<float>(moves ? x + 3 : x), static_cast<float>(moves ? y - 1 : y), 3, 1}));
        }
    // A shift that leaves the picture does nothing.
    std::vector<Four> all(256, Four{0.9f, 0, 0, 1});
    const card::Picture everywhere = Dots(16, 16, all);
    d.pictures = {&picture, &everywhere};
    const Seen out = Render(*card, {d});
    REQUIRE(out.good);
    CHECK(Close(out.At(1, 8)[0], 15));
    CHECK(Close(out.At(8, 8)[0], 8));
}
