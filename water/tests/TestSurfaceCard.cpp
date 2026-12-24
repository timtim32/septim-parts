// The shaders of water on a graphics card, with made-up water. Without a card everything passes, unless SEPTIM_CARD is
// set. The numbers that are expected stand in the tables of water/BEHAVIOUR.md.
#include "Card.h"
#include "Check.h"
#include "septim/water/Surface.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace septim::water;

namespace
{
card::Card* Here()
{
    static std::string error;
    static const std::unique_ptr<card::Card> found = card::Card::Find(WATER_COMPILED, error);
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

void Set(float (&to)[3], const Three& from) { std::memcpy(to, from.data(), sizeof(to)); }

card::Picture Of(const std::vector<float>& dots, std::uint32_t width, bool repeats)
{
    card::Picture p;
    p.kind = card::Kind::Floats;
    p.smooth = true;
    p.repeats = repeats;
    p.width = width;
    p.height = static_cast<std::uint32_t>(dots.size()) / 4 / width;
    p.bytes.resize(dots.size() * 4);
    std::memcpy(p.bytes.data(), dots.data(), p.bytes.size());
    return p;
}

// A wave picture that leans everywhere the same: so many degrees to +x and to +y.
card::Picture Leans(float x, float y = 0)
{
    const float a = std::tan(x * DEGREE), b = std::tan(y * DEGREE), size = 1 / std::sqrt(1 + a * a + b * b);
    return Of({a * size / 2 + 0.5f, b * size / 2 + 0.5f, size / 2 + 0.5f, 1}, 1, true);
}

// One spot of water that is looked at from `down` degrees above it (below it when less than 0), over +x, from so far
// away. All of the picture shows that same spot.
struct Spot
{
    std::string pixel = "near.frag";
    Numbers numbers{};
    Surface surface{};
    card::Picture mirror = Of({0, 0, 0, 1}, 1, false), waves = Leans(0), own = Of({0, 0, 0, 1}, 1, true),
                  depth = Of({1, 0, 0, 1}, 1, false), rings = Leans(0);
    Three place{}; // In the sheet.

    Spot(float down, float far)
    {
        numbers.fromEye[0] = -far * std::cos(down * DEGREE);
        numbers.fromEye[2] = -far * std::sin(down * DEGREE);
        numbers.toScreen[2][3] = 0.5f;
        numbers.toScreen[3][3] = 1;
        surface.sunWay[2] = 1;
        SetFog(surface, 1e6f, 2e6f);
    }
    // The sun so that its spot lies `off` degrees beside where the eye looks for it on flat water.
    void Sun(float down, float off, float power)
    {
        Set(surface.sunWay, {-std::cos((down + off) * DEGREE), 0, std::sin((down + off) * DEGREE)});
        Set(surface.sun, {1, 1, 1});
        surface.sunPower = power;
    }
};

// The colour and alpha that come out; all -1 where nothing is drawn.
Four Seen(card::Card& card, const Spot& spot)
{
    // A square around the screen, that all has the same place in the sheet.
    struct Row
    {
        float place[3];
    };
    Row rows[4];
    Numbers numbers = spot.numbers;
    // It is put on the screen by its height, which the shader is told to take off again.
    for (int i = 0; i < 4; ++i)
        rows[i] = {{spot.place[0] + (i & 1 ? 1e-3f : -1e-3f), spot.place[1] + (i & 2 ? 1e-3f : -1e-3f), spot.place[2]}};
    for (int k = 0; k < 2; ++k)
    {
        const std::size_t axis = static_cast<std::size_t>(k);
        numbers.toScreen[axis][axis] = 1e3f;
        numbers.toScreen[axis][3] = -1e3f * spot.place[axis];
        numbers.fromEye[axis] -= spot.place[axis];
    }
    card::Mesh mesh;
    mesh.rowBytes = sizeof(Row);
    mesh.rows.resize(sizeof(rows));
    std::memcpy(mesh.rows.data(), rows, sizeof(rows));
    mesh.values = {{PLACE, 3, 0}};
    mesh.triangles = {0, 1, 2, 3};
    mesh.strip = true;
    card::Draw draw;
    draw.rows.assign(100, 1e9f);
    Rows to(draw.rows.data(), draw.rows.size() * 4);
    to.Put(septim::common::Light{});
    numbers.surface = to.Put(spot.surface);
    draw.numbers.resize(sizeof(numbers));
    std::memcpy(draw.numbers.data(), &numbers, sizeof(numbers));
    draw.vertex = "surface.vert";
    draw.pixel = spot.pixel;
    draw.mesh = &mesh;
    draw.pictures = {&spot.mirror, &spot.waves, &spot.own, &spot.depth, &spot.rings};
    std::vector<float> seen, depth, alpha;
    std::string error;
    if (!card.Render(SIDE, SIDE, {0, 0, SIDE, SIDE}, {draw}, &seen, depth, error, &alpha))
    {
        std::printf("%s\n", error.c_str());
        CHECK(false);
        return {-2, -2, -2, -2};
    }
    const std::size_t at = SIDE / 2 * SIDE + SIDE / 2;
    if (depth[at] >= 1)
        return {-1, -1, -1, -1};
    return {seen[3 * at], seen[3 * at + 1], seen[3 * at + 2], alpha[at]};
}

bool Near(float a, float b, float room = 0.006f)
{
    const bool good = std::fabs(a - b) <= room;
    if (!good)
        std::printf("  got %g, not %g\n", static_cast<double>(a), static_cast<double>(b));
    return good;
}
bool Near(const Four& a, float r, float g, float b, float room = 0.006f)
{
    return Near(a[0], r, room) && Near(a[1], g, room) && Near(a[2], b, room);
}
} // namespace

TEST_CASE("looking down one sees the own colour, and along the water the mirror")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float angles[] = {90, 60, 45, 30, 20, 10, 5, 2};
    const float table[][9] = {{0.02f, 0.02f, 0.02f, 0.02f, 0.05f, 0.14f, 0.40f, 0.64f, 0.84f},
                              {0.15f, 0.15f, 0.15f, 0.15f, 0.18f, 0.25f, 0.48f, 0.69f, 0.86f},
                              {0.30f, 0.30f, 0.30f, 0.30f, 0.32f, 0.39f, 0.57f, 0.74f, 0.89f}};
    const float shallow[] = {1, 0.87f, 0.71f, 0.50f, 0.34f, 0.17f, 0.09f, 0.03f};
    for (const auto& row : table)
        for (std::size_t i = 0; i < 8; ++i)
            for (const char* pixel : {"near.frag", "far.frag"})
            {
                // The mirror is red, shallow green and deep blue: all of it adds up to 1.
                Spot s(angles[i], 500);
                s.pixel = pixel;
                s.mirror = Of({1, 0, 0, 1}, 1, false);
                Set(s.surface.shallow, {0, 1, 0});
                Set(s.surface.deep, {0, 0, 1});
                s.surface.mirrorStrength = 1;
                s.surface.straightOn = row[0];
                const Four seen = Seen(*card, s);
                CHECK(
                    Near(seen, row[i + 1], (1 - row[i + 1]) * shallow[i], (1 - row[i + 1]) * (1 - shallow[i]), 0.01f));
                CHECK(Near(seen[3], row[i + 1]));
                s.surface.leastAlpha = 0.5f;
                CHECK(Near(Seen(*card, s)[3], std::max(row[i + 1], 0.5f)));
            }
}

TEST_CASE("the tint takes what the strength of the mirror leaves, and a wave that leans to the eye counts as looking "
          "down more")
{
    card::Card* card = Here();
    if (!card)
        return;
    Spot s(2, 1);
    s.surface.straightOn = 1;
    s.surface.mirrorStrength = 0.9f;
    Set(s.surface.tint, {1, 1, 0});
    s.mirror = Of({0, 1, 1, 1}, 1, false);
    CHECK(Near(Seen(*card, s), 0.1f, 1, 0.9f));
    // The eye is at +x. Here the waves have their full height.
    const float leans[][2] = {{0, 0.09f}, {15, 0.34f}, {25, 0.50f}, {-10, 0}};
    for (const auto& [degrees, shallow] : leans)
    {
        Spot w(5, 1);
        w.surface.mirrorStrength = 0;
        w.waves = Leans(degrees);
        w.surface.straightOn = 0;
        Set(w.surface.tint, {0, 1, 0});
        Set(w.surface.shallow, {1, 0, 0});
        const float mirrors = std::pow(1 - shallow, 5.0f);
        CHECK(Near(Seen(*card, w), shallow * (1 - mirrors), mirrors, 0, 0.01f));
    }
}

TEST_CASE("waves get calm with the distance, and move the mirror by a table")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][3] = {{250, 9.4f, 21},   {500, 8.8f, 39},   {1000, 7.7f, 68},
                              {2000, 5.8f, 100}, {3000, 4.1f, 106}, {4000, 2.6f, 92},
                              {6000, 0.7f, 32},  {8192, 0, 0},      {20000, 0, 0}};
    for (const auto& [far, degrees, units] : table)
        for (const bool x : {true, false})
        {
            Spot s(1, far);
            s.pixel = "shown1_near.frag"; // Where the mirror is read.
            s.waves = x ? Leans(10) : Leans(0, 10);
            // In this test 1 unit of water is 1000 half screens; a wide mirror place is as good as any.
            const Four seen = Seen(*card, s);
            const float moved = x ? (seen[0] - 0.5f) * 2 / 1e3f : (seen[1] - 0.5f) * 2 / 1e3f;
            CHECK(Near(moved, units, 0.8f));
            Spot own(1, far);
            own.pixel = "shown2_near.frag"; // A tenth of the leaning.
            own.waves = s.waves;
            CHECK(Near(Seen(*card, own)[x ? 0 : 1], std::sin(degrees * DEGREE) / 10, 0.0002f));
        }
}

TEST_CASE("the sun is a round spot by its power, not held at 1, and gone without power")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float off[] = {0, 2, 5, 10, 15, 20, 30, 40};
    const float table[][9] = {{15, 1, 0.99f, 0.94f, 0.79f, 0.59f, 0.39f, 0.12f, 0.02f},
                              {20, 1, 0.99f, 0.93f, 0.74f, 0.50f, 0.29f, 0.06f, 0},
                              {50, 1, 0.97f, 0.83f, 0.47f, 0.18f, 0.04f, 0, 0}};
    for (const auto& row : table)
        for (std::size_t i = 0; i < 8; ++i)
            for (const char* pixel : {"near.frag", "far.frag"})
            {
                Spot s(40, 700);
                s.pixel = pixel;
                s.Sun(40, off[i], row[0]);
                Set(s.surface.sun, {2, 1, 0.5f});
                Set(s.surface.deep, {0.5f, 0.5f, 0.5f});
                Set(s.surface.shallow, {0.5f, 0.5f, 0.5f});
                CHECK(Near(Seen(*card, s), 0.5f * (1 - std::pow(1 - std::sin(40 * DEGREE), 5.0f)) + 2 * row[i + 1],
                           0.5f * (1 - std::pow(1 - std::sin(40 * DEGREE), 5.0f)) + row[i + 1],
                           0.5f * (1 - std::pow(1 - std::sin(40 * DEGREE), 5.0f)) + row[i + 1] / 2, 0.012f));
                s.surface.sunPower = 0;
                CHECK(Seen(*card, s)[0] < 0.5f);
            }
}

TEST_CASE("the shore thins the water, and pixels with nothing left are not drawn")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float depths[] = {0.25f, 0.30f, 0.35f, 0.40f, 0.45f, 0.50f, 0.55f, 0.70f, 0.85f, 1};
    const float table[][11] = {{1, 0.16f, 0.30f, 0.42f, 0.51f, 0.57f, 0.62f, 0.66f, 0.77f, 0.89f, 1},
                               {0.55f, 0.12f, 0.22f, 0.29f, 0.34f, 0.38f, 0.40f, 0.42f, 0.46f, 0.51f, 0.55f}};
    for (const char* pixel : {"shore.frag", "plain_shore.frag"})
        for (const auto& row : table)
        {
            Spot s(90, 300);
            s.pixel = pixel;
            s.surface.leastAlpha = row[0];
            for (std::size_t i = 0; i < 10; ++i)
            {
                s.depth = Of({depths[i], 0, 0, 1}, 1, false);
                CHECK(Near(Seen(*card, s)[3], row[i + 1]));
            }
            for (const float dry : {0.0f, 0.1f, 0.2f})
            {
                s.depth = Of({dry, 0, 0, 1}, 1, false);
                CHECK(Seen(*card, s)[3] == -1.0f);
            }
        }
    // In two halves: together all of it, and nothing twice.
    for (const float depth : {0.3f, 0.45f})
    {
        Spot s(90, 300);
        s.pixel = "shore.frag";
        s.surface.leastAlpha = 1;
        s.depth = Of({depth, 0, 0, 1}, 1, false);
        s.numbers.low = 0.5f;
        const bool first = Seen(*card, s)[3] > 0;
        s.numbers.low = 0;
        s.numbers.high = 0.5f;
        const bool second = Seen(*card, s)[3] > 0;
        CHECK(first == (depth > 0.4f));
        CHECK(second == (depth < 0.4f));
    }
}

TEST_CASE("rings fade to the edge of a round patch, by its size and their share")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][2] = {{0, 0.90f}, {0.1f, 0.90f}, {0.25f, 0.75f}, {0.5f, 0.50f}, {0.75f, 0.25f}, {0.99f, 0.01f}};
    for (const char* pixel : {"shown2_wades.frag", "shown2_cave_wades_own.frag"})
        for (const float size : {1.0f, 0.6f})
            for (const float share : {1.0f, 0.5f})
                for (const auto& [out, part] : table)
                {
                    Spot s(90, 1);
                    s.pixel = pixel;
                    s.rings = Leans(20);
                    s.numbers.ringSize = size;
                    s.numbers.ringShare = share;
                    s.surface.leastAlpha = 1;
                    // Not along an axis, for the patch is round.
                    s.place = {out * size * 512 * 0.6f, out * size * 512 * -0.8f, 0};
                    const float p = part * share, a = std::sin(20 * DEGREE) * p,
                                b = 1 + (std::cos(20 * DEGREE) - 1) * p;
                    CHECK(Near(Seen(*card, s)[0], a / std::sqrt(a * a + b * b) / 10, 0.0006f));
                    s.place = {size * 512 * 0.62f, size * 512 * -0.82f, 0};
                    CHECK(Seen(*card, s)[3] == -1.0f);
                }
    // Two who stand in the same place.
    Spot s(90, 1);
    s.pixel = "wades.frag";
    s.numbers.ringSize = 0;
    s.surface.leastAlpha = 1;
    CHECK(Seen(*card, s)[3] == -1.0f);
}

TEST_CASE("without a mirror something made up stands in, and from below it is always fully there")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][2] = {{0, 0.20f}, {0.5f, 0.45f}, {0.9f, 0.43f}, {1, 0.40f}};
    for (const auto& [strength, want] : table)
        for (const char* pixel : {"plain_own.frag", "plain_far.frag", "under.frag"})
        {
            Spot s(pixel[0] == 'u' ? -70.0f : 70.0f, 200);
            s.pixel = pixel;
            s.surface.mirrorStrength = strength;
            s.surface.straightOn = pixel[0] == 'u' ? 0.0f : 1.0f;
            Set(s.surface.shallow, {0.2f, 0.2f, 1});
            Set(s.surface.deep, {0.2f, 0.2f, 1});
            Set(s.surface.tint, {0.8f, 0.8f, 1});
            const Four seen = Seen(*card, s);
            CHECK(Near(seen, want, want, 1)); // Held at 1.
        }
}

TEST_CASE("from below the water gets solid in 400 units, and its colour goes by the lower side")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][2] = {{1, 0.75f}, {100, 0.81f}, {200, 0.87f}, {300, 0.94f}, {401, 1}, {3000, 1}};
    for (const auto& [far, alpha] : table)
        for (const auto& [down, shallow] : {std::array<float, 2>{-90, 1}, {-30, 0.5f}, {-10, 0.17f}})
        {
            Spot s(down, far);
            s.pixel = "under.frag";
            Set(s.surface.shallow, {1, 0, 0});
            Set(s.surface.deep, {0, 1, 0});
            const Four seen = Seen(*card, s);
            CHECK(Near(seen, shallow, 1 - shallow, 0));
            CHECK(Near(seen[3], alpha));
        }
}

TEST_CASE("the cube of a cave is added by a table, and read along the way back")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float angles[] = {90, 45, 20, 10, 5};
    const float table[][7] = {
        {0.6f, 0.2f, 0.01f, 0.01f, 0.02f, 0.06f, 0.09f}, {0.6f, 0.5f, 0.02f, 0.02f, 0.07f, 0.18f, 0.29f},
        {0.6f, 1, 0.05f, 0.05f, 0.19f, 0.49f, 0.78f},    {1, 0.5f, 0.03f, 0.03f, 0.12f, 0.31f, 0.49f},
        {1, 0.8f, 0.06f, 0.06f, 0.23f, 0.59f, 0.93f},    {1, 1, 0.08f, 0.08f, 0.32f, 0.82f, 1}};
    for (const auto& row : table)
        for (std::size_t i = 0; i < 5; ++i)
        {
            Spot s(angles[i], 100);
            s.pixel = "cave.frag";
            s.mirror = Of({1, 0.5f, 0, 1}, 1, false);
            s.mirror.cube = true;
            s.surface.mirrorStrength = row[0];
            s.surface.straightOn = 0.04f;
            Set(s.surface.tint, {row[1], row[1], row[1]});
            s.Sun(angles[i], 0, 5); // There is none in a cave.
            const Four seen = Seen(*card, s);
            CHECK(Near(seen[0], row[i + 2], 0.01f));
            CHECK(row[i + 2] == 1.0f || Near(seen[1], seen[0] / 2));
            s.pixel = "shown1_cave.frag";
            CHECK(Near(Seen(*card, s), std::cos(angles[i] * DEGREE), 0, -std::sin(angles[i] * DEGREE)));
        }
}

TEST_CASE("the own picture gets weaker with the distance, and fog comes last by the true distance")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float table[][2] = {{1, 0.5f}, {1000, 0.44f}, {4096, 0.25f}, {8192, 0}, {9000, 0}};
    for (const auto& [far, share] : table)
        for (const char* pixel : {"near_own.frag", "lava_own.frag"})
        {
            Spot s(0.5f, far);
            s.pixel = pixel;
            s.surface.ownShare = 0.5f;
            s.own = Of({0, 1, 1, 1}, 1, true);
            CHECK(Near(Seen(*card, s)[1], share));
        }
    const float fog[][3] = {{90, 100, 0}, {90, 300, 0.5f}, {30, 300, 0.5f}, {5, 400, 0.75f}, {60, 700, 1}};
    for (const auto& [down, far, part] : fog)
        for (const char* pixel : {"near_own.frag", "far.frag", "cave.frag", "shore.frag"})
        {
            Spot s(down, far);
            s.pixel = pixel;
            s.mirror.cube = std::strcmp(pixel, "cave.frag") == 0;
            s.surface.leastAlpha = 0.9f;
            s.surface.straightOn = 0.9f;
            SetFog(s.surface, 100, 500);
            Set(s.surface.fog, {0.2f, 1, 2});
            const Four seen = Seen(*card, s);
            CHECK(Near(seen, 0.2f * part, part, 2 * part));
            CHECK(seen[3] >= 0.89f); // The fog changes the colour alone.
        }
}

TEST_CASE("lava goes by its leaning alone, and its red is stronger near the eye")
{
    card::Card* card = Here();
    if (!card)
        return;
    const float leans[][2] = {{-10, 0}, {0, 0}, {5, 0.17f}, {10, 0.35f}, {15, 0.52f}, {20, 0.68f}, {31, 1}};
    for (const auto& [degrees, part] : leans)
        for (const float down : {90.0f, 20.0f})
        {
            Spot s(down, 1);
            s.pixel = "lava.frag";
            s.waves = Leans(0, degrees);
            Set(s.surface.shallow, {0, 1, 0});
            Set(s.surface.deep, {0, 0, 1});
            CHECK(Near(Seen(*card, s), 0, part, 1 - part));
        }
    const float red[][2] = {{1, 1.2f}, {2000, 1.15f}, {4000, 1.10f}, {8192, 1}, {20000, 1}};
    for (const auto& [far, times] : red)
        for (const float fog : {0.0f, 1.0f})
        {
            Spot s(0.1f, far);
            s.pixel = "lava.frag";
            SetFog(s.surface, fog > 0 ? -2.0f : 1e6f, fog > 0 ? -1.0f : 2e6f);
            Set(s.surface.fog, {0.5f, 0.25f, 0});
            Set(s.surface.deep, {1, 0.5f, 0});
            CHECK(Near(Seen(*card, s), (fog > 0 ? 0.5f : 1) * times, fog > 0 ? 0.25f : 0.5f, 0));
        }
}

TEST_CASE("a program can put its own into every opening")
{
    card::Card* card = Here();
    if (!card)
        return;
    // Its waves are flat, its sun is as bright as the water mirrors and halved by a shadow, and its mirror is green.
    Spot s(30, 1000);
    s.pixel = "shown4_shore.frag";
    s.waves = Leans(40);
    s.depth = Of({0.5f, 0, 0, 1}, 1, false);
    s.surface.mirrorStrength = 1;
    s.surface.straightOn = 0.4f;
    s.surface.sunPower = 1;
    const float mirrors = 0.4f + 0.6f * std::pow(0.5f, 5.0f);
    const Four seen = Seen(*card, s);
    CHECK(Near(seen, mirrors / 2, 1.5f * mirrors, mirrors / 2));
    CHECK(Near(seen[3], mirrors / 2)); // Its shore is a straight line.
    // On the other side lies foam, blue, that covers a quarter and is as much more solid.
    s.numbers.fromEye[0] = -s.numbers.fromEye[0];
    const Four foam = Seen(*card, s);
    CHECK(Near(foam, 0.75f * mirrors / 2, 0.75f * 1.5f * mirrors, 0.75f * mirrors / 2 + 1));
    CHECK(Near(foam[3], 0.25f + 0.75f * mirrors / 2));
    // What it writes down at the end.
    s.pixel = "shown3_near.frag";
    s.waves = Leans(0);
    CHECK(Near(Seen(*card, s), mirrors, 1000, mirrors, 0.02f));
    // Lava of its own, without the red.
    s.pixel = "shown4_lava.frag";
    CHECK(Near(Seen(*card, s), 0.5f, 0.5f, 0.5f));
    s.pixel = "shown4_cave.frag";
    s.mirror.cube = true;
    Set(s.surface.tint, {1, 1, 1});
    s.numbers.fromEye[0] = -std::fabs(s.numbers.fromEye[0]);
    CHECK(Near(Seen(*card, s), 0, 2 * mirrors, 0));
}
