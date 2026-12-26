// The shaders on a graphics card, with made-up ground. Without a card everything passes, unless SEPTIM_CARD is set. The
// numbers that are expected stand in the tables of ground/BEHAVIOUR.md, or follow from what it says.
#include "CardTest.h"
#include "septim/ground/Ground.h"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace septim::ground;
using namespace made;

namespace
{
constexpr std::uint32_t SIDE = 9;
constexpr float DEGREE = 3.14159265f / 180;
constexpr Four FLAT{0.5f, 0.5f, 1, 1};
const Three RED{1, 0, 0}, GREEN{0, 1, 0}, BLUE{0, 0, 1}, WHITE{1, 1, 1}, BLACK{0, 0, 0};

// A way that is turned from straight up toward the east, or toward the north.
Three East(float degrees) { return {std::sin(degrees * DEGREE), 0, std::cos(degrees * DEGREE)}; }
Three North(float degrees) { return {0, std::sin(degrees * DEGREE), std::cos(degrees * DEGREE)}; }
// The bump that faces such a way.
Four Bump(const Three& way) { return {(way[0] + 1) / 2, (way[1] + 1) / 2, (way[2] + 1) / 2, 1}; }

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
    bool stops = false;   // The light at 1.
    bool crowned = false; // With the shadow of tree crowns, and a mask and a pattern of one colour or a picture.
    Crowns crowns{};
    float mask = 1;
    Three pattern = BLACK;
    const card::Picture *maskPicture = nullptr, *patternPicture = nullptr;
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
    // The loaded square is `size` wide from this corner on, and the leaves repeat every `every`.
    void Crowned(const float (&corner)[2], float size, const double (&sway)[2], float every, float strength = 1)
    {
        crowned = true;
        crowns = septim::common::CrownsOf(corner, size, sway, every, strength);
    }
    void Crowned(float maskThere, const Three& patternThere)
    {
        Crowned({-10, -10}, 20, {0, 0}, 4);
        mask = maskThere;
        pattern = patternThere;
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
        mesh = SquareOf(rows, {{PLACE, 3, offsetof(Row, place)},
                               {PICTURE_PLACE, 2, offsetof(Row, picture)},
                               {FACING, 3, offsetof(Row, facing)},
                               {RIGHT, 3, offsetof(Row, right)},
                               {UP, 3, offsetof(Row, up)},
                               {CORNER_COLOUR, 3, offsetof(Row, colour)},
                               {WEIGHTS, 4, offsetof(Row, weights)},
                               {MORE_WEIGHTS, 4, offsetof(Row, weights) + 16}});

        draw.rows.assign(400, 1e9f);
        Rows to(draw.rows.data(), draw.rows.size() * 4);
        to.Put(Light{});
        const std::uint32_t count = static_cast<std::uint32_t>(lamps.size());
        if (crowned)
            SetCrowns(piece, to.Put(crowns));
        numbers.piece = isHills ? to.Put(hills) : to.Put(piece, lamps.data(), count);
        numbers.has = (numbers.has & 0xFFFF) | HasLamps(bare ? 0 : count);
        numbers.light = to.Put(light);
        numbers.layers = 0;
        for (std::uint32_t k = 0; k < layers.size(); ++k)
            numbers.layers |= (layers[k].there ? HasLayer(k) : 0) | (layers[k].glow != BLACK && !bare ? HasGlow(k) : 0);
        draw.numbers = BytesOf(numbers);
        draw.vertex = isHills ? "hills.vert" : Name() + ".vert";
        draw.pixel = !pixel.empty() ? pixel
                     : isHills      ? stops ? "hills_stops.frag" : "hills.frag"
                                    : Name() + (Glows() ? "_glow" : "") + (far && !bare ? "_far" : "") +
                                     (crowned ? "_crowns" : "") + (stops ? "_stops" : "") + ".frag";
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
        own.assign(CROWN_PATTERN, OneDot({1000, 0, 0, 1}));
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
        if (s.crowned)
        {
            put(CROWN_MASK, {s.mask, 1000, 1000, 1}); // Only its red counts.
            if (s.mask > 0)
                put(CROWN_PATTERN, {s.pattern[0], s.pattern[1], s.pattern[2], 1});
        }
        own[0].smooth = true;
        for (const card::Picture& p : own)
            draw.pictures.push_back(&p);
        if (s.farPicture)
            draw.pictures[FAR_COLOUR - 1] = s.farPicture;
        if (s.noisePicture)
            draw.pictures[FAR_NOISE - 1] = s.noisePicture;
        if (s.maskPicture)
            draw.pictures[CROWN_MASK - 1] = s.maskPicture;
        if (s.patternPicture)
            draw.pictures[CROWN_PATTERN - 1] = s.patternPicture;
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
    const Four seen = Pixel(card, draw, SIDE, x, y, deep);
    CHECK(seen[3] == 1 || seen[3] == -1);
    return {seen[0], seen[1], seen[2]};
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

TEST_CASE("a weight above 1 is held at 1 at its corner, before it is spread over the triangle")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const std::size_t top : {std::size_t{1}, std::size_t{7}}) // Among the first four weights, and the last four.
        for (const float heavy : {1.0f, 1.265f, 3.0f})
        {
            Square s;
            s.layers.assign(top + 1, {BLUE, 0});
            s.layers[0] = {RED};
            s.layers[top] = {GREEN, -1};
            s.rows[1].weights[top - 1] = s.rows[3].weights[top - 1] = heavy;
            for (const std::size_t x : {2u, 4u, 8u})
            {
                const float share = static_cast<float>(x) / SIDE;
                CHECK(Near(Seen(*card, s, x), 1 - share, share, 0, 0.01f));
            }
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

TEST_CASE("the light can be told to stop at 1, on the ground, the far picture and the far ground")
{
    card::Card* card = Here();
    if (!card)
        return;
    // The sky, the sun times how it falls, and what comes out without the switch and with it.
    const Three table[][4] = {{{0.3f, 0.3f, 0.3f}, {0.5f, 0.5f, 0.5f}, {0.8f, 0.8f, 0.8f}, {0.8f, 0.8f, 0.8f}},
                              {{0.4f, 0.4f, 0.5f}, {0.8f, 0.6f, 0.4f}, {1.2f, 1.0f, 0.9f}, {1.0f, 1.0f, 0.9f}},
                              {{0.0f, 0.1f, 0.0f}, {1.5f, 1.5f, 1.5f}, {1.5f, 1.6f, 1.5f}, {1.0f, 1.0f, 1.0f}}};
    for (const auto& t : table)
        for (const int shape : {1, 3, 5, 9, 0, -1}) // Room for so many layers, the far picture, the far ground.
            for (const bool slanting : {false, true})
            {
                Square s;
                s.layerRoom = shape > 0 ? shape : 1;
                s.isHills = shape < 0;
                if (shape == 0)
                    s.Away(12000);
                Set(s.light.sky, t[0]);
                const float by = slanting ? 2.0f : 1.0f; // Twice the sun, that falls at 60 degrees.
                s.Sun(East(slanting ? 60.0f : 0.0f), {by * t[1][0], by * t[1][1], by * t[1][2]});
                CHECK(Near(Seen(*card, s), t[2][0], t[2][1], t[2][2], 0.002f));
                s.stops = true;
                CHECK(Near(Seen(*card, s), t[3][0], t[3][1], t[3][2], 0.002f));
            }
}

TEST_CASE("light that stops at 1 does so for each layer, before any colour, and never goes below nothing")
{
    card::Card* card = Here();
    if (!card)
        return;
    const Three half{0.5f, 0.5f, 0.5f};
    Square s;
    s.stops = true;
    s.Sun(East(0), {3, 3, 3});
    s.layers = {{half}};
    for (Row& row : s.rows)
        row.colour = half;
    CHECK(Near(Seen(*card, s), 0.25f));
    // One layer in the full sun and one that looks away. Mixed first, they would give 1.
    s = Square();
    s.stops = true;
    s.Sun(East(0), {3, 3, 3});
    s.layers = {{WHITE, 1, Bump(East(90))}, {WHITE, 0.5f}};
    CHECK(Near(Seen(*card, s), 0.5f));
    s.Sky(-4);
    CHECK(Near(Seen(*card, s), 0));
    // Fog comes after it.
    s = Square();
    s.stops = true;
    s.numbers.has = FOG;
    s.light.fogStart = -1e6f; // All of it is fog.
    Set(s.light.fog, {2, 0, 0});
    CHECK(Near(Seen(*card, s), 2, 0, 0));
}

TEST_CASE("on the far ground the light of the sun stops at 1 by itself first, and then the sum")
{
    card::Card* card = Here();
    if (!card)
        return;
    // Only a sky that takes light away tells the two apart.
    Square s;
    s.stops = true;
    s.Sun(East(0), {1.5f, 1.5f, 1.5f});
    s.Sky(-0.4f);
    CHECK(Near(Seen(*card, s), 1));
    s.Away(12000);
    CHECK(Near(Seen(*card, s), 0.6f)); // The far picture as the far ground, or a line would show where they meet.
    s.isHills = true;
    CHECK(Near(Seen(*card, s), 0.6f));
    s.pixel = "hills_mirror_stops.frag";
    CHECK(Near(Seen(*card, s), 0.6f));
}

TEST_CASE("lamps count in the light that stops at 1, and glow comes on top of it")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.stops = true;
    s.Sky(0.3f);
    s.Sun(East(0), BLACK);
    s.Shine({0, 0, 5000}, 10000, WHITE);
    CHECK(Near(Seen(*card, s), 0.8f));
    s.Shine({0, 0, 5000}, 10000, GREEN);
    CHECK(Near(Seen(*card, s), 0.8f, 1, 0.8f));
    s.Sun(East(0), WHITE);
    CHECK(Near(Seen(*card, s), 1));
    s.layers[0].glow = {0.5f, 0.25f, 0};
    CHECK(Near(Seen(*card, s), 1.5f, 1.25f, 1));
}

TEST_CASE("light stops at 1 after every shadow, and the openings hear what is left")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.stops = true;
    s.Crowned(1, {0.25f, 0.5f, 1});
    s.Sun(East(0), {2, 2, 2});
    CHECK(Near(Seen(*card, s), 0.5f, 1, 1));
    // The shadow of a program leaves 0.25, 0.5 and 0.75 on the left, and red gets 0.125 more there.
    const auto make = [](int show, bool hills)
    {
        Square o;
        o.layerRoom = 3;
        o.lampRoom = 4;
        o.isHills = hills;
        o.Sun(East(0), {2, 2, 2});
        o.pixel = hills ? "opened_hills_stops.frag" : "opened" + std::to_string(show) + "_ground_stops.frag";
        return o;
    };
    for (const bool hills : {false, true})
        CHECK(Near(Seen(*card, make(0, hills), 2), 0.625f, 1, 1));
    CHECK(Near(Seen(*card, make(1, false), 2), 0.5f, 1, 1));   // The sun.
    CHECK(Near(Seen(*card, make(2, false), 2), 0.625f, 1, 1)); // All light.
    CHECK(Near(Seen(*card, make(3, false), 2), 2));            // What a shadow can take away is still all of it.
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

TEST_CASE("crowns of trees take light of the sun, by the mask and the pattern")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][3] = {{0, 0, 1.2f},    {0, 1, 1.2f},        {1, 0, 0.2f},    {1, 0.5f, 0.7f},    {1, 1, 1.2f},
                              {0.5f, 0, 0.7f}, {0.5f, 0.5f, 0.95f}, {0.5f, 1, 1.2f}, {0.8f, 0.25f, 0.6f}};
    for (const auto& t : table)
        for (const int layers : {1, 3, 5, 9})
        {
            Square s;
            s.Sky(0.2f);
            // The same for all layers.
            s.layers.assign(static_cast<std::size_t>(layers), {WHITE, 0.5f});
            s.Crowned(t[0], {t[1], t[1], t[1]});
            CHECK(Near(Seen(*card, s), t[2]));
        }
    // Each colour apart, and half as strong.
    Square s;
    s.Crowned(1, {0, 0.5f, 1});
    CHECK(Near(Seen(*card, s), 0, 0.5f, 1));
    s.crowns.strength = 0.5f;
    CHECK(Near(Seen(*card, s), 0.5f, 0.75f, 1));
    // The setting of the player that takes it away.
    s.Crowned({0, 0}, 20480, {0, 0}, 0);
    CHECK(Near(Seen(*card, s), 1));
}

TEST_CASE("crowns of trees leave the sky, lamps, glow and the far picture as they are")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][2] = {{8000, 0}, {8704, 0.25f}, {9216, 0.5f}, {10240, 1}};
    for (const auto& t : table)
    {
        Square s;
        s.layerRoom = 3;
        s.Sky(0.1f);
        s.Sun(East(0), {0.5f, 0.5f, 0.5f});
        s.layers = {{WHITE, 1, FLAT, {0.25f, 0.25f, 0.25f}}};
        for (int i = 0; i < 4; ++i)
            s.Shine({0, 0, 5000}, 10000, {0.1f, 0.1f, 0.1f});
        s.farColour = BLUE;
        s.Away(t[0]);
        s.Crowned(1, {0, 0.5f, 1});
        const float rest = 0.1f + 0.25f + 0.2f, share = 1 - t[1];
        CHECK(Near(Seen(*card, s), share * rest, share * (rest + 0.25f), share * (rest + 0.5f) + t[1] * 0.6f));
    }
}

TEST_CASE(
    "the mask lies once over the loaded square with north at the top, and the pattern repeats with south at the top")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Picture places = Places(1, 256);
    constexpr float HALF = 0.5f / 256; // A dot tells the place of its corner.
    // Pieces of 2000 wide, in a space of their own or in that of the world, near its middle and far from it.
    for (const double away : {0.0, 60000.0, 1000000.0})
        for (const bool own : {false, true})
            for (std::size_t y = 1; y < SIDE; y += 3)
                for (std::size_t x = 1; x < SIDE; x += 3)
                {
                    const double middle[2] = {away + 300, -away - 730}, shift = own ? 1 : 0;
                    Square s;
                    for (Row& row : s.rows)
                        for (std::size_t k = 0; k < 2; ++k)
                            row.place[k] = static_cast<float>(row.place[k] * 1000 + (1 - shift) * middle[k]);
                    for (int k = 0; k < 2; ++k)
                    {
                        s.numbers.toScreen[k][k] = 0.001f;
                        s.numbers.toScreen[k][3] = static_cast<float>(-0.001 * (1 - shift) * middle[k]);
                    }
                    const double corner[2] = {middle[0] - 3000, middle[1] - 1500}, sway[2] = {5, -14};
                    s.Crowned({static_cast<float>(corner[0] - shift * middle[0]),
                               static_cast<float>(corner[1] - shift * middle[1])},
                              5000, {sway[0] + shift * middle[0], sway[1] + shift * middle[1]}, 512);
                    const double at[2] = {middle[0] + 1000 * (2.0 * static_cast<double>(x) / SIDE - 1),
                                          middle[1] + 1000 * (1 - 2.0 * static_cast<double>(y) / SIDE)};
                    // A float knows places in the world to a sixteenth of a unit at a million.
                    const float room = away > 100000 && !own ? 0.0006f : 0.0002f;

                    s.patternPicture = &places;
                    const Three pattern = Seen(*card, s, x, y);
                    const auto round = [](double v) { return static_cast<float>(v - std::floor(v)); };
                    CHECK(Near(pattern[0] + HALF, round((at[0] + sway[0]) / 512), room));
                    CHECK(Near(pattern[1] + HALF, round((at[1] + sway[1]) / 512), room));

                    s.patternPicture = nullptr;
                    s.maskPicture = &places;
                    const float right = 1 - Seen(*card, s, x, y)[0];
                    CHECK(Near(right + HALF, static_cast<float>((at[0] - corner[0]) / 5000), room));
                    std::vector<Four> dots;
                    for (int i = 0; i < 64 * 64; ++i)
                        dots.push_back({static_cast<float>(i / 64) / 64, 0, 0, 1});
                    const card::Picture down = PictureOf(64, 64, dots, true);
                    s.maskPicture = &down;
                    CHECK(Near(1 - Seen(*card, s, x, y)[0] + 0.5f / 64,
                               1 - static_cast<float>((at[1] - corner[1]) / 5000), room));
                }
    // Beyond the square its edge goes on, though the one sampler of the ground repeats.
    const card::Picture two = PictureOf(2, 1, std::vector<Four>{{0, 0, 0, 1}, {1, 0, 0, 1}}, true);
    for (const bool west : {false, true})
    {
        Square s;
        s.Crowned({west ? 1.1f : -11.0f, -5}, 10, {0, 0}, 4);
        s.maskPicture = &two;
        for (const std::size_t x : {0u, 4u, 8u})
            CHECK(Near(Seen(*card, s, x), west ? 1.0f : 0.0f));
    }
}

TEST_CASE("the shadow of crowns and that of a program both count, and the openings hear what they did")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.layerRoom = 3;
    s.lampRoom = 4;
    s.pixel = "opened_crowns_ground.frag";
    s.Crowned(1, {0.5f, 0.5f, 0.5f});
    CHECK(Near(Seen(*card, s, 6), 0.5f));
    CHECK(Near(Seen(*card, s, 2), 0.125f + 0.125f, 0.25f, 0.375f)); // With light from below on red.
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
