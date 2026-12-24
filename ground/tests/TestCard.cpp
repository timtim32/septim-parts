// The shaders on a graphics card, with made-up ground. Without a card everything passes, unless SEPTIM_CARD is set. The
// numbers that are expected stand in the tables of ground/BEHAVIOUR.md, or follow from what it says.
#include "Card.h"
#include "Check.h"
#include "septim/ground/Ground.h"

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

constexpr std::uint32_t SIDE = 9;
constexpr float DEGREE = 3.14159265f / 180;
constexpr Four FLAT{0.5f, 0.5f, 1, 1};
const Three RED{1, 0, 0}, GREEN{0, 1, 0}, BLUE{0, 0, 1}, WHITE{1, 1, 1}, BLACK{0, 0, 0};

// A way that is turned from straight up toward the east, or toward the north.
Three East(float degrees) { return {std::sin(degrees * DEGREE), 0, std::cos(degrees * DEGREE)}; }
Three North(float degrees) { return {0, std::sin(degrees * DEGREE), std::cos(degrees * DEGREE)}; }
// The bump that faces such a way.
Four Bump(const Three& way) { return {(way[0] + 1) / 2, (way[1] + 1) / 2, (way[2] + 1) / 2, 1}; }

void Set(float (&to)[3], const Three& from) { std::memcpy(to, from.data(), sizeof(to)); }

card::Picture OneDot(const Four& four)
{
    card::Picture p;
    p.kind = card::Kind::Floats;
    p.width = p.height = 1;
    p.bytes.resize(sizeof(four));
    std::memcpy(p.bytes.data(), four.data(), sizeof(four));
    return p;
}

struct Row
{
    Three place;
    float picture[2];
    Three facing, right, up, colour;
    float weights[8];
};

struct Layer
{
    Three colour = WHITE;
    float weight = 1;
    Four bump = FLAT;
    Three glow = BLACK;
    bool there = true;
};

// A flat square that fills the picture. Its right, up and facing are x, y and z, unless a test changes them.
struct Square
{
    Row rows[4];
    Numbers numbers{};
    Light light{};
    Piece piece{};
    Hills hills{};
    std::vector<Layer> layers = std::vector<Layer>(1);
    std::vector<Lamp> lamps;
    Three farColour = WHITE;
    Four farBump = FLAT;
    float noise = 1;
    const card::Picture *farPicture = nullptr, *noisePicture = nullptr,
                        *layerPicture = nullptr; // In place of one colour.
    int layerRoom = 0, lampRoom = -1;            // Of the shaders; else the smallest.
    bool far = false, isHills = false;
    bool bare = false; // Lamps, glow and the far picture are there, and the draw does without.
    std::string pixel; // Else the one that fits.

    Square()
    {
        for (int i = 0; i < 4; ++i)
        {
            const float x = i & 1 ? 1.0f : -1.0f, y = i & 2 ? 1.0f : -1.0f;
            rows[i] = {{x, y, 0}, {(x + 1) / 2, (1 - y) / 2}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}, {1, 1, 1}, {}};
        }
        numbers.toScreen[0][0] = numbers.toScreen[1][1] = numbers.toScreen[3][3] = 1;
        numbers.toScreen[2][3] = 0.5f;
        SetFog(light, 1000, 5000);
        SetFar(piece, 8192, 10240);
        Sun(East(0), WHITE);
    }
    void Sun(const Three& way, const Three& strength)
    {
        Set(piece.sunWay, way);
        Set(hills.sunWay, way);
        Set(light.sun, strength);
    }
    void Sky(float strength) { light.sky[0] = light.sky[1] = light.sky[2] = strength; }
    void Shine(const Three& place, float reach, const Three& strength)
    {
        Lamp l{};
        Set(l.place, place);
        l.perUnit = 1 / reach;
        Set(l.light, strength);
        lamps.push_back(l);
    }
    // So far from the middle of the loaded square, all of it.
    void Away(float distance)
    {
        far = true;
        piece.middle[0] = -distance;
    }

    std::string Name() const
    {
        const std::size_t count = layers.size(), lit = lamps.size();
        const int room = layerRoom > 0 ? layerRoom : count <= 1 ? 1 : count <= 3 ? 3 : count <= 5 ? 5 : 9;
        const int lampsIn = lampRoom >= 0 ? lampRoom : lit == 0 ? 0 : lit == 1 ? 1 : lit <= 4 ? 4 : 8;
        return "ground_" + std::to_string(room) + "_" + std::to_string(lampsIn);
    }
    bool Glows() const
    {
        for (const Layer& l : layers)
            if (l.glow != BLACK)
                return true;
        return false;
    }

    bool Give(card::Mesh& mesh, card::Draw& draw)
    {
        for (Row& row : rows)
            for (std::size_t k = 1; k < layers.size(); ++k)
                if (layers[k].weight >= 0) // Else a test has given each corner its own.
                    row.weights[k - 1] = layers[k].weight;
        mesh.rowBytes = sizeof(Row);
        mesh.rows.resize(sizeof(rows));
        std::memcpy(mesh.rows.data(), rows, sizeof(rows));
        mesh.values = {{PLACE, 3, offsetof(Row, place)},     {PICTURE_PLACE, 2, offsetof(Row, picture)},
                       {FACING, 3, offsetof(Row, facing)},   {RIGHT, 3, offsetof(Row, right)},
                       {UP, 3, offsetof(Row, up)},           {CORNER_COLOUR, 3, offsetof(Row, colour)},
                       {WEIGHTS, 4, offsetof(Row, weights)}, {MORE_WEIGHTS, 4, offsetof(Row, weights) + 16}};
        mesh.triangles = {0, 1, 2, 3};
        mesh.strip = true;

        draw.rows.assign(400, 1e9f);
        Rows to(draw.rows.data(), draw.rows.size() * 4);
        to.Put(Light{});
        const std::uint32_t count = static_cast<std::uint32_t>(lamps.size());
        numbers.piece = isHills ? to.Put(hills) : to.Put(piece, lamps.data(), count);
        numbers.has = (numbers.has & 0xFFFF) | HasLamps(bare ? 0 : count);
        numbers.light = to.Put(light);
        numbers.layers = 0;
        for (std::uint32_t k = 0; k < layers.size(); ++k)
            numbers.layers |= (layers[k].there ? HasLayer(k) : 0) | (layers[k].glow != BLACK && !bare ? HasGlow(k) : 0);
        draw.numbers.resize(sizeof(numbers));
        std::memcpy(draw.numbers.data(), &numbers, sizeof(numbers));
        draw.vertex = isHills ? "hills.vert" : Name() + ".vert";
        draw.pixel = !pixel.empty() ? pixel
                     : isHills      ? "hills.frag"
                                    : Name() + (Glows() ? "_glow" : "") + (far && !bare ? "_far" : "") + ".frag";
        draw.mesh = &mesh;
        draw.oneSampler = true;
        return numbers.piece != NONE && numbers.light != NONE;
    }
};

// All pictures of a draw. A test that looks for mistakes in what is read finds red where nothing should be.
struct Pictures
{
    std::vector<card::Picture> own;
    Pictures(const Square& s, card::Draw& draw)
    {
        own.assign(FAR_NOISE, OneDot({1000, 0, 0, 1}));
        const auto put = [&](std::uint32_t binding, const Four& four) { own[binding - 1] = OneDot(four); };
        for (std::uint32_t k = 0; k < s.layers.size(); ++k)
        {
            const Layer& l = s.layers[k];
            if (!l.there)
                continue;
            put(ColourOf(k), {l.colour[0], l.colour[1], l.colour[2], 1});
            put(BumpsOf(k), l.bump);
            if (l.glow != BLACK)
                put(GlowOf(k), {l.glow[0], l.glow[1], l.glow[2], 1});
        }
        if (s.far || s.isHills)
        {
            put(FAR_COLOUR, {s.farColour[0], s.farColour[1], s.farColour[2], 1});
            put(FAR_BUMPS, s.farBump);
            put(FAR_NOISE, {s.noise, 0, 0, 1});
        }
        own[0].smooth = true;
        for (const card::Picture& p : own)
            draw.pictures.push_back(&p);
        if (s.farPicture)
            draw.pictures[FAR_COLOUR - 1] = s.farPicture;
        if (s.noisePicture)
            draw.pictures[FAR_NOISE - 1] = s.noisePicture;
        if (s.layerPicture)
            draw.pictures[ColourOf(0) - 1] = s.layerPicture;
    }
};

// The colour of one pixel, counted from the left and from the top; -1 where nothing was drawn.
Three Seen(card::Card& card, Square square, std::size_t x = SIDE / 2, std::size_t y = SIDE / 2, float* deep = nullptr)
{
    card::Mesh mesh;
    card::Draw draw;
    CHECK(square.Give(mesh, draw));
    const Pictures pictures(square, draw);
    std::vector<float> seen, depth, alpha;
    std::string error;
    if (!card.Render(SIDE, SIDE, {0, 0, SIDE, SIDE}, {draw}, &seen, depth, error, &alpha))
    {
        std::printf("%s\n", error.c_str());
        CHECK(false);
        return {-2, -2, -2};
    }
    const std::size_t at = y * SIDE + x;
    if (deep)
        *deep = depth[at];
    if (!(depth[at] < 1))
        return {-1, -1, -1};
    CHECK(alpha[at] == 1);
    return {seen[3 * at], seen[3 * at + 1], seen[3 * at + 2]};
}

bool Near(float a, float b, float room = 0.006f)
{
    const bool good = std::fabs(a - b) <= room;
    if (!good)
        std::printf("  got %g, not %g\n", static_cast<double>(a), static_cast<double>(b));
    return good;
}
bool Near(const Three& a, float r, float g, float b, float room = 0.006f)
{
    const bool red = Near(a[0], r, room), green = Near(a[1], g, room), blue = Near(a[2], b, room);
    return red && green && blue;
}
bool Near(const Three& a, float all) { return Near(a, all, all, all); }

// Red grows to the right and green down, in a picture that is smoothed. Of floats, because a card may smooth a picture
// of bytes in whole steps of a byte.
card::Picture Places(std::uint32_t side = 64)
{
    card::Picture p;
    p.kind = card::Kind::Floats;
    p.smooth = true;
    p.width = p.height = side;
    std::vector<float> dots;
    for (std::uint32_t y = 0; y < side; ++y)
        for (std::uint32_t x = 0; x < side; ++x)
            for (const float part : {static_cast<float>(x) / static_cast<float>(side),
                                     static_cast<float>(y) / static_cast<float>(side), 0.0f, 1.0f})
                dots.push_back(part);
    p.bytes.resize(dots.size() * 4);
    std::memcpy(p.bytes.data(), dots.data(), p.bytes.size());
    return p;
}
} // namespace

TEST_CASE("each layer covers what lies below it by its weight")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][5] = {{0.5f, 0.5f, 0.25f, 0.25f, 0.5f},
                              {1, 0.5f, 0, 0.5f, 0.5f},
                              {0.5f, 1, 0, 0, 1},
                              {0.25f, 0.75f, 0.19f, 0.06f, 0.75f},
                              {0.8f, 0.8f, 0.04f, 0.16f, 0.8f}};
    for (const auto& t : table)
        for (const int room : {3, 5, 9})
        {
            Square s;
            s.layerRoom = room;
            s.layers = {{RED}, {GREEN, t[0]}, {BLUE, t[1]}};
            CHECK(Near(Seen(*card, s), t[2], t[3], t[4]));
        }
}

TEST_CASE("all nine layers lie in their order, and each has its own weight")
{
    card::Card* card = Here();
    if (!card)
        return;
    // One layer covers all: only its colour and that of none above it is seen.
    for (std::size_t top = 0; top < 9; ++top)
    {
        Square s;
        s.layers.assign(9, Layer{});
        for (std::size_t k = 0; k < 9; ++k)
        {
            s.layers[k].colour = {static_cast<float>(k + 1) / 10, 0, 1};
            s.layers[k].weight = k == top ? 1.0f : k < top ? 0.5f : 0.0f;
        }
        CHECK(Near(Seen(*card, s), static_cast<float>(top + 1) / 10, 0, 1));
    }
    Square s;
    s.layers.assign(9, Layer{});
    float want = 0;
    for (std::size_t k = 0; k < 9; ++k)
    {
        Layer& l = s.layers[k];
        l.weight = k == 0 ? 1 : 0.1f * static_cast<float>(k);
        l.colour = {k % 2 ? 1.0f : 0.25f, 0, 0};
        want = want * (1 - l.weight) + l.weight * l.colour[0];
    }
    CHECK(Near(Seen(*card, s), want, 0, 0));
}

TEST_CASE("a layer that is not there, or of hardly any weight, does nothing")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.layers = {{GREEN}, {RED, 1}, {BLUE, 0.5f}};
    s.layers[1].there = false; // Its picture holds 1000.
    CHECK(Near(Seen(*card, s), 0, 0.5f, 0.5f));
    s.layers = {{GREEN}, {{500, 0, 0}, 0.0019f}, {BLUE, 0.5f}};
    CHECK(Near(Seen(*card, s), 0, 0.5f, 0.5f));
}

TEST_CASE("the weight is spread over the triangle in a straight line")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.layers = {{RED}, {GREEN, -1}};
    s.rows[1].weights[0] = s.rows[3].weights[0] = 1; // The two on the right.
    for (std::size_t x = 0; x < SIDE; ++x)
    {
        const float share = static_cast<float>(x) / SIDE; // The middle of pixel x lies half a pixel to the left.
        const Three seen = Seen(*card, s, x);
        CHECK(Near(seen, 1 - share, share, 0, 0.06f));
        CHECK(Near(seen[0] + seen[1], 1));
    }
}

TEST_CASE("the sun counts by its angle, and each layer has bumps of its own")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][2] = {{0, 1}, {30, 0.87f}, {60, 0.5f}, {90, 0}, {120, 0}};
    for (const auto& t : table)
    {
        Square s;
        s.Sun(East(t[0]), WHITE);
        CHECK(Near(Seen(*card, s), t[1]));
        s.Sun(North(-t[0]), WHITE);
        CHECK(Near(Seen(*card, s), t[1]));
        // The bump leans instead of the sun.
        s.Sun(East(0), WHITE);
        s.layers[0].bump = Bump(East(t[0]));
        CHECK(Near(Seen(*card, s), t[1]));
    }
    // First light and then cover: one layer looks at the sun, the other away. Bumps that were mixed first would both
    // see it.
    Square s;
    s.Sun(East(60), WHITE);
    s.layers = {{RED, 1, Bump(East(60))}, {GREEN, 0.5f, Bump(East(-30))}};
    CHECK(Near(Seen(*card, s), 0.5f, 0, 0));
}

TEST_CASE("light has no upper limit, and does not go below nothing")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.Sun(East(0), {2, 2, 2});
    s.Sky(1.5f);
    CHECK(Near(Seen(*card, s), 3.5f));
    s.Sky(-0.5f);
    CHECK(Near(Seen(*card, s), 1.5f));
    s.Sky(-3);
    CHECK(Near(Seen(*card, s), 0));
    for (Row& row : s.rows)
        row.colour = {0.5f, 0.25f, 1};
    s.Sky(0);
    CHECK(Near(Seen(*card, s), 1, 0.5f, 2));
}

TEST_CASE("a lamp falls off in a straight line, and by its angle")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (int tenth = 1; tenth <= 10; ++tenth)
        for (const int room : {1, 4, 8})
        {
            Square s;
            s.Sun(East(0), BLACK);
            s.lampRoom = room;
            // So far away that every pixel sees it from the same side.
            s.Shine({0, 0, 1000.0f * static_cast<float>(tenth)}, 10000, WHITE);
            CHECK(Near(Seen(*card, s), 1 - static_cast<float>(tenth) / 10));
        }
    const float table[][2] = {{0, 0.5f}, {45, 0.35f}, {90, 0}, {120, 0}};
    for (const auto& t : table)
    {
        Square s;
        s.Sun(East(0), BLACK);
        const Three way = North(t[0]);
        s.Shine({way[0] * 5000, way[1] * 5000, way[2] * 5000}, 10000, WHITE);
        CHECK(Near(Seen(*card, s), t[1]));
    }
    Square s;
    s.Sun(East(0), BLACK);
    for (int i = 0; i < 3; ++i)
        s.Shine({0, 0, 5000}, 10000, WHITE);
    CHECK(Near(Seen(*card, s), 1.5f));
    for (int i = 0; i < 5; ++i)
        s.Shine({0, 0, 5000}, 10000, GREEN);
    CHECK(Near(Seen(*card, s), 1.5f, 4, 1.5f));
}

// This is where the part differs from the game, on purpose: there the lamps and the glow of an upper layer come on top
// of everything, and are not covered. The two numbers of each row are from the page.
TEST_CASE("a layer covers the lamps and the glow of what lies below it, like all other light")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float lamps[][3] = {{0.5f, 0.62f, 0.5f}, {1, 1, 0.5f}}; // Weight of both upper layers, in the game, here.
    for (const auto& t : lamps)
    {
        Square s;
        s.Sun(East(0), BLACK);
        s.layers = {{WHITE}, {WHITE, t[0]}, {WHITE, t[0]}};
        s.Shine({0, 0, 5000}, 10000, WHITE);
        const Three seen = Seen(*card, s);
        CHECK(Near(seen, t[2]));
        CHECK(seen[0] < t[1] - 0.1f);
    }
    // Glowing cracks under a stone that covers them all: nothing comes through. In the game 1 did.
    Square s;
    s.Sun(East(0), BLACK);
    s.layers = {{WHITE}, {WHITE, 1, FLAT, WHITE}, {WHITE, 1}};
    CHECK(Near(Seen(*card, s), 0));
    s.layers[2].weight = 0.75f;
    CHECK(Near(Seen(*card, s), 0.25f));
}

TEST_CASE("glow is light of the layer itself")
{
    card::Card* card = Here();
    if (!card)
        return;
    const Three half{0.5f, 0.5f, 0.5f};
    Square s;
    s.Sun(East(0), BLACK);
    s.layers = {{half, 1, FLAT, half}};
    CHECK(Near(Seen(*card, s), 0.25f));
    s.layers = {{WHITE, 1, FLAT, WHITE}, {half, 0.5f}};
    CHECK(Near(Seen(*card, s), 0.5f));
    s.layers = {{WHITE}, {WHITE, 0.5f, FLAT, WHITE}};
    CHECK(Near(Seen(*card, s), 0.5f));
    s.layers = {{WHITE, 1, FLAT, WHITE}};
    for (Row& row : s.rows)
        row.colour = half;
    CHECK(Near(Seen(*card, s), 0.5f));
    // A sky that takes light away does not take the glow.
    s.Sky(-1);
    CHECK(Near(Seen(*card, s), 0.5f));
}

TEST_CASE("toward the end of the loaded ground the far picture comes over it")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][2] = {{8000, 0}, {8704, 0.25f}, {9216, 0.5f}, {9728, 0.75f}, {10240, 1}, {12000, 1}};
    for (const auto& t : table)
    {
        Square s;
        s.layers = {{RED}, {GREEN, 0.5f}};
        s.farColour = BLUE;
        s.Away(t[0]);
        CHECK(Near(Seen(*card, s), (1 - t[1]) / 2, (1 - t[1]) / 2, t[1]));
        // It covers glow and lamps too, and does not take the corner colour.
        s.Sun(East(0), BLACK);
        s.layers[0].glow = {2, 2, 2};
        for (Row& row : s.rows)
            row.colour = {0.5f, 0.5f, 0.5f};
        CHECK(Near(Seen(*card, s), (1 - t[1]) / 2, 0, 0));
        s.Sun(East(0), WHITE);
        CHECK(Near(Seen(*card, s)[2], t[1]));
    }
    // Its light is that from above: how the ground leans does not count.
    Square s;
    s.Away(12000);
    s.Sun(East(60), WHITE);
    for (Row& row : s.rows)
    {
        row.right = {0, 0, -1};
        row.facing = {1, 0, 0};
    }
    CHECK(Near(Seen(*card, s), 0.5f));
    s.farBump = Bump(East(60));
    CHECK(Near(Seen(*card, s), 1));
}

TEST_CASE("the noise darkens the far picture and repeats twenty times")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][2] = {{0, 0.5f}, {0.25f, 0.62f}, {0.5f, 0.75f}, {0.75f, 0.88f}, {1, 1}};
    for (const auto& t : table)
        for (const bool hills : {false, true})
        {
            Square s;
            s.isHills = hills;
            s.Away(12000);
            s.noise = t[0];
            CHECK(Near(Seen(*card, s), t[1]));
        }
    // Red tells the place in the noise. Over all of the picture it goes round once when the far picture does a
    // twentieth.
    const card::Picture places = Places();
    for (const bool hills : {false, true})
    {
        Square s;
        s.isHills = hills;
        s.Away(12000);
        s.noisePicture = &places;
        s.piece.inFar[0] = 0.05f;
        s.piece.farSize = 0.05f;
        for (Row& row : s.rows)
            row.picture[0] *= hills ? 0.05f : 1.0f;
        const float left = Seen(*card, s, 2)[0], right = Seen(*card, s, 6)[0];
        CHECK(Near(right - left, 0.5f * 4 / SIDE, 0.02f));
    }
}

TEST_CASE("a piece knows its place in the far picture")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Picture places = Places();
    Square s;
    s.Away(12000);
    s.farPicture = &places;
    s.piece.inFar[0] = 0.25f;
    s.piece.inFar[1] = 0.5f;
    s.piece.farSize = 0.125f;
    for (Row& row : s.rows)
    {
        row.picture[0] = 2;
        row.picture[1] = 1;
    }
    CHECK(Near(Seen(*card, s), 0.5f - 0.5f / 64, 0.625f - 0.5f / 64, 0));
}

TEST_CASE("ground and far ground look the same where they meet")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.Away(12000);
    s.Sun(East(50), {1.2f, 1, 0.8f});
    s.Sky(0.3f);
    s.farColour = {0.4f, 0.6f, 0.2f};
    s.farBump = Bump(North(20));
    s.noise = 0.3f;
    const Three ground = Seen(*card, s);
    s.isHills = true;
    const Three hills = Seen(*card, s);
    CHECK(Near(ground, hills[0], hills[1], hills[2], 1e-5f));
    CHECK(hills[0] > 0.1f);
}

TEST_CASE("lamps, glow, the far picture and fog can be off for a draw, whatever the piece has")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.layers = {{WHITE, 1, FLAT, WHITE}, {WHITE, 0.5f}};
    s.Shine({0, 0, 5000}, 10000, WHITE);
    s.farColour = BLUE;
    s.Away(9216);
    s.numbers.has = FOG;
    s.light.fogStart = -1e6f; // All of it is fog.
    Set(s.light.fog, RED);
    CHECK(Near(Seen(*card, s), 1, 0, 0));
    s.numbers.has = 0;
    CHECK(Near(Seen(*card, s), 1, 1,
               1.5f)); // Half of 2, that is sun, lamp and half of the glow, and half of blue.
    // The same rows and pictures, as the mirror of water has them.
    s.bare = true;
    CHECK(Near(Seen(*card, s), 1));
}

TEST_CASE("fog lies over everything")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const bool hills : {false, true})
        for (const float distance : {500.0f, 2000.0f, 3000.0f, 6000.0f})
        {
            Square s;
            s.isHills = hills;
            s.numbers.has = FOG;
            Set(s.light.fog, BLUE);
            s.farColour = s.layers[0].colour = RED;
            s.layers[0].glow = RED;
            // The picture stays as it was, and is so far away.
            s.numbers.toScreen[3][3] = distance;
            for (int k = 0; k < 3; ++k)
                s.numbers.toScreen[k][k] *= distance;
            s.numbers.toScreen[2][3] = distance / 2;
            const float red = hills ? 1.0f : 2.0f, far = distance * std::sqrt(1 + 2.0f / 81);
            const float share = std::fmin(std::fmax((far - 1000) / 4000, 0.0f), 1.0f);
            const Three seen = Seen(*card, s);
            // At the corners it is farther away than in the middle, and the fog is spread from there.
            const float corner = std::fmin(std::fmax((distance * std::sqrt(3.0f) - 1000) / 4000, 0.0f), 1.0f);
            CHECK(seen[2] >= share - 0.006f);
            CHECK(Near(seen, red * (1 - corner), 0, corner));
        }
}

TEST_CASE("hills hang below the ground that exists in full")
{
    card::Card* card = Here();
    if (!card)
        return;
    std::string error;
    Square s;
    s.isHills = true;
    s.hills.loweredBy = 2048;
    s.hills.middle[0] = 0.5f;
    s.hills.half[0] = 1;
    s.hills.half[1] = 2;
    s.rows[0].place[0] = -0.5f; // On the edge: it stays.
    s.rows[3].place = {0.5f, -1.5f, 7};
    card::Mesh mesh;
    card::Draw draw;
    CHECK(s.Give(mesh, draw));
    draw.vertex = "seen_hills.vert";
    std::vector<float> seen;
    if (!card->Corners(draw, 10, seen, error))
    {
        std::printf("%s\n", error.c_str());
        CHECK(false);
        return;
    }
    CHECK(seen.size() == 40);
    CHECK(seen[9] == 0);
    CHECK(seen[19] == -2048); // At 1, 1 short of the middle and half of 1.
    CHECK(seen[29] == 0);
    CHECK(seen[39] == 7 - 2048);
}

TEST_CASE("in the mirror of water the middle of the hills is left out")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.isHills = true;
    s.pixel = "hills_mirror.frag";
    s.hills.leftOut = 0.5f;
    CHECK(Seen(*card, s)[0] == -1);
    CHECK(Near(Seen(*card, s, 0), 1));
    CHECK(Near(Seen(*card, s, 4, 8), 1));
    s.hills.middle[0] = 1;
    CHECK(Near(Seen(*card, s), 1));
    CHECK(Seen(*card, s, 8)[0] == -1);
}

TEST_CASE("every shader puts the ground at the same spot, to the last bit")
{
    card::Card* card = Here();
    if (!card)
        return;
    float first = -1;
    for (const int layers : {1, 3, 5, 9})
        for (const int lamps : {0, 1, 4, 8})
        {
            Square s;
            s.layerRoom = layers;
            s.lampRoom = lamps;
            for (std::size_t i = 0; i < 4; ++i)
                s.rows[i].place[2] = 0.1f * static_cast<float>(i) + 0.0371f;
            s.numbers.toScreen[2][0] = 0.0123f;
            s.numbers.toScreen[2][2] = 0.71f;
            s.numbers.toScreen[3][2] = 0.313f;
            float depth = 0;
            Seen(*card, s, 3, 2, &depth);
            if (first < 0)
                first = depth;
            CHECK(depth == first);
        }
    CHECK(first > 0 && first < 1);
}

TEST_CASE("a program can hang in shadows and light, once for all layers")
{
    card::Card* card = Here();
    if (!card)
        return;
    const auto make = [](int show)
    {
        Square s;
        s.layerRoom = 3;
        s.lampRoom = 4;
        s.far = true;
        s.Sky(0.2f);
        s.layers = {{WHITE}, {{0.5f, 0.5f, 0.5f}, 0.5f}, {WHITE, 0.5f, FLAT, {0.25f, 0.25f, 0.25f}}};
        s.Shine({0, 0, 5000}, 10000, WHITE);
        s.Shine({0, 0, 5000}, 10000, GREEN);
        s.pixel = "opened" + std::to_string(show) + "_ground.frag";
        return s;
    };
    // White, half and white, that cover 0.25, 0.25 and 0.5: 0.875 of the light, and half of the glow.
    const auto want = [](float light) { return 0.875f * light + 0.125f; };
    CHECK(Near(Seen(*card, make(0), 6), want(1.7f), want(2.2f), want(1.7f)));
    // In the shadow: the sun with a tint, half of the second lamp, none of the first, and light from below on red.
    CHECK(Near(Seen(*card, make(0), 2), want(0.2f + 0.25f + 0.125f), want(0.2f + 0.5f + 0.25f), want(0.2f + 0.75f)));
    CHECK(Near(Seen(*card, make(1), 2), 0.25f, 0.5f, 0.75f));
    CHECK(Near(Seen(*card, make(2), 6), 1.825f, 2.325f, 1.825f));
    CHECK(Near(Seen(*card, make(3), 2), 1));
    CHECK(Near(Seen(*card, make(4), 2), 0, 0.5f, 0));
    CHECK(Near(Seen(*card, make(5), 2), 0.25f, 1, 0));
    CHECK(Near(Seen(*card, make(6), 2), 0, 0, 1));
    // The far picture takes part in all of it.
    Square s = make(0);
    s.Away(12000);
    s.piece.middle[0] = -12000;
    CHECK(Near(Seen(*card, s, 2), 0.575f, 0.7f, 0.95f));
    s = make(1);
    s.Away(9216);
    CHECK(Near(Seen(*card, s, 2), 0.25f, 0.5f, 0.75f));
    // And so do the hills.
    s = make(0);
    s.isHills = true;
    s.pixel = "opened_hills.frag";
    CHECK(Near(Seen(*card, s, 2), 0.575f, 0.7f, 0.95f));
    CHECK(Near(Seen(*card, s, 6), 1.2f));
}

TEST_CASE("the rows take no more lamps than the shaders, and tell when they are full")
{
    std::vector<float> memory(24);
    Rows rows(memory.data(), memory.size() * 4);
    const std::vector<Lamp> lamps(MOST_LAMPS + 1);
    CHECK(rows.Put(Piece{}, lamps.data(), MOST_LAMPS + 1) == NONE);
    CHECK(rows.Put(Piece{}, nullptr, 1) == NONE);
    CHECK(rows.BytesUsed() == 0);
    CHECK(rows.Put(Piece{}, lamps.data(), 1) == 0);
    CHECK(rows.Put(Piece{}) == NONE);
    CHECK(rows.Put(Piece{}, nullptr, 0) == NONE);
    CHECK(rows.BytesUsed() == 80);
}
