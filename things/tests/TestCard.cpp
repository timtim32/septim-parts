// The shaders on a graphics card, with made-up things. Without a card everything passes, unless SEPTIM_CARD is set. The
// numbers that are expected stand in the tables of things/BEHAVIOUR.md.
#include "CardTest.h"
#include "septim/things/Things.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

using namespace septim::things;
using namespace made;

namespace
{
struct Row
{
    Three place;
    float picture[2];
    Three facing, right, up, colour, weights;
    std::uint8_t bones[4];
};

constexpr std::uint32_t SIDE = 9;
constexpr float DEGREE = 3.14159265f / 180;

// A way that is turned from straight out of the surface toward its right, or toward its up.
Three Right(float degrees) { return {std::sin(degrees * DEGREE), 0, std::cos(degrees * DEGREE)}; }
Three Up(float degrees) { return {0, std::sin(degrees * DEGREE), std::cos(degrees * DEGREE)}; }

// A flat square that fills the picture. Its right, up and facing are x, y and z, unless a test changes them.
struct Square
{
    Row rows[4];
    Numbers numbers{};
    Light light{};
    Thing thing{};
    Four colour{1, 1, 1, 1}, bump{0.5f, 0.5f, 1, 1};
    std::vector<float> bones; // A body when there are any.
    std::vector<Lamp> lamps;
    Four glow{0, 0, 0, 1};
    const card::Picture* picture = nullptr; // In place of `colour`.
    const card::Picture* bumps = nullptr;   // In place of `bump`.
    Four layer{0, 0, 0, 0};                 // Of hair, with a picture of its bands.
    const card::Picture* band = nullptr;
    Four tone{0.5f, 0.5f, 0.5f, 1}, detail{0.25f, 0.25f, 0.25f, 1}; // Of skin.
    int slots = 0;                                                  // For lamps in the vertex half.
    std::string pixel = "thing_0.frag";
    card::Laid laid = card::Laid::Covers;
    bool backs = false;
    // The shadow of tree crowns, for a shader with "_crowns": a mask and a pattern of one colour, or a picture.
    TurnedCrowns crowns{};
    float mask = 1;
    Three pattern{0, 0, 0};
    const card::Picture *maskPicture = nullptr, *patternPicture = nullptr;
    bool Crowned() const { return pixel.find("_crowns") != std::string::npos; }

    Square()
    {
        for (int i = 0; i < 4; ++i)
        {
            const float x = i & 1 ? 1.0f : -1.0f, y = i & 2 ? 1.0f : -1.0f;
            rows[i] = {{x, y, 0}, {(x + 1) / 2, (1 - y) / 2}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}, {1, 1, 1}, {1, 0, 0},
                       {}};
        }
        numbers.toScreen[0][0] = numbers.toScreen[1][1] = numbers.toScreen[3][3] = 1;
        numbers.toScreen[2][3] = 0.5f;
        thing.sunWay[2] = 1;
        thing.shinePower = 30;
        Look(Right(0));
        SetFog(light, 1000, 5000);
    }
    // The eye so far away that it sees every corner from the same side.
    void Look(const Three& from)
    {
        for (int i = 0; i < 3; ++i)
            thing.eye[i] = from[static_cast<std::size_t>(i)] * 1e6f;
    }
    // With shaders that have room for so many.
    void Room(int count, const char* kind = "")
    {
        slots = count;
        pixel = "thing_" + std::to_string(count) + kind + ".frag";
    }
    void Shine(const Three& place, float reach, const Three& strength)
    {
        Lamp l{};
        Set(l.place, place);
        l.fade = LampFade(reach);
        Set(l.light, strength);
        lamps.push_back(l);
    }
    void Sun(const Three& way, const Three& strength = {1, 1, 1})
    {
        Set(thing.sunWay, way);
        Set(light.sun, strength);
    }

    bool Give(card::Mesh& mesh, card::Draw& draw)
    {
        mesh = SquareOf(rows, {{PLACE, 3, offsetof(Row, place)},
                               {PICTURE_PLACE, 2, offsetof(Row, picture)},
                               {FACING, 3, offsetof(Row, facing)},
                               {RIGHT, 3, offsetof(Row, right)},
                               {UP, 3, offsetof(Row, up)},
                               {CORNER_COLOUR, 3, offsetof(Row, colour)}});
        if (!bones.empty())
        {
            mesh.values.push_back({WEIGHTS, 3, offsetof(Row, weights)});
            mesh.values.push_back({BONES, 0, offsetof(Row, bones)});
        }

        draw.rows.assign(400, 1e9f);
        Rows to(draw.rows.data(), draw.rows.size() * 4);
        to.Put(Light{});
        const std::uint32_t count = static_cast<std::uint32_t>(lamps.size());
        numbers.thing = to.Put(thing, lamps.data(), count, Crowned() ? &crowns : nullptr);
        numbers.has = (numbers.has & 0xFFFF) | HasLamps(count);
        numbers.light = to.Put(light);
        numbers.firstBone = to.PutBones(bones.data(), static_cast<std::uint32_t>(bones.size() / 12));
        draw.numbers = BytesOf(numbers);
        draw.vertex = (bones.empty() ? "thing_" : "body_") + std::to_string(slots) +
                      (pixel.find("_fine") != std::string::npos ? "_fine" : "") +
                      (pixel.find("_skin") != std::string::npos ? "_skin" : "") +
                      (pixel.find("_shiny") != std::string::npos ? "_shiny" : "") +
                      (pixel.find("_depth") != std::string::npos ? "_depth" : "") +
                      (pixel.find("_matt") != std::string::npos ? "_matt.vert" : ".vert");
        draw.pixel = pixel;
        draw.mesh = &mesh;
        draw.laid = laid;
        draw.backs = backs;
        return numbers.thing != NONE && numbers.light != NONE;
    }
};

// The colour and alpha of one pixel, counted from the left and from the top.
Four Seen(card::Card& card, Square square, std::size_t x = SIDE / 2, std::size_t y = SIDE / 2)
{
    card::Mesh mesh;
    card::Draw draw;
    const card::Picture colour = OneDot(square.colour), bump = OneDot(square.bump), glow = OneDot(square.glow),
                        tone = OneDot(square.tone), detail = OneDot(square.detail), layer = OneDot(square.layer),
                        mask = OneDot({square.mask, 1000, 1000, 1}), // Only its red counts.
        pattern = OneDot({square.pattern[0], square.pattern[1], square.pattern[2], 1});
    CHECK(square.Give(mesh, draw));
    draw.pictures = {square.picture ? square.picture : &colour, square.bumps ? square.bumps : &bump, &glow};
    if (square.pixel.find("_skin") != std::string::npos)
    {
        draw.pictures.resize(FACE_DETAIL + 1, nullptr);
        draw.pictures[FACE_TONE] = &tone;
        draw.pictures[FACE_DETAIL] = &detail;
    }
    if (square.pixel.find("_hair") != std::string::npos)
    {
        draw.pictures.resize(BAND + 1, nullptr);
        draw.pictures[LAYER] = &layer;
        draw.pictures[BAND] = square.band;
    }
    if (square.Crowned())
    {
        draw.pictures.resize(CROWN_PATTERN + 1, nullptr);
        draw.pictures[CROWN_MASK] = square.maskPicture ? square.maskPicture : &mask;
        draw.pictures[CROWN_PATTERN] = square.patternPicture ? square.patternPicture : &pattern;
    }
    return Pixel(card, draw, SIDE, x, y);
}

constexpr double NO_SWAY[2] = {0, 0}; // By name: MSVC 14.40 does not take {0, 0} as what is usual below.

// Under a mask of 200 wide around the middle of the world, with leaves that repeat every 8.
TurnedCrowns CrownsAt(const float (&toWorld)[3][4], const double (&sway)[2] = NO_SWAY)
{
    return septim::common::TurnedCrownsOf(toWorld, {-100, -100}, 200, sway, 8);
}
constexpr float STILL[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};

// The place that such a colour stands for.
float PlaceOf(float part) { return part + 0.5f / 64; }

// Everywhere the middle of its pictures, in white light from all sides.
Square Stone(int lamps, const char* kind = "_depth")
{
    Square s;
    s.Room(lamps, kind);
    for (Row& row : s.rows)
        row.picture[0] = row.picture[1] = 0.5f;
    Set(s.light.sky, {1, 1, 1});
    s.Sun({0, 0, 1}, {0, 0, 0});
    return s;
}
} // namespace

TEST_CASE("the sun counts by its angle, and nothing from behind")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][2] = {{0, 1},      {15, 0.97f}, {30, 0.87f}, {45, 0.71f},
                              {60, 0.50f}, {75, 0.26f}, {90, 0},     {105, 0}};
    for (const auto& [angle, want] : table)
    {
        Square s;
        s.Sun(Right(angle));
        CHECK(Near(Seen(*card, s)[0], want));
        s.Sun(Up(-angle));
        CHECK(Near(Seen(*card, s)[0], want));
    }
}

TEST_CASE("lights add up beyond 1, and never below 0")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.Sun({0, 0, 1}, {1.4f, 0.3f, 0.3f});
    Set(s.light.sky, {1.5f, -0.1f, -0.5f});
    CHECK(Near(Seen(*card, s), 2.9f, 0.2f, 0));
    // The sky is the same on all sides and does not notice bumps.
    s.Sun({0, 0, -1});
    Set(s.light.sky, {0.3f, 0.6f, 1});
    s.bump = {0.9f, 0.2f, 0.6f, 1};
    CHECK(Near(Seen(*card, s), 0.3f, 0.6f, 1));
}

TEST_CASE("red leans to the right and green up, and only the direction of a bump counts")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][2] = {{-60, 0}, {-45, 0}, {0, 0.71f}, {45, 1}, {60, 0.97f}};
    for (const auto& [angle, want] : table)
        for (const bool right : {true, false})
            for (const float size : {1.0f, 0.4f, 0.1f})
            {
                Square s;
                s.Sun(right ? Right(45) : Up(45));
                const Three leans = right ? Right(angle) : Up(angle);
                for (std::size_t k = 0; k < 3; ++k)
                    s.bump[k] = leans[k] * size / 2 + 0.5f;
                CHECK(Near(Seen(*card, s)[0], want));
            }
    // A bump that leans toward the sun by 45 degrees sees it, also when the surface looks away.
    const float away[][2] = {{60, 0.97f}, {80, 0.82f}, {90, 0.71f}, {100, 0.57f}, {110, 0.42f}, {130, 0.09f}, {150, 0}};
    for (const auto& [angle, want] : away)
    {
        Square s;
        s.Sun(Right(angle));
        s.bump = {Right(45)[0] / 2 + 0.5f, 0.5f, Right(45)[2] / 2 + 0.5f, 1};
        CHECK(Near(Seen(*card, s)[0], want));
    }
}

TEST_CASE("the picture and the corner colour each take their part of the light")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.Sun({0, 0, 1}, {1, 0.5f, 0});
    Set(s.light.sky, {0, 0.5f, 1});
    s.colour = {0.5f, 0.25f, 1, 1};
    for (Row& r : s.rows)
        r.colour = {0.5f, 1, 0.25f};
    CHECK(Near(Seen(*card, s), 0.5f, 0.25f, 1));
    s.numbers.has = CORNER_COLOURS;
    CHECK(Near(Seen(*card, s), 0.25f, 0.25f, 0.25f));
}

TEST_CASE("shine lies where the eye sees the light mirrored")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float powers[] = {4, 10, 15, 30, 50, 80};
    const float table[][7] = {{0, 1, 1, 1, 1, 1, 1},
                              {5, 1.00f, 0.99f, 0.99f, 0.97f, 0.95f, 0.93f},
                              {10, 0.99f, 0.96f, 0.94f, 0.89f, 0.83f, 0.74f},
                              {15, 0.97f, 0.92f, 0.88f, 0.77f, 0.65f, 0.50f},
                              {20, 0.94f, 0.86f, 0.80f, 0.63f, 0.47f, 0.29f},
                              {30, 0.87f, 0.71f, 0.60f, 0.35f, 0.18f, 0.06f},
                              {45, 0.73f, 0.45f, 0.31f, 0.09f, 0.02f, 0},
                              {60, 0.56f, 0.24f, 0.12f, 0.01f, 0, 0},
                              {90, 0.25f, 0.03f, 0.01f, 0, 0, 0}};
    Square s;
    s.numbers.has = SHINE;
    s.colour = {0, 0, 0, 1};
    s.Sun({0, 0, 1});
    for (const auto& line : table)
        for (std::size_t i = 0; i < 6; ++i)
        {
            s.thing.shinePower = powers[i];
            s.Look(Right(line[0]));
            CHECK(Near(Seen(*card, s)[0], line[i + 1], 0.008f));
        }
    s.thing.shinePower = 30;
    s.Look({0, 0, 1});
    const float leaning[][2] = {{0, 1}, {5, 0.89f}, {10, 0.63f}, {20, 0.16f}};
    for (const auto& [angle, want] : leaning)
    {
        s.bump = {Right(angle)[0] / 2 + 0.5f, 0.5f, Right(angle)[2] / 2 + 0.5f, 1};
        CHECK(Near(Seen(*card, s)[0], want));
    }
}

TEST_CASE("shine has the strength of the light up to 1, and the colour of the light alone")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.numbers.has = SHINE | CORNER_COLOURS;
    s.colour = {0, 0, 0, 1};
    s.Sun({0, 0, 1}, {2, 0.5f, 0.1f});
    CHECK(Near(Seen(*card, s), 1, 0.5f, 0.1f));
    s.Sun({0, 0, 1});
    for (const float alpha : {0.0f, 0.25f, 0.5f})
    {
        s.bump[3] = alpha;
        CHECK(Near(Seen(*card, s)[0], alpha));
    }
    s.bump[3] = 1;
    s.colour = {0.5f, 0.5f, 0.5f, 1};
    CHECK(Near(Seen(*card, s)[0], 1.5f));
    s.colour = {1, 1, 1, 1};
    for (Row& r : s.rows)
        r.colour = {0, 0.5f, 1};
    CHECK(Near(Seen(*card, s), 1, 1.5f, 2));
    // The sky gives none, and without SHINE there is none.
    s.Sun({0, 0, 1}, {0, 0, 0});
    Set(s.light.sky, {1, 1, 1});
    CHECK(Near(Seen(*card, s), 0, 0.5f, 1));
    s.Sun({0, 0, 1});
    s.numbers.has = CORNER_COLOURS;
    CHECK(Near(Seen(*card, s), 0, 1, 2));
}

TEST_CASE("shine goes out smoothly where the light goes down")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.numbers.has = SHINE;
    s.colour = {0, 0, 0, 1};
    s.thing.shinePower = 0; // Mirrors every way alike, so that only the end of the shine counts.
    s.Look({0, 0, 1});
    float last = 1;
    for (float angle = 0; angle <= 130; ++angle)
    {
        s.Sun(Right(angle));
        const float now = Seen(*card, s)[0];
        CHECK(now <= last + 0.002f);
        CHECK(now > last - 0.08f);
        last = now;
        if (angle <= 72)
            CHECK(Near(now, 1));
        if (angle == 90)
            CHECK(Near(now, 0.5f));
        if (angle >= 120)
            CHECK(Near(now, 0));
    }
}

TEST_CASE("the way of the light belongs to the corners")
{
    card::Card* card = Here();
    if (!card)
        return;
    // The left side faces 60 degrees to the left and the right side as much to the right, as on a round thing with few
    // corners. Each sees the sun at 60 degrees, so half of it arrives, in the middle too.
    Square s;
    s.Sun({0, 0, 1});
    for (int i = 0; i < 4; ++i)
    {
        const float turn = i & 1 ? 60.0f : -60.0f;
        s.rows[i].facing = Right(turn);
        s.rows[i].right = Right(turn + 90);
    }
    for (const std::size_t x : {std::size_t{1}, std::size_t{4}, std::size_t{7}})
        CHECK(Near(Seen(*card, s, x)[0], 0.5f, 0.01f));
}

// A floor of two triangles, and the light in the middle between two corners.
TEST_CASE("between the corners the sun gets weaker, and a lamp does not")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float half = std::sqrt(0.5f);
    const auto floor = [](int slots, const char* kind)
    {
        Square s;
        s.Room(slots, kind);
        s.Sun(Right(0), {0, 0, 0});
        // The middle of the floor lies on the middle of a pixel.
        s.numbers.toScreen[0][3] = -1.0f / SIDE;
        s.numbers.toScreen[1][3] = 1.0f / SIDE;
        return s;
    };
    for (const char* kind : {"", "_matt", "_depth", "_skin", "_skin_shiny", "_fine"})
        for (const int slots : {1, 4})
        {
            // A lamp 100 above the middle, and corners so far away from there.
            for (const float far : {1.0f, 50.0f, 100.0f, 200.0f, 400.0f})
            {
                Square s = floor(slots, kind);
                for (Row& row : s.rows)
                    row.place = {row.place[0] * far * half, row.place[1] * far * half, 0};
                s.numbers.toScreen[0][0] = s.numbers.toScreen[1][1] = 1 / (far * half);
                s.Shine({0, 0, 100}, 1000, {1, 1, 1});
                CHECK(Near(Seen(*card, s)[0], 0.993f));
            }
            // A light far away straight above, on a surface that looks outward at its corners.
            const float table[][2] = {{0, 1}, {20, 0.94f}, {40, 0.766f}, {60, 0.5f}};
            for (const auto& [angle, sun] : table)
            {
                Square s = floor(slots, kind);
                const float side = std::sin(angle * DEGREE), up = std::cos(angle * DEGREE);
                for (Row& row : s.rows)
                {
                    const float x = row.place[0] * half, y = row.place[1] * half;
                    row.facing = {x * side, y * side, up};
                    row.right = {1 - x * x * (1 - up), -x * y * (1 - up), -x * side};
                    row.up = {-x * y * (1 - up), 1 - y * y * (1 - up), -y * side};
                }
                s.Shine({0, 0, 1e5f}, 1e6f, {1, 1, 1});
                CHECK(Near(Seen(*card, s)[0], 0.993f));
                s.lamps.clear();
                s.Sun(Right(0));
                if (std::strcmp(kind, "_fine") != 0) // There the sun does as a lamp.
                    CHECK(Near(Seen(*card, s)[0], sun));
            }
        }
}

TEST_CASE("fog lies over everything, and thicker toward the edges of the picture")
{
    card::Card* card = Here();
    if (!card)
        return;
    // A field of view of 75 degrees across, in a picture of 16 to 9; the thing is 3000 away from the eye in truth.
    const float wide = std::tan(37.5f * DEGREE), high = wide * 9 / 16;
    const float table[][3] = {{0, 0, 0.50f}, {0.5f, 0, 0.53f}, {1, 0, 0.59f}, {0, 1, 0.72f}, {1, 1, 0.72f}};
    for (const auto& [x, y, want] : table)
    {
        Square s;
        const float w = 3000 / std::sqrt(1 + x * x * wide * wide + y * y * high * high);
        // What the camera makes of that distance there. All corners of the square get it.
        const float far = std::sqrt((x * x + y * y + 1) / 3) * w;
        for (auto& row : s.numbers.toScreen)
            for (float& number : row)
                number *= far;
        s.Sun({0, 0, 1});
        Set(s.light.fog, {0, 0.5f, 3});
        s.numbers.has = FOG;
        const Four seen = Seen(*card, s);
        CHECK(Near(seen, 1 - want, 1 - want / 2, 1 + 2 * want, 0.02f));
        CHECK_EQ(seen[3], 1.0f);
        s.numbers.has = SHINE;
        CHECK(Near(Seen(*card, s), 2, 2, 2)); // No fog, whatever the other numbers say.
    }
    Square s; // Nothing of the thing is left beyond the far end, not even its shine.
    for (auto& row : s.numbers.toScreen)
        for (float& number : row)
            number *= 6000;
    s.Sun({0, 0, 1});
    Set(s.light.fog, {0.25f, 0.5f, 0.75f});
    s.numbers.has = FOG | SHINE;
    CHECK(Near(Seen(*card, s), 0.25f, 0.5f, 0.75f));
}

TEST_CASE("solid and the alpha of the picture give the alpha, and do not touch the colour")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.Sun({0, 0, 1}, {0.5f, 1, 2});
    s.colour = {1, 1, 1, 0.8f};
    s.thing.solid = 0.5f;
    Four seen = Seen(*card, s);
    CHECK(Near(seen, 0.5f, 1, 2));
    CHECK(Near(seen[3], 0.4f));
    s.laid = card::Laid::Mixes; // Over black.
    CHECK(Near(Seen(*card, s), 0.2f, 0.4f, 0.8f));
}

TEST_CASE("a pixel at or below the cut-off is a hole")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.pixel = "thing_0_holes.frag";
    s.Sun({0, 0, 1});
    s.numbers.cutOff = CutOffFor(84);
    s.colour[3] = 84.0f / 255;
    CHECK_EQ(Seen(*card, s)[0], -1.0f);
    s.colour[3] = 85.0f / 255;
    CHECK(Near(Seen(*card, s)[0], 1));
    s.thing.solid = 0.1f; // A thing that fades keeps its holes as they are.
    CHECK(Near(Seen(*card, s)[0], 1));
}

TEST_CASE("the back is the side whose corners run with the clock")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.Sun({0, 0, 1});
    CHECK(Near(Seen(*card, s, 2, 6)[0], 1)); // One for each triangle of the strip.
    CHECK(Near(Seen(*card, s, 6, 2)[0], 1));
    std::swap(s.rows[1], s.rows[2]);
    CHECK_EQ(Seen(*card, s, 2, 6)[0], -1.0f);
    CHECK_EQ(Seen(*card, s, 6, 2)[0], -1.0f);
    s.backs = true;
    CHECK(Near(Seen(*card, s, 2, 6)[0], 1));
}

TEST_CASE("a body turns with its bones, and so does its light")
{
    card::Card* card = Here();
    if (!card)
        return;
    // Bone 0 rests. Bone 1 turns 60 degrees about y, from facing toward right, stretches everything by half and moves
    // up.
    const float c = 0.5f * 1.5f, d = 0.8660254f * 1.5f;
    Square s;
    s.bones = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, c, 0, d, 0, 0, 1.5f, 0, 0.25f, -d, 0, c, 0};
    s.Sun({0, 0, 1});
    CHECK(Near(Seen(*card, s)[0], 1));
    for (Row& r : s.rows)
    {
        r.weights = {0.25f, 0.25f, 0};
        r.bones[0] = r.bones[1] = 1;
        r.bones[2] = 0;
        r.bones[3] = 1; // The rest of the weight.
    }
    CHECK(Near(Seen(*card, s)[0], 0.5f)); // Not 0.75: a stretched bone does not make light.
    s.numbers.has = SHINE;
    s.colour = {0, 0, 0, 1};
    s.Sun(Right(60));
    s.Look(Right(60));
    CHECK(Near(Seen(*card, s)[0], 1));

    card::Mesh mesh;
    card::Draw draw;
    REQUIRE(s.Give(mesh, draw));
    draw.vertex = "seen_body_0.vert";
    std::vector<float> seen;
    std::string error;
    REQUIRE(card->Corners(draw, 22, seen, error));
    CHECK(Near(seen[0], -c, 1e-5f)); // The first corner was at -1, -1.
    CHECK(Near(seen[1], -1.25f, 1e-5f));

    // Half way between two bones.
    for (Row& r : s.rows)
    {
        r.weights = {0.5f, 0.5f, 0};
        r.bones[1] = 0;
    }
    REQUIRE(s.Give(mesh, draw));
    draw.vertex = "seen_body_0.vert";
    REQUIRE(card->Corners(draw, 22, seen, error));
    CHECK(Near(seen[0], -(1 + c) / 2, 1e-5f));
    CHECK(Near(seen[1], -(1 + 1.25f) / 2, 1e-5f));
}

TEST_CASE("a program can hang in shadows, a sky of its own and more light")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.slots = 2;
    s.pixel = "opened_thing.frag";
    s.numbers.has = SHINE;
    Set(s.light.sky, {0.5f, 0.5f, 0.5f});
    s.Sun({0, 0, 1});
    CHECK(Near(Seen(*card, s, 6), 2.5f, 2.5f, 2.5f));
    CHECK(Near(Seen(*card, s, 2), 1.125f, 1, 1));
    s.Room(2);
    CHECK(Near(Seen(*card, s, 2), 2.5f, 2.5f, 2.5f));
    // Nothing is left of the first lamp and its shine, and half of the second.
    s.pixel = "opened_thing.frag";
    s.Sun({0, 0, 1}, {0, 0, 0});
    s.Shine({0, 0, 1000}, 1e6f, {0, 1, 0});
    s.Shine({0, 0, 1000}, 1e6f, {0, 0, 1});
    CHECK(Near(Seen(*card, s, 6), 0.5f, 2.5f, 2.5f));
    CHECK(Near(Seen(*card, s, 2), 0.625f, 0.5f, 1.5f));
}

TEST_CASE("crowns of trees take light and shine of the sun, and nothing else")
{
    card::Card* card = Here();
    if (!card)
        return;
    // Mask, pattern, and what is left of the sun.
    const float table[][3] = {{0, 0, 1},       {1, 0, 0},           {1, 0.5f, 0.5f}, {1, 1, 1},
                              {0.5f, 0, 0.5f}, {0.5f, 0.5f, 0.75f}, {0.5f, 1, 1},    {0.8f, 0.25f, 0.4f}};
    for (const auto& t : table)
        for (const char* kind : {"", "_glow", "_depth", "_fine", "_holes", "_matt", "_skin", "_skin_shiny"})
        {
            const std::string name = kind;
            Square s;
            s.Room(2, (name + "_crowns").c_str());
            s.crowns = CrownsAt(STILL);
            s.mask = t[0];
            s.pattern = {t[1], t[1], t[1]};
            s.glow = {1, 1, 1, 1};
            Set(s.thing.ownLight, {0.0625f, 0.0625f, 0.0625f});
            Set(s.light.sky, {0.125f, 0.125f, 0.125f});
            s.Sun({0, 0, 1}, {0.5f, 0.5f, 0.5f});
            s.Shine({0, 0, 1000}, 1e6f, {0.25f, 0.25f, 0.25f});
            const float rest = 0.375f + (name == "_glow" ? 0.0625f : 0);
            CHECK(Near(Seen(*card, s), rest + 0.5f * t[2]));
            // With shine, also of the lamp, which is left alone. Plain skin has none, and a dull thing only of the sun.
            s.numbers.has = SHINE;
            const float sun = name == "_skin" ? 0.5f : 1, lamp = name == "_skin" || name == "_matt" ? 0 : 0.25f;
            CHECK(Near(Seen(*card, s), rest + lamp + sun * t[2]));
        }
    // Each colour apart.
    Square s;
    s.Room(0, "_crowns");
    s.crowns = CrownsAt(STILL);
    s.pattern = {0, 0.5f, 1};
    s.Sun({0, 0, 1});
    CHECK(Near(Seen(*card, s), 0, 0.5f, 1));
    // Fog lies over what is left.
    s.numbers.has = FOG;
    Set(s.light.fog, {0.5f, 0.5f, 0.5f});
    SetFog(s.light, -1, 3); // The square is about 1.4 away in the measure of the fog.
    const Four there = Seen(*card, s);
    s.Room(0);
    const float share = 2 * (1 - Seen(*card, s)[0]);
    CHECK(share > 0.3f && share < 0.9f);
    CHECK(Near(there, 0.5f * share, 0.5f, 1 - 0.5f * share));
}

TEST_CASE("under crowns the shine is held at 1 first, and the light along the edge of skin gets less too")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.Room(0, "_crowns");
    s.crowns = CrownsAt(STILL);
    s.numbers.has = SHINE;
    s.colour = {0, 0, 0, 1};
    s.pattern = {0.5f, 0.5f, 0.5f};
    s.Sun({0, 0, 1}, {4, 1, 0.5f});
    CHECK(Near(Seen(*card, s), 0.5f, 0.5f, 0.25f)); // Not 1 for the red.
    s.Room(0, "_added_crowns");                     // The same in a draw that adds the shine alone.
    CHECK(Near(Seen(*card, s), 0.5f, 0.5f, 0.25f));

    Square skin;
    skin.Room(0, "_skin_crowns");
    skin.crowns = CrownsAt(STILL);
    skin.pattern = {0.5f, 0.5f, 0.5f};
    Set(skin.light.sky, {0.25f, 0.25f, 0.25f});
    skin.Look(Right(90));
    skin.Sun({0, 0, 1});
    CHECK(Near(Seen(*card, skin), 0.25f + 0.5f * 1.5f));
    skin.Sun({0, 0, -1}); // From behind there is the edge alone.
    CHECK(Near(Seen(*card, skin), 0.25f + 0.5f * 0.5f));
}

TEST_CASE("the shadow of crowns lies still in the world, however a thing stands, and where its bones have put it")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Picture leaves = Places(1, 256);
    const auto part = [](double v) { return static_cast<float>(v - std::floor(v)); };
    // Pixel (2, 6) of nine: here the square itself is, before anything moves it.
    const double x = 2 * 2.5 / SIDE - 1 - 1.0 / SIDE, y = 1 - 2 * 6.5 / SIDE + 1.0 / SIDE;
    // Turned about all three axes, and once twice as large.
    const float a = 0.6f, b = 0.8f;
    for (const float size : {1.0f, 2.0f})
        for (const float away : {0.0f, 20000.0f, -160000.0f})
            for (const bool body : {false, true})
            {
                const float turn[3][3] = {{a, -b * a, b * b}, {b, a * a, -a * b}, {0, b, a}};
                float toWorld[3][4] = {};
                for (int r = 0; r < 3; ++r)
                    for (int k = 0; k < 3; ++k)
                        toWorld[r][k] = size * turn[r][k];
                toWorld[0][3] = away + 3;
                toWorld[1][3] = 5 - away;
                Square s;
                s.Room(0, "_crowns");
                s.Sun({0, 0, 1});
                s.patternPicture = &leaves;
                double place[3] = {x, y, 0};
                if (body)
                {
                    // Its one bone moves it, and the screen follows, so that the same pixel sees the same corner.
                    s.bones = {1, 0, 0, 1.5f, 0, 1, 0, -0.75f, 0, 0, 1, 2};
                    s.numbers.toScreen[0][3] = -1.5f;
                    s.numbers.toScreen[1][3] = 0.75f;
                    for (Row& row : s.rows)
                        row.bones[0] = 0;
                    place[0] += 1.5;
                    place[1] -= 0.75;
                    place[2] += 2;
                }
                const double sway[2] = {0.5, -1.25};
                s.crowns = CrownsAt(toWorld, sway);
                double world[2];
                for (int r = 0; r < 2; ++r)
                    world[r] = double{toWorld[r][0]} * place[0] + double{toWorld[r][1]} * place[1] +
                               double{toWorld[r][2]} * place[2] + double{toWorld[r][3]};
                const Four seen = Seen(*card, s, 2, 6);
                CHECK(Near(seen[0] + 0.5f / 256, part((world[0] + sway[0]) / 8), 0.001f));
                CHECK(Near(seen[1] + 0.5f / 256, part((world[1] + sway[1]) / 8), 0.001f));
            }
    // A thing half under a crown: dark in the east.
    card::Picture mask = PictureOf(2, 1, std::vector<Four>{{0, 0, 0, 1}, {1, 0, 0, 1}});
    mask.repeats = false;
    for (const float turned : {1.0f, -1.0f})
        for (const char* kind : {"_crowns", "_holes_crowns"})
        {
            const float toWorld[3][4] = {{turned, 0, 0, 0}, {0, turned, 0, 0}, {0, 0, 1, 0}};
            Square s;
            s.Room(0, kind);
            s.Sun({0, 0, 1});
            s.maskPicture = &mask;
            s.crowns = CrownsAt(toWorld);
            CHECK(Near(Seen(*card, s, 1), turned > 0 ? 1.0f : 0.0f));
            CHECK(Near(Seen(*card, s, 7), turned > 0 ? 0.0f : 1.0f));
        }
}

TEST_CASE("the shadow of crowns is found behind lamps for which a shader has no room, and goes with that of a program")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.Room(2, "_crowns");
    s.crowns = CrownsAt(STILL);
    s.pattern = {0.5f, 0.5f, 0.5f};
    s.Sun({0, 0, 1});
    for (int i = 0; i < 5; ++i)
        s.Shine({0, 0, 1000}, 1e6f, {0.125f, 0.125f, 0.125f});
    CHECK(Near(Seen(*card, s), 0.5f + 2 * 0.125f));

    Square both;
    both.slots = 2;
    both.pixel = "opened_crowns_thing.frag";
    both.crowns = CrownsAt(STILL);
    both.pattern = {0.5f, 0.5f, 0.5f};
    both.Sun({0, 0, 1});
    CHECK(Near(Seen(*card, both, 6), 0.5f));
    CHECK(Near(Seen(*card, both, 2), 0.125f + 0.125f, 0.125f, 0.125f)); // With light from below on red.
}

TEST_CASE("a lamp counts by its distance and its angle")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][2] = {{0.1f, 0.99f}, {0.2f, 0.96f}, {0.3f, 0.91f}, {0.4f, 0.84f}, {0.5f, 0.75f}, {0.6f, 0.64f},
                              {0.7f, 0.51f}, {0.8f, 0.36f}, {0.9f, 0.19f}, {1, 0},        {1.1f, 0}};
    for (const auto& [part, want] : table)
    {
        Square s;
        s.Room(1);
        s.Shine({0, 0, part * 1e4f}, 1e4f, {1, 0.5f, 2});
        CHECK(Near(Seen(*card, s), want, want / 2, want * 2, 0.02f));
    }
    const float angles[][2] = {{0, 0.75f}, {45, 0.53f}, {75, 0.19f}, {90, 0}, {120, 0}};
    for (const auto& [angle, want] : angles)
    {
        Square s;
        s.Room(1);
        const Three way = Right(angle);
        s.Shine({way[0] * 5000, 0, way[2] * 5000}, 1e4f, {1, 1, 1});
        CHECK(Near(Seen(*card, s)[0], want));
    }
}

TEST_CASE("up to eight lamps add up in one draw, each with its own way, light and shine")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const int room : {1, 2, 4, 8})
        for (int count = 0; count <= room; ++count)
        {
            Square s;
            s.Room(room);
            s.numbers.has = SHINE;
            s.colour = {0.5f, 0.5f, 0.5f, 1};
            s.Sun(Right(60), {0.5f, 0, 0});
            // Every lamp stands somewhere else and has a colour and a distance of its own; some stand low or behind.
            float want[3] = {0.125f, 0, 0};
            const float sunShine = 0.5f * std::pow(std::cos(30 * DEGREE), 30.0f);
            want[0] += sunShine;
            for (int i = 0; i < count; ++i)
            {
                const float angle = 15.0f * static_cast<float>(i) * (i & 1 ? 1.0f : -1.0f),
                            part = 0.1f * static_cast<float>(i + 1);
                const Three way = i == 6 ? Three{0, 0, -1} : i & 2 ? Up(angle) : Right(angle);
                Three light{};
                light[static_cast<std::size_t>(i % 3)] = 0.5f + 0.4f * static_cast<float>(i);
                s.Shine({way[0] * part * 1e5f, way[1] * part * 1e5f, way[2] * part * 1e5f}, 1e5f, light);
                const float strength = light[static_cast<std::size_t>(i % 3)] * (1 - part * part);
                const float faced = way[2], half = std::sqrt((1 + faced) / 2);
                if (faced > 0) // The eye is straight above, so the middle way leans by half the angle.
                    want[i % 3] += 0.5f * strength * faced + std::min(strength * std::pow(half, 30.0f), 1.0f);
            }
            CHECK(Near(Seen(*card, s), want[0], want[1], want[2], 0.012f));
        }
}

TEST_CASE("the shine of a lamp fades with the distance, and is held at 1 for each lamp")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][2] = {{1, 0.75f}, {2, 1}, {4, 1}};
    for (const auto& [strength, want] : table)
    {
        Square s;
        s.Room(4);
        s.numbers.has = SHINE;
        s.colour = {0, 0, 0, 1};
        s.Shine({0, 0, 5000}, 1e4f, {strength, 0, 0});
        CHECK(Near(Seen(*card, s)[0], want));
        s.Shine({0, 0, 5000}, 1e4f, {strength, 0, 0});
        s.Shine({0, 0, 5000}, 1e4f, {strength, 0, 0});
        CHECK(Near(Seen(*card, s)[0], 3 * want));
        s.Sun({0, 0, 1}, {1, 0, 0});
        CHECK(Near(Seen(*card, s)[0], 3 * want + 1));
        s.bump[3] = 0;
        CHECK(Near(Seen(*card, s)[0], 0));
    }
}

TEST_CASE("less shine is left of the sun and of every lamp, before it is held at 1, and all of their light")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float shares[] = {1, 0.75f, 0.5f, 0.25f, 0.1f, 0};
    // For light 1, 2 and 3.
    const float table[3][6] = {
        {0.8f, 0.6f, 0.4f, 0.2f, 0.08f, 0}, {1, 1, 0.8f, 0.4f, 0.16f, 0}, {1, 1, 1, 0.6f, 0.24f, 0}};
    for (const bool body : {false, true})
        for (std::size_t i = 0; i < 6; ++i)
        {
            Square s;
            s.Room(4);
            if (body)
                s.bones = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
            s.numbers.has = SHINE;
            s.thing.shineLeft = shares[i];
            s.bump[3] = 0.8f;
            s.colour = {0.5f, 0.5f, 0.5f, 1};
            const float one = table[0][i], two = table[1][i], three = table[2][i];
            s.Sun({0, 0, 1}, {1, 2, 3});
            CHECK(Near(Seen(*card, s), 0.5f + one, 1 + two, 1.5f + three));
            s.Shine({0, 0, 5000}, 1e7f, {3, 1, 2});
            s.Shine({0, 0, 5000}, 1e7f, {0, 0, 2});
            CHECK(Near(Seen(*card, s), 2 + one + three, 1.5f + two + one, 3.5f + three + 2 * two));
        }
}

TEST_CASE("glow takes the colour of the thing and comes on top of the light")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const float own : {0.0f, 0.5f, 1.0f})
    {
        Square s;
        s.Room(0, "_glow");
        s.glow = {1, 1, 0.5f, 1};
        Set(s.thing.ownLight, {own, 2 * own, own});
        CHECK(Near(Seen(*card, s), own, 2 * own, own / 2));
        s.colour = {0.5f, 0.5f, 0.5f, 1};
        CHECK(Near(Seen(*card, s), own / 2, own, own / 4));
        s.numbers.has = CORNER_COLOURS;
        for (Row& r : s.rows)
            r.colour = {0, 0.5f, 1};
        CHECK(Near(Seen(*card, s), 0, own / 2, own / 4));
    }
    Square s;
    s.Room(0, "_glow");
    s.Sun({0, 0, 1});
    Set(s.light.sky, {0.4f, 0.4f, -3});
    Set(s.thing.ownLight, {1, 1, 1});
    s.glow = {0, 0.5f, 1, 1};
    CHECK(Near(Seen(*card, s), 1.4f, 1.9f, 1));
}

TEST_CASE("glow and lamps go together, on things and on bodies, in fog and while they fade")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const bool body : {false, true})
    {
        Square s;
        s.Room(4, "_glow");
        if (body)
            s.bones = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
        s.colour = {0.5f, 1, 1, 0.5f};
        s.glow = {1, 0, 0, 1};
        Set(s.thing.ownLight, {1, 1, 1});
        Set(s.light.sky, {0.2f, 0.2f, 0.2f});
        s.Shine({0, 0, 5000}, 1e4f, {1, 0, 0});
        s.Shine({5000, 0, 0}, 1e4f, {9, 9, 9}); // From the side: nothing.
        s.Shine({0, 0, 5000}, 1e4f, {0, 1, 0});
        CHECK(Near(Seen(*card, s), 0.975f, 0.95f, 0.2f));
        s.numbers.has = SHINE;
        CHECK(Near(Seen(*card, s), 1.725f, 1.7f, 0.2f));

        // Half in the fog: the way of the camera makes every corner 3000 away.
        s.numbers.has = SHINE | FOG;
        for (auto& row : s.numbers.toScreen)
            for (float& number : row)
                number *= 3000 / std::sqrt(3.0f);
        Set(s.light.fog, {0, 0, 1});
        s.thing.solid = 0.5f;
        const Four seen = Seen(*card, s);
        CHECK(Near(seen, 0.8625f, 0.85f, 0.6f));
        CHECK(Near(seen[3], 0.25f));
        s.laid = card::Laid::Mixes;
        CHECK(Near(Seen(*card, s), 0.2156f, 0.2125f, 0.15f));
    }
}

TEST_CASE("shine can be added on top of a plain thing or body")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const bool body : {false, true})
    {
        Square s;
        s.Room(1);
        if (body)
            s.bones = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
        s.colour = {0.5f, 0.5f, 0.5f, 1};
        s.Sun(Right(45));
        s.Shine({3000, 0, 4000}, 1e4f, {1, 1, 1});
        s.Look(Right(-20));
        Set(s.light.sky, {0.1f, 0.1f, 0.1f});
        s.numbers.has = SHINE;
        const float once = Seen(*card, s)[0];
        Square plain = s, loose = s;
        plain.numbers.has = 0;
        loose.colour = {0, 0, 0, 1};
        Set(loose.light.sky, {0, 0, 0});
        loose.laid = card::Laid::Adds;
        CHECK(Near(Seen(*card, plain)[0] + Seen(*card, loose)[0], once, 1e-4f));
        CHECK(Seen(*card, loose)[0] > 0.3f);
    }
}

TEST_CASE("every shader puts a corner on the same spot to the last bit")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const bool body : {false, true})
    {
        Square s;
        s.numbers.has = SHINE | FOG;
        const float some[4][4] = {{0.876713644f, 0.17201264f, -0.948841761f, -13.6899619f},
                                  {1.50554578f, -1.33449822f, 1.14917155f, 5.40504755f},
                                  {-0.35391053f, -0.806820717f, -0.473273385f, 35.2247792f},
                                  {-0.353875139f, -0.806740035f, -0.473226058f, 35.3212567f}};
        std::memcpy(s.numbers.toScreen, some, sizeof(some));
        if (body)
            s.bones = {0.9f, 0.1f, 0.3f, 7.7f, -0.2f, 1.1f, 0.13f, 3.1f, 0.31f, 0.07f, 0.93f, -1.9f,
                       0.7f, 0.3f, 0.5f, 1.3f, 0.21f, 0.9f, 0.17f, 0.7f, 0.11f, 0.23f, 1.07f, 2.3f};
        for (std::size_t i = 0; i < 4; ++i)
        {
            const float f = static_cast<float>(i);
            s.rows[i].place = {1.37f * f - 2.1f, 3.3f / (f + 1.7f), 0.77f * f * f};
            s.rows[i].weights = {0.31f, 0.17f + 0.1f * f, 0.23f};
            s.rows[i].bones[1] = s.rows[i].bones[3] = 1;
        }
        float first[16] = {};
        const auto look = [&](const char* mirror, int room, std::size_t floats)
        {
            s.lamps.clear();
            for (int i = 0; i < room; ++i)
                s.Shine({5, 6, 7}, 100, {1, 1, 1});
            card::Mesh mesh;
            card::Draw draw;
            REQUIRE(s.Give(mesh, draw));
            draw.vertex = "seen_" + (*mirror ? std::string(mirror) : draw.vertex);
            std::vector<float> seen;
            std::string error;
            REQUIRE(card->Corners(draw, static_cast<std::uint32_t>(floats), seen, error));
            float spots[16];
            for (std::size_t i = 0; i < 4; ++i)
                std::memcpy(spots + 4 * i, &seen[i * floats], 16);
            if (first[3] == 0)
                std::memcpy(first, spots, sizeof(first));
            CHECK(std::memcmp(first, spots, sizeof(first)) == 0);
        };
        for (const int room : {0, 1, 2, 4, 8})
        {
            const std::size_t lamps = static_cast<std::size_t>(room);
            s.Room(room);
            look("", room, 22 + 6 * lamps);
            s.Room(room, "_skin");
            look("", room, 25 + 3 * lamps);
            s.Room(room, "_skin_shiny");
            look("", room, 25 + 6 * lamps);
        }
        s.Room(0, "_fine");
        look("", 0, 22);
        if (!body)
            look("mirror.vert", 0, 16);
    }
}

TEST_CASE("with fine light a vertex half reads nothing from the row of the thing")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const bool body : {false, true})
    {
        Square s;
        s.Room(0, "_fine");
        s.numbers.has = SHINE | FOG | CORNER_COLOURS;
        if (body)
            s.bones = {0, 1, 0, 7, -1, 0, 0, 3, 0, 0, 1, 5};
        for (std::size_t i = 0; i < 4; ++i)
            s.rows[i].place = {1.5f * static_cast<float>(i), 2, -0.25f * static_cast<float>(i)};
        card::Mesh mesh;
        card::Draw draw;
        REQUIRE(s.Give(mesh, draw));
        draw.vertex = "seen_" + draw.vertex;
        std::vector<float> seen, other;
        std::string error;
        REQUIRE(card->Corners(draw, 22, seen, error));
        for (std::size_t i = 0; i < 4; ++i)
        {
            const Three& place = s.rows[i].place;
            CHECK(Near(seen[22 * i + 10], body ? place[1] + 7 : place[0])); // The place that counts for the light.
        }
        // Another row, with other numbers in it.
        Numbers numbers = s.numbers;
        numbers.thing = numbers.light;
        draw.numbers = BytesOf(numbers);
        REQUIRE(card->Corners(draw, 22, other, error));
        CHECK(seen == other);
    }
}

TEST_CASE("a second draw with other shaders hits the same pixels at the same depth")
{
    card::Card* card = Here();
    if (!card)
        return;
    std::uint32_t chance = 1;
    const auto between = [&](float low, float high)
    {
        chance = chance * 1664525 + 1013904223;
        return low + (high - low) * static_cast<float>(chance >> 8) / 16777216.0f;
    };
    for (const bool body : {false, true})
    {
        Square s;
        s.numbers.has = SHINE | FOG;
        const float some[4][4] = {{0.0171f, 0.0034f, -0.0019f, 0.137f},
                                  {0.0031f, -0.0133f, 0.0115f, -0.054f},
                                  {-0.0035f, -0.0081f, -0.0047f, 1.522f},
                                  {-0.00353f, -0.00807f, -0.00473f, 1.532f}};
        std::memcpy(s.numbers.toScreen, some, sizeof(some));
        if (body)
            s.bones = {0.9f, 0.1f, 0.3f, 7.7f, -0.2f, 1.1f, 0.13f, 3.1f, 0.31f, 0.07f, 0.93f, -1.9f,
                       0.7f, 0.3f, 0.5f, 1.3f, 0.21f, 0.9f, 0.17f, 0.7f, 0.11f, 0.23f, 1.07f, 2.3f};
        std::vector<Row> corners(300, s.rows[0]);
        for (Row& row : corners)
        {
            row.place = {between(-40, 40), between(-40, 40), between(-40, 40)};
            row.weights = {between(0, 0.3f), between(0, 0.3f), between(0, 0.3f)};
            row.bones[1] = row.bones[3] = 1;
        }
        std::vector<float> first;
        for (const char* kind : {"", "_matt", "_depth", "_depth_matt", "_fine", "_fine_depth"})
            for (const int room : {0, 1, 2, 4, 8})
            {
                const bool matt = std::strstr(kind, "_matt") != nullptr;
                if ((matt && room == 0) ||
                    ((std::strcmp(kind, "_depth_matt") == 0 || std::strcmp(kind, "_fine_depth") == 0) && room != 4))
                    continue;
                s.Room(room, kind);
                s.lamps.clear();
                for (int i = 0; i < room; ++i)
                    s.Shine({5, 6, 7}, 100, {1, 1, 1});
                card::Mesh mesh;
                card::Draw draw;
                REQUIRE(s.Give(mesh, draw));
                mesh.rows = BytesOf(corners);
                mesh.triangles.clear();
                for (std::uint16_t i = 0; i < 300; ++i)
                    mesh.triangles.push_back(i);
                mesh.strip = false;
                const card::Picture white = OneDot({1, 1, 1, 1}), flat = OneDot({0.5f, 0.5f, 1, 1});
                draw.pictures = {&white, &flat};
                std::vector<float> depth, colour;
                std::string error;
                REQUIRE(card->Render(256, 256, {0, 0, 256, 256}, {draw}, &colour, depth, error));
                if (first.empty())
                    first = depth;
                std::size_t covered = 0, other = 0;
                for (std::size_t i = 0; i < depth.size(); ++i)
                {
                    covered += depth[i] < 1;
                    other += depth[i] != first[i];
                }
                CHECK(covered > 10000);
                CHECK_EQ(other, std::size_t{0});
            }
    }
}

TEST_CASE("a program hears how much a shadow can take, and at the end how much of the light was sun")
{
    card::Card* card = Here();
    if (!card)
        return;
    // The thing is dark and stands in fog, which must not show in what an opening is given.
    Square s;
    s.colour = {0.1f, 0.1f, 0.1f, 1};
    s.bump[3] = 0.5f;
    s.numbers.has = SHINE | FOG;
    SetFog(s.light, 0, 1);
    Set(s.light.sky, {0, 0.5f, 0});
    s.Sun({0, 0, 1}, {0.8f, 0, 0});
    s.Room(2);
    s.Shine({0, 0, 1000}, 1e6f, {0, 0, 0.25f});
    s.Shine({0, 0, 1000}, 1e6f, {0, 0, 1});
    for (auto& row : s.numbers.toScreen) // Four away, and still in the same place.
        for (float& x : row)
            x *= 4;
    const Three lit[6] = {{0.8f, 0, 0}, {0.8f, 0.5f, 1.25f}, {1.2f, 0, 0}, {0, 0, 1.5f}, {1, 4, 0}, {0, 0, 1}};
    const Three shaded[6] = {{0.2f, 0, 0}, {0.325f, 0.5f, 0.5f}, {1.2f, 0, 0}, {0, 0, 1.5f}, {0.25f, 4, 0}, {0, 0, 1}};
    for (std::size_t show = 0; show < 6; ++show)
    {
        s.pixel = "shown" + std::to_string(show + 1) + "_thing.frag";
        CHECK(Near(Seen(*card, s, 6), lit[show][0], lit[show][1], lit[show][2]));
        CHECK(Near(Seen(*card, s, 2), shaded[show][0], shaded[show][1], shaded[show][2]));
    }
}

TEST_CASE("a matt thing gets the same light from its lamps, and no shine of theirs")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const int room : {1, 2, 4, 8})
        for (const bool body : {false, true})
        {
            Square s;
            s.Room(room);
            if (body)
                s.bones = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
            s.Sun(Right(30), {0.5f, 0.5f, 0.5f});
            s.bump = {0.6f, 0.45f, 0.9f, 1};
            for (int i = 0; i < room; ++i)
                s.Shine({3000.0f * static_cast<float>(i % 3), -900.0f * static_cast<float>(i), 4000}, 1e4f,
                        {0.2f, 0.3f, 1});
            const Four want = Seen(*card, s);
            s.Room(room, "_matt");
            CHECK(Near(Seen(*card, s), want[0], want[1], want[2], 1e-5f));
            s.lamps.clear();
            s.numbers.has = SHINE; // That of the sun stays.
            s.colour = {0, 0, 0, 1};
            s.bump = {0.5f, 0.5f, 1, 1};
            s.Look(Right(-30));
            CHECK(Near(Seen(*card, s)[0], 0.5f));
            s.Sun(Right(30), {0, 0, 0});
            s.Shine({0, 0, 5000}, 1e4f, {1, 1, 1});
            s.Look({0, 0, 1});
            CHECK(Near(Seen(*card, s)[0], 0));
        }
}

TEST_CASE("the picture of a stone with depth moves by its height and the way to the eye")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float angles[7] = {0, 15, 30, 45, 60, 75, 89.9f};
    // In hundredths of the picture.
    const float table[3][7] = {
        {0, 0.52f, 1, 1.41f, 1.73f, 1.93f, 2}, {0, 0.26f, 0.5f, 0.71f, 0.87f, 0.97f, 1}, {0, 0, 0, 0, 0, 0, 0}};
    for (const bool body : {false, true})
        for (int i = 0; i < 5; ++i)
        {
            const card::Picture places = Places(1 - 0.25f * static_cast<float>(i));
            Square s = Stone(0);
            s.picture = &places;
            if (body)
                s.bones = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
            for (std::size_t k = 0; k < 7; ++k)
            {
                const float far = i < 2 ? table[i][k] : i > 2 ? -table[4 - i][k] : 0;
                s.Look(Right(angles[k]));
                Four seen = Seen(*card, s);
                CHECK(Near(PlaceOf(seen[0]), 0.5f + far / 100, 0.0002f));
                CHECK(Near(PlaceOf(seen[1]), 0.5f, 0.0002f));
                s.Look(Up(angles[k]));
                seen = Seen(*card, s);
                CHECK(Near(PlaceOf(seen[0]), 0.5f, 0.0002f));
                CHECK(Near(PlaceOf(seen[1]), 0.5f + far / 100, 0.0002f));
            }
        }
}

TEST_CASE("bumps and shine of a stone with depth move along, and its height is no alpha")
{
    card::Card* card = Here();
    if (!card)
        return;
    // Left of the middle one half of each picture, right of it the other. The move goes to the right or to the left.
    const auto halves = [](const std::array<int, 4>& left, const std::array<int, 4>& right)
    {
        card::Picture p;
        p.width = 64;
        p.height = 1;
        for (int x = 0; x < 64; ++x)
            for (const int part : x < 32 ? left : right)
                p.bytes.push_back(static_cast<std::uint8_t>(part));
        return p;
    };
    // The front of the stone. The right half faces the sun and shines, the left half faces away.
    const card::Picture colour = halves({255, 0, 0, 255}, {0, 255, 0, 255});
    const card::Picture bumps = halves({0, 128, 128, 0}, {255, 128, 128, 255});
    Square s = Stone(0);
    s.picture = &colour;
    s.bumps = &bumps;
    s.thing.solid = 0.5f;
    s.thing.shinePower = 0; // Every way shines alike.
    s.numbers.has = SHINE;
    Set(s.light.sky, {0.25f, 0.25f, 0.25f});
    s.Sun(Right(90), {0.5f, 0.5f, 0.5f});
    s.Look(Right(60));
    Four seen = Seen(*card, s);
    CHECK(Near(seen, 0.5f, 1.25f, 0.5f));
    CHECK(Near(seen[3], 0.5f));
    s.Look(Right(-60));
    seen = Seen(*card, s);
    CHECK(Near(seen, 0.25f, 0, 0));
    CHECK(Near(seen[3], 0.5f));
    // The bottom of a joint is seen whole too.
    s.picture = nullptr;
    s.bumps = nullptr;
    s.numbers.has = 0;
    s.colour = {1, 1, 1, 0};
    seen = Seen(*card, s);
    CHECK(Near(seen, 0.25f, 0.25f, 0.25f));
    CHECK(Near(seen[3], 0.5f));
}

TEST_CASE("a stone of middle height looks as a plain thing, with lamps, shine and fog")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const bool body : {false, true})
        for (const int room : {0, 1, 2, 4, 8})
        {
            Square s = Stone(room, "");
            if (body)
                s.bones = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
            s.numbers.has = SHINE | FOG | CORNER_COLOURS;
            SetFog(s.light, 0, 5);
            Set(s.light.fog, {0.1f, 0.2f, 0.3f});
            s.colour = {0.3f, 0.6f, 0.9f, 0.5f};
            s.bump = {0.6f, 0.45f, 0.9f, 0.7f};
            s.Sun(Right(30), {0.5f, 0.4f, 0.3f});
            s.Look(Up(30));
            for (int i = 0; i < room; ++i)
                s.Shine({3000.0f * static_cast<float>(i % 3), -900.0f * static_cast<float>(i), 4000}, 1e4f,
                        {0.2f, 0.3f, 1});
            const Four want = Seen(*card, s);
            s.Room(room, "_depth");
            CHECK(Near(Seen(*card, s), want[0], want[1], want[2], 1e-4f));
            if (room != 4)
                continue;
            s.numbers.has = FOG;
            const Four matt = Seen(*card, s);
            s.Room(room, "_depth_matt");
            CHECK(Near(Seen(*card, s), matt[0], matt[1], matt[2], 1e-4f));
        }
}

TEST_CASE("with fine light a lamp close by is worked out at the pixel, with its shine")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const int room : {1, 2, 4, 8})
        for (const bool body : {false, true})
        {
            Square s;
            s.Room(room, "_fine");
            if (body)
                s.bones = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
            s.Shine({0, 0, 1}, 1e4f, {1, 0.5f, 0});
            // Pixel 4 lies 1/9 to the left of the middle and above it, as in the pictures of the game, and pixel 2 5/9.
            const float middle = 1 / std::sqrt(1 + 2.0f / 81), aside = 1 / std::sqrt(1 + 26.0f / 81);
            CHECK(Near(Seen(*card, s), middle, middle / 2, 0));
            CHECK(Near(Seen(*card, s, 2), aside, aside / 2, 0));
            Set(s.thing.eye, {0, 0, 1});
            s.numbers.has = SHINE;
            for (const auto& [x, cosine] : {std::pair<std::size_t, float>{4, middle}, {2, aside}})
            {
                const float all = cosine + std::pow(cosine, 30.0f);
                CHECK(Near(Seen(*card, s, x), all, all / 2, 0));
            }
        }
    // With the way from the corners too: all of them are as far away, so between them it points at the lamp.
    Square s;
    s.Room(1);
    s.Shine({0, 0, 1}, 1e4f, {1, 0.5f, 0});
    CHECK(Near(Seen(*card, s)[0], 1 / std::sqrt(1 + 2.0f / 81)));
}

TEST_CASE("with fine light a bent surface is not darker between its corners")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const char* kind : {"", "_fine"})
    {
        Square s;
        s.Room(0, kind);
        s.Sun({0, 0, 1});
        for (int i = 0; i < 4; ++i)
        {
            const float turned = i & 1 ? 60.0f : -60.0f;
            s.rows[i].facing = Right(turned);
            s.rows[i].right = Right(turned + 90);
        }
        const float want = *kind ? 1 / std::sqrt(1 + 3.0f / 81) : 0.5f; // Turned a little at 1/9 from the middle.
        CHECK(Near(Seen(*card, s), want, want, want));
    }
}

TEST_CASE("on a flat surface with everything far away fine light is the same light")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const int room : {0, 1, 2, 4, 8})
        for (const char* kind : {"", "_glow", "_holes", "_depth"})
        {
            const bool deep = std::strcmp(kind, "_depth") == 0, holes = std::strcmp(kind, "_holes") == 0;
            if ((deep && room != 4) || (holes && room != 0 && room != 4))
                continue;
            Square s;
            const card::Picture places = Places(0.9f);
            if (deep)
                s.picture = &places;
            s.Room(room, kind);
            s.numbers.has = SHINE | FOG | CORNER_COLOURS;
            s.rows[1].colour = {0.2f, 0.7f, 1};
            SetFog(s.light, 0, 5);
            Set(s.light.fog, {0.3f, 0.1f, 0.2f});
            Set(s.light.sky, {0.1f, 0.2f, 0.1f});
            Set(s.thing.ownLight, {0.4f, 0, 0});
            s.glow = {1, 1, 1, 1};
            s.colour = {0.5f, 0.6f, 0.7f, 0.8f};
            s.bump = {0.6f, 0.4f, 0.9f, 0.7f};
            s.thing.shineLeft = 0.7f;
            s.Sun(Right(40), {0.5f, 0.6f, 0.4f});
            s.Look(Up(-30));
            for (int i = 0; i < room; ++i)
                s.Shine({3e5f * static_cast<float>(i % 3), -9e4f * static_cast<float>(i), 4e5f}, 1e6f, {0.2f, 0.3f, 1});
            const Four want = Seen(*card, s);
            s.Room(room, (std::string("_fine") + kind).c_str());
            const Four got = Seen(*card, s);
            CHECK(Near(got, want[0], want[1], want[2], 1e-3f));
            CHECK(Near(got[3], want[3], 1e-5f));
        }
}

TEST_CASE("light from below hears which side of a surface is seen")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.Room(2);
    s.pixel = "shown6_thing.frag";
    s.backs = true;
    CHECK(Near(Seen(*card, s, 2, 6), 0, 0, 1));
    std::swap(s.rows[1], s.rows[2]);
    CHECK(Near(Seen(*card, s, 2, 6), 0, 0, -1));
}

TEST_CASE("a draw that is added gives its lamps and its shine, and nothing that counts once")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.Room(2);
    s.numbers.has = SHINE | FOG;
    SetFog(s.light, 0, 4 * std::sqrt(3.0f)); // A quarter of it at every corner, and so everywhere.
    Set(s.light.fog, {5, 5, 5});
    Set(s.light.sky, {5, 5, 5});
    s.Sun({0, 0, 1}, {0, 0, 0});
    s.colour = {0.5f, 0.5f, 0.5f, 1};
    s.Shine({0, 0, 1000}, 1e6f, {0.8f, 0, 0});
    s.Shine({0, 0, 1000}, 1e6f, {0, 0.4f, 0});
    s.pixel = "thing_2_added.frag";
    CHECK(Near(Seen(*card, s), 0.9f, 0.45f, 0, 0.01f));
    // The shadows of its lamps are asked for, and the end is not.
    s.pixel = "opened_added_thing.frag";
    CHECK(Near(Seen(*card, s, 6), 0.9f, 0.45f, 0, 0.02f));
    CHECK(Near(Seen(*card, s, 2), 0, 0.225f, 0, 0.02f));
    // Shine alone, of the sun.
    s.Room(0, "_added");
    s.lamps.clear();
    s.colour = {0, 0, 0, 1};
    s.Sun({0, 0, 1}, {0.4f, 0.8f, 0});
    CHECK(Near(Seen(*card, s), 0.3f, 0.6f, 0, 0.01f));
}

TEST_CASE("skin gets light along its edges, wherever the light stands, and none from the sky")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][2] = {{0, 0},      {30, 0},     {45, 0.01f}, {60, 0.06f},
                              {70, 0.14f}, {80, 0.28f}, {90, 0.50f}, {120, 0.50f}};
    for (const char* kind : {"_skin", "_fine_skin"})
        for (const auto& [angle, edge] : table)
        {
            Square s;
            s.Room(4, kind);
            s.Look(Right(angle));
            s.Sun({0, 0, -1}, {1, 0.5f, 0});
            CHECK(Near(Seen(*card, s), edge, edge / 2, 0, 0.008f));
            s.Sun({0, 0, 1}, {1, 0.5f, 0});
            Set(s.light.sky, {0, 0, 0.5f});
            CHECK(Near(Seen(*card, s), 1 + edge, (1 + edge) / 2, 0.5f, 0.008f));
            // The bump turns away from the eye, not the surface.
            s.Look({0, 0, 1});
            s.Sun({0, 0, -1});
            Set(s.light.sky, {0, 0, 0});
            const Three leans = Up(angle);
            s.bump = {leans[0] / 2 + 0.5f, leans[1] / 2 + 0.5f, leans[2] / 2 + 0.5f, 1};
            const float sun = std::max(-leans[2], 0.0f);
            CHECK(Near(Seen(*card, s)[0], sun + edge, 0.008f));
        }
}

TEST_CASE("every lamp gives skin its own light along the edge, less with the distance")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const int room : {1, 2, 4, 8})
        for (const bool body : {false, true})
        {
            Square s;
            s.Room(room, "_skin");
            if (body)
                s.bones = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
            s.Look(Right(90));
            Three want{};
            for (int i = 0; i < room; ++i)
            {
                const std::size_t part = static_cast<std::size_t>(i % 3);
                Three strength{};
                strength[part] = 0.2f * static_cast<float>(i + 1);
                // Every second one stands behind the surface. At half of its reach three quarters are left.
                const bool behind = i & 1;
                s.Shine({0, 0, behind ? -5e4f : 5e4f}, 1e5f, strength);
                want[part] += strength[part] * 0.75f * (behind ? 0.5f : 1.5f);
            }
            CHECK(Near(Seen(*card, s), want[0], want[1], want[2]));
        }
}

TEST_CASE("the face tone is added and the face detail multiplies, before the corner colour and the light")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.Room(0, "_skin");
    s.Sun({0, 0, 1});
    s.colour = {0.5f, 0.5f, 0.5f, 0.6f};
    const float tones[][2] = {{0.2f, 0}, {0.3f, 0.1f}, {0.4f, 0.3f}, {0.5f, 0.5f}, {0.6f, 0.7f}, {0.7f, 0.9f}};
    for (const auto& [tone, want] : tones)
    {
        s.tone = {tone, 0.5f, 0.6f, 0};
        CHECK(Near(Seen(*card, s), want, 0.5f, 0.7f));
    }
    s.tone = {0.5f, 0.5f, 0.5f, 1};
    const float details[][2] = {{0, 0}, {0.125f, 0.25f}, {0.25f, 0.5f}, {0.375f, 0.75f}, {0.5f, 1}};
    for (const auto& [detail, want] : details)
    {
        s.detail = {detail, 0.25f, 0.5f, 0};
        CHECK(Near(Seen(*card, s), want, 0.5f, 1));
    }
    // The tone first: (0.5 + 0.2) x 2, and not 0.5 x 2 + 0.2. Never below 0, also when something comes on top.
    s.tone = {0.6f, 0.1f, 0.5f, 1};
    s.detail = {0.5f, 0.5f, 0.5f, 1};
    s.numbers.has = CORNER_COLOURS | SHINE; // Without SHINY it has no shine.
    s.bump = {0.5f, 0.5f, 1, 1};
    for (Row& r : s.rows)
        r.colour = {0.5f, 1, 0.25f};
    s.thing.solid = 0.5f;
    const Four seen = Seen(*card, s);
    CHECK(Near(seen, 0.7f, 0, 0.25f));
    CHECK(Near(seen[3], 0.3f));
}

TEST_CASE("skin that shines has the shine of a plain thing, on top of the skin as it was")
{
    card::Card* card = Here();
    if (!card)
        return;
    const Four black{0, 0, 0, 1};
    for (const int room : {0, 1, 2, 4, 8})
        for (const bool fine : {false, true})
            for (const bool body : {false, true})
                for (const int lamps : {0, room / 2, room})
                {
                    if (fine && room != 4)
                        continue;
                    // A bent surface in slanting light, with an eye and lamps so close by that every spot sees them in
                    // another way. Some of the lights are above 1, where the shine is held.
                    Square s;
                    if (body)
                        s.bones = {0.96f, -0.28f, 0, 0.03f, 0.28f, 0.96f, 0, -0.02f, 0, 0, 1, 0.1f};
                    for (Row& row : s.rows)
                    {
                        row.facing = {0.4f * row.place[0], 0.3f * row.place[1], 0.85f};
                        row.colour = {0.5f, 1, 0.25f};
                    }
                    s.Sun({0.36f, 0.48f, 0.8f}, {1.8f, 0.9f, 0.3f});
                    Set(s.thing.eye, {-1, 0.5f, 2.5f});
                    s.thing.shinePower = 6;
                    s.thing.shineLeft = 0.8f;
                    for (int i = 0; i < lamps; ++i)
                    {
                        const float to = static_cast<float>(i);
                        s.Shine({2 - to, 0.6f * to - 1, 1.5f + 0.2f * to}, 6 + to, {0.3f, 0.2f * to, 2.0f / (to + 1)});
                    }
                    s.bump = {0.6f, 0.45f, 0.95f, 0.9f};
                    s.colour = {0.5f, 0.4f, 0.3f, 1};
                    s.tone = {0.55f, 0.45f, 0.5f, 1};
                    s.detail = {0.3f, 0.2f, 0.25f, 1};
                    Set(s.light.sky, {0.1f, 0.2f, 0.3f});
                    const auto seen = [&](const char* kind, std::uint32_t has, bool dark, std::size_t x, std::size_t y)
                    {
                        Square other = s;
                        other.Room(room, kind);
                        other.numbers.has = CORNER_COLOURS | has;
                        if (dark) // Then its shine is all that is left.
                        {
                            other.colour = black;
                            other.tone = {0.5f, 0.5f, 0.5f, 1};
                        }
                        return Seen(*card, other, x, y);
                    };
                    const char *const plain = fine ? "_fine" : "", *const skin = fine ? "_fine_skin" : "_skin",
                                      *const shiny = fine ? "_fine_skin_shiny" : "_skin_shiny";
                    for (const std::size_t x : {SIDE / 4, SIDE / 2, SIDE - 2})
                    {
                        const std::size_t y = SIDE - 1 - x / 2;
                        const Four shine = seen(plain, SHINE, true, x, y), without = seen(skin, 0, false, x, y);
                        CHECK(shine[0] > 0.05f);
                        CHECK(Near(seen(shiny, SHINE, true, x, y), shine[0], shine[1], shine[2], 1e-5f));
                        CHECK(Near(seen(shiny, SHINE, false, x, y), without[0] + shine[0], without[1] + shine[1],
                                   without[2] + shine[2], 1e-5f));
                        // Without shine it is the skin that cannot shine, but for the rounding of the card. That one
                        // never does.
                        CHECK(Near(seen(shiny, 0, false, x, y), without[0], without[1], without[2], 1e-6f));
                        CHECK(seen(skin, SHINE, false, x, y) == without);
                    }
                }
}

TEST_CASE("the light along the edge of skin gives no shine, and fog goes over the shine")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const char* kind : {"_skin_shiny", "_fine_skin_shiny"})
        for (const bool lamp : {false, true})
        {
            Square s;
            s.Room(4, kind);
            s.numbers.has = SHINE;
            s.thing.shinePower = 0; // Mirrors every way alike.
            const auto light = [&](const Three& way, const Three& strength)
            {
                s.lamps.clear();
                s.Sun(way, lamp ? Three{0, 0, 0} : strength);
                if (lamp)
                    s.Shine({way[0] * 1e4f, way[1] * 1e4f, way[2] * 1e4f}, 1e7f, strength);
            };
            // From behind only the light along the edge is left, with an eye that looks along the surface.
            s.Look(Right(90));
            light(Right(130), {1, 0.5f, 0});
            CHECK(Near(Seen(*card, s), 0.5f, 0.25f, 0));
            // Straight above: the light, a half of it along the edge, and shine up to 1.
            light({0, 0, 1}, {2, 0.5f, 0});
            CHECK(Near(Seen(*card, s), 4, 1.25f, 0));
            // Holds for black skin as well, whatever the pictures of the face multiply.
            s.colour = {0, 0, 0, 1};
            s.detail = {0.5f, 0, 1, 1};
            CHECK(Near(Seen(*card, s), 1, 0.5f, 0));
            s.numbers.has = SHINE | FOG;
            SetFog(s.light, 0, 4 * std::sqrt(3.0f)); // A quarter of it at every corner, and so everywhere.
            Set(s.light.fog, {0, 0, 1});
            CHECK(Near(Seen(*card, s), 0.75f, 0.375f, 0.25f, 0.01f));
        }
}

TEST_CASE("skin with lamps takes the fog as everything does")
{
    card::Card* card = Here();
    if (!card)
        return;
    Square s;
    s.Room(1, "_skin");
    s.numbers.has = FOG;
    SetFog(s.light, 0, 4 * std::sqrt(3.0f)); // A quarter of it at every corner, and so everywhere.
    Set(s.light.fog, {0, 1, 0});
    s.Sun({0, 0, 1}, {0.4f, 0, 0});
    s.Shine({0, 0, 1000}, 1e6f, {0, 0, 0.8f});
    CHECK(Near(Seen(*card, s), 0.3f, 0.25f, 0.6f, 0.01f));
}

namespace
{
// The mirror over an eye whose ball has its middle right behind the square, so far away that all of it faces one way.
struct Glance
{
    Square square;
    Mirror mirror{};
    Four mirrored{0.2f, 0.1f, 0.05f, 1};
    const card::Picture* side = nullptr; // In place of `mirrored`.

    Glance()
    {
        for (int i = 0; i < 3; ++i)
            mirror.toWorld[i][i] = 1;
        mirror.middle[2] = -1e5f;
        mirror.strength = 1;
        Set(mirror.light, {1, 1, 1});
        Look(Right(0));
    }
    void Look(const Three& from)
    {
        for (int i = 0; i < 3; ++i)
            mirror.eye[i] = from[static_cast<std::size_t>(i)] * 1e6f;
    }
    Four Seen(card::Card& card)
    {
        card::Mesh mesh;
        card::Draw draw;
        square.Give(mesh, draw);
        Rows rows(draw.rows.data(), draw.rows.size() * 4);
        rows.Put(Light{});
        square.numbers.thing = rows.Put(mirror);
        draw.numbers = BytesOf(square.numbers);
        draw.vertex = "mirror.vert";
        draw.pixel = "mirror.frag";
        draw.laid = card::Laid::Adds;
        const card::Picture colour = OneDot(square.colour);
        card::Picture dots = side ? *side : OneDot(mirrored);
        dots.cube = true;
        draw.pictures = {&colour, &dots};
        std::vector<float> seen, depth;
        std::string error;
        const bool drawn = card.Render(SIDE, SIDE, {0, 0, SIDE, SIDE}, {draw}, &seen, depth, error);
        CHECK(drawn);
        const std::size_t at = 3 * (SIDE / 2 * SIDE + SIDE / 2);
        return drawn ? Four{seen[at], seen[at + 1], seen[at + 2], 1} : Four{};
    }
};
} // namespace

TEST_CASE("an eye mirrors only when it looks at you")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][2] = {{0, 1},      {18, 1},     {20, 0.99f}, {22, 0.94f}, {25, 0.79f}, {28, 0.58f},
                              {30, 0.41f}, {32, 0.24f}, {35, 0.04f}, {37, 0},     {80, 0},     {180, 0}};
    for (const auto& [angle, left] : table)
    {
        Glance g;
        g.Look(Right(angle));
        // What the mesh says of its facing does not count.
        for (Row& r : g.square.rows)
            r.facing = Up(70);
        CHECK(Near(g.Seen(*card), 0.6f * left, 0.3f * left, 0.15f * left));
    }
}

TEST_CASE("the mirror of an eye takes the light, its strength, the alpha of the eye and the corner colour")
{
    card::Card* card = Here();
    if (!card)
        return;
    Glance g;
    Set(g.mirror.light, {2, 1, 0.5f});
    g.mirror.strength = 0.5f;
    g.square.colour = {0.1f, 0.9f, 0, 0.5f};
    for (Row& r : g.square.rows)
        r.colour = {0.5f, 1, 0};
    CHECK(Near(g.Seen(*card), 0.3f, 0.075f, 0.01875f));
    g.square.numbers.has = CORNER_COLOURS;
    CHECK(Near(g.Seen(*card), 0.15f, 0.075f, 0));
}

TEST_CASE("an eye mirrors what lies on the other side of where it looks")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Picture places = Places(1);
    const float aside = std::tan(10 * DEGREE) / 2;
    // The side of a cube that faces z has x to its right and y up.
    for (const float turned : {10.0f, -10.0f})
    {
        const float way = turned > 0 ? -aside : aside;
        Glance g;
        g.side = &places;
        g.Look(Right(turned));
        const Four right = g.Seen(*card);
        CHECK(Near(PlaceOf(right[0] / 3), 0.5f + way));
        CHECK(Near(PlaceOf(right[1] / 3), 0.5f));
        g.Look(Up(turned));
        const Four up = g.Seen(*card);
        CHECK(Near(PlaceOf(up[0] / 3), 0.5f));
        CHECK(Near(PlaceOf(up[1] / 3), 0.5f - way));
    }
}

TEST_CASE("the ball of an eye and who looks at it are places in the world")
{
    card::Card* card = Here();
    if (!card)
        return;
    // The head is turned a quarter to the right and stands far away: its own z is x in the world.
    Glance g;
    const float toWorld[3][4] = {{0, 0, 1, 700}, {0, 1, 0, -300}, {-1, 0, 0, 50}};
    std::memcpy(g.mirror.toWorld, toWorld, sizeof(toWorld));
    Set(g.mirror.middle, {700 - 1e5f, -300, 50});
    Set(g.mirror.eye, {1e6f, 0, 0});
    CHECK(Near(g.Seen(*card), 0.6f, 0.3f, 0.15f));
    Set(g.mirror.eye, {0, 0, 1e6f});
    CHECK(Near(g.Seen(*card), 0, 0, 0));
}

namespace
{
// A picture of bands whose strength is `across` times how far it is read to the right, and `down` times how far down.
card::Picture Bands(float across, float down)
{
    card::Picture p;
    p.kind = card::Kind::Floats;
    p.smooth = true;
    p.width = p.height = 64;
    std::vector<float> dots;
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x)
            for (const float part :
                 {9.0f, 9.0f, 9.0f,
                  (across * (static_cast<float>(x) + 0.5f) + down * (static_cast<float>(y) + 0.5f)) / 64})
                dots.push_back(part);
    p.bytes = BytesOf(dots);
    return p;
}

// Hair with a picture of its bands. The colour of the hair changes nothing.
Square Hair(int lamps, const card::Picture& bands, const char* kind = "_fine_hair")
{
    Square s;
    s.Room(lamps, kind);
    s.band = &bands;
    s.Sun({0, 0, 1}, {0, 0, 0});
    Set(s.thing.ownLight, {0.5f, 0.5f, 0.5f});
    return s;
}

// How far the soft facing of hair leans, for a bump that leans so far.
float Soft(float degrees) { return std::atan2(std::sin(degrees * DEGREE), std::cos(degrees * DEGREE) + 2) / DEGREE; }
float Cosine(float degrees) { return std::cos(degrees * DEGREE); }
} // namespace

TEST_CASE("the colour of the hair works by the green of the corner, over the layer and the colour")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Picture none = Bands(0, 0);
    for (const bool body : {false, true})
    {
        Square s = Hair(0, none);
        if (body)
            s.bones = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
        Set(s.light.sky, {1, 1, 1});
        s.numbers.has = CORNER_COLOURS;
        s.colour = {0.5f, 0.5f, 0.5f, 0.8f};
        s.thing.solid = 0.5f;
        Set(s.thing.ownLight, {0.1f, 0.5f, 1});
        const float table[][4] = {{0, 0.5f, 0.5f, 0.5f}, {0.5f, 0.3f, 0.5f, 0.75f}, {1, 0.1f, 0.5f, 1}};
        for (const auto& [green, red, middle, blue] : table)
        {
            for (Row& r : s.rows)
                r.colour = {0.3f, green, 0.7f}; // Red and blue do not count.
            const Four seen = Seen(*card, s);
            CHECK(Near(seen, red, middle, blue));
            CHECK(Near(seen[3], 0.4f));
        }
        // The layer lies over the colour by its own alpha, and changes nothing in the alpha that comes out.
        Set(s.thing.ownLight, {0.5f, 0.5f, 0.5f});
        s.layer = {1, 0, 0.1f, 0.25f};
        const Four seen = Seen(*card, s);
        CHECK(Near(seen, 0.625f, 0.375f, 0.4f));
        CHECK(Near(seen[3], 0.4f));
    }
}

TEST_CASE("the sun gives hair two bands, at a facing that is smoother than its bumps")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float softer[][2] = {{0, 0}, {15, 5}, {30, 10}, {45, 15}, {60, 19}};
    for (const auto& [bump, want] : softer)
        CHECK(Near(Soft(bump), want, 0.5f));
    for (const float leans : {-45.0f, -15.0f, 0.0f, 15.0f, 30.0f, 60.0f})
        for (const bool right : {true, false})
            for (const bool middle : {false, true})
            {
                // The sun stands at 60 degrees to the right or up, and the eye right across, so what is in the middle
                // lies at 0; or the picture is read by the other number.
                const card::Picture bands = Bands(middle ? 0.0f : 1.0f, middle ? 1.0f : 0.0f);
                Square s = Hair(0, bands);
                s.colour = {0, 0, 0, 1};
                s.Sun(right ? Right(60) : Up(60), {1, 1, 0.5f});
                s.Look(right ? Right(0) : Up(0));
                const Three way = right ? Right(leans) : Up(leans);
                for (std::size_t k = 0; k < 3; ++k)
                    s.bump[k] = way[k] / 2 + 0.5f;
                Set(s.thing.ownLight, {0, 0.5f, 1});
                // The middle between eye and sun lies at 30 degrees.
                const float at = middle ? 30.0f : 60.0f, soft = Soft(leans);
                const float first = 0.7f * Cosine(at - soft);
                const Three straight = {right ? std::sin(soft * DEGREE) : 0, right ? 0 : std::sin(soft * DEGREE),
                                        Cosine(soft)};
                const float length = std::sqrt(1 - 0.1f * straight[0] + 0.0025f);
                const float second = ((straight[0] - 0.05f) * (right ? std::sin(at * DEGREE) : 0) +
                                      straight[1] * (right ? 0 : std::sin(at * DEGREE)) + straight[2] * Cosine(at)) /
                                     length;
                CHECK(
                    Near(Seen(*card, s), 0.5f * first, 0.5f * (first + second), 0.25f * (first + 2 * second), 0.008f));
            }
}

TEST_CASE("a lamp gives hair one band, where it looks as much to the lamp as to the middle")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Picture loud = Bands(5, 5); // It must not count.
    const float table[][2] = {{0, 0.70f},     {0.01f, 0.52f}, {0.02f, 0.38f}, {0.05f, 0.15f},
                              {0.10f, 0.03f}, {0.15f, 0.01f}, {0.20f, 0}};
    for (const int room : {1, 2, 4, 8})
        for (const auto& [apart, want] : table)
        {
            Square s = Hair(room, loud);
            s.colour = {0, 0, 0, 1};
            Set(s.thing.ownLight, {0, 1, 0}); // Nor must the hair colour.
            s.Look(Right(2 * std::acos(1 - apart) / DEGREE));
            Three sum{};
            for (int i = 0; i < room; ++i)
            {
                Three strength{};
                strength[static_cast<std::size_t>(i % 3)] = 0.5f;
                s.Shine({0, 0, 5e4f}, 1e5f, strength); // Three quarters are left at half of its reach.
                sum[static_cast<std::size_t>(i % 3)] += 0.5f * 0.75f * want;
            }
            CHECK(Near(Seen(*card, s), sum[0], sum[1], sum[2], 0.008f));
        }
}

TEST_CASE("bands go by the surface without bumps, the alpha of the bumps and the green of the corner")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Picture bands = Bands(0, 0.5f);
    const auto look = [&](float sun, float green, float strong, float left)
    {
        Square s = Hair(1, bands);
        s.colour = {0, 0, 0, 1};
        s.numbers.has = CORNER_COLOURS;
        for (Row& r : s.rows)
            r.colour = {1, green, 1};
        s.bump[3] = strong;
        s.thing.shineLeft = left;
        s.Sun(Right(sun), {1, 0, 0});
        s.Look(Right(sun)); // So the middle is where the sun is.
        const Three way = Right(sun);
        s.Shine({way[0] * 5e4f, 0, way[2] * 5e4f}, 1e5f, {0, 1, 0});
        return Seen(*card, s);
    };
    const Four all = look(40, 1, 1, 1);
    CHECK(Near(all[1], 0.7f * 0.75f * Cosine(40)));
    CHECK(Near(all[0], 0.5f * Cosine(40) * (0.7f * Cosine(40) + Cosine(42.86f))));
    CHECK(Near(look(40, 0.5f, 1, 1), all[0] / 2, all[1] / 2, 0));
    CHECK(Near(look(40, 1, 0.25f, 1), all[0] / 4, all[1] / 4, 0));
    CHECK(Near(look(40, 1, 1, 0.5f), all[0] / 2, all[1] / 2, 0));
    CHECK(Near(look(40, 0, 1, 1), 0, 0, 0));
    CHECK(Near(look(95, 1, 1, 1), 0, 0, 0));
}

TEST_CASE("hair has holes by its own alpha, takes the fog, and more lamps can be added")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Picture bands = Bands(0, 0);
    for (const float alpha : {0.4f, 0.6f})
    {
        Square s = Hair(0, bands, "_fine_hair_holes");
        Set(s.light.sky, {1, 1, 1});
        s.numbers.cutOff = CutOffFor(127);
        s.colour = {0.5f, 0.5f, 0.5f, alpha};
        s.layer = {0.5f, 0.5f, 0.5f, 1 - alpha};
        CHECK(Near(Seen(*card, s)[0], alpha > 0.5f ? 0.5f : -1.0f));
    }
    Square s = Hair(2, bands);
    s.numbers.has = FOG;
    SetFog(s.light, 0, 4 * std::sqrt(3.0f)); // A quarter of it at every corner, and so everywhere.
    Set(s.light.fog, {0, 0, 1});
    s.colour = {0.5f, 0.5f, 0.5f, 1};
    s.Shine({0, 0, 5e5f}, 1e6f, {0.8f, 0, 0});
    const float lamp = 0.8f * 0.75f * (0.5f + 0.7f) * 0.75f;
    CHECK(Near(Seen(*card, s), lamp, 0, 0.25f, 0.01f));
    s.Room(2, "_fine_hair_added");
    CHECK(Near(Seen(*card, s), lamp, 0, 0, 0.01f));
}
