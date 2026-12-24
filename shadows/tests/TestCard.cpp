// The shaders on a graphics card, with made-up things. Without a card everything passes, unless SEPTIM_CARD is set.
#include "Check.h"
#include "Drawing.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>

using namespace drawing;

namespace
{
card::Card* Here()
{
    static std::string error;
    static const std::unique_ptr<card::Card> found = card::Card::Find(SHADOWS_COMPILED, error);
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

struct Corner
{
    float place[3];
    float picture[2];
    float weights[3];
    std::uint8_t bones[4];
};

card::Mesh MeshOf(const std::vector<Corner>& corners, const std::vector<std::uint16_t>& triangles)
{
    card::Mesh m;
    m.rowBytes = sizeof(Corner);
    m.values = {{PLACE, 3, offsetof(Corner, place)},
                {PICTURE_PLACE, 2, offsetof(Corner, picture)},
                {WEIGHTS, 3, offsetof(Corner, weights)},
                {BONE_NUMBERS, card::WHOLE_BYTES, offsetof(Corner, bones)}};
    m.rows.resize(corners.size() * sizeof(Corner));
    std::memcpy(m.rows.data(), corners.data(), m.rows.size());
    m.triangles = triangles;
    return m;
}

// "To screen" for places in pixels of a map: across, down, and depth as it is.
Numbers Pixels(float width, float height)
{
    Numbers n{};
    const float rows[4][4] = {{2 / width, 0, 0, -1}, {0, -2 / height, 0, 1}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    std::memcpy(n.toScreen, rows, sizeof(rows));
    return n;
}

// A flat piece from x0, y0 to x1, y1 that gets further away to the right. The picture lies once over it.
card::Mesh Flat(float x0, float y0, float x1, float y1, float z0 = 0.5f, float z1 = 0.5f)
{
    return MeshOf({{{x0, y0, z0}, {0, 0}, {1, 0, 0}, {0, 0, 0, 0}},
                   {{x1, y0, z1}, {1, 0}, {1, 0, 0}, {0, 0, 0, 0}},
                   {{x0, y1, z0}, {0, 1}, {1, 0, 0}, {0, 0, 0, 0}},
                   {{x1, y1, z1}, {1, 1}, {1, 0, 0}, {0, 0, 0, 0}}},
                  {0, 1, 2, 2, 1, 3});
}

// A picture of which only the alpha counts.
card::Picture Alpha(std::uint32_t width, std::uint32_t height, const std::vector<std::uint8_t>& alphas)
{
    card::Picture p;
    p.width = width;
    p.height = height;
    for (const std::uint8_t a : alphas)
        for (const std::uint8_t part : {std::uint8_t{0}, std::uint8_t{0}, std::uint8_t{0}, a})
            p.bytes.push_back(part);
    return p;
}

// The same alpha everywhere. As a float, so that it can also lie between two whole steps.
card::Picture Everywhere(float alpha)
{
    const float four[4] = {0, 0, 0, alpha};
    card::Picture p;
    p.kind = card::Kind::Floats;
    p.width = p.height = 1;
    p.bytes.resize(sizeof(four));
    std::memcpy(p.bytes.data(), four, sizeof(four));
    return p;
}

// The depth alone.
bool Depth(card::Card& card, std::uint32_t width, std::uint32_t height, const card::Rectangle& to,
           const std::vector<card::Draw>& draws, std::vector<float>& depth)
{
    std::string error;
    const bool good = card.Render(width, height, to, draws, nullptr, depth, error);
    if (!good)
        std::printf("%s\n", error.c_str());
    return good;
}

std::size_t Drawn(const std::vector<float>& depth)
{
    std::size_t n = 0;
    for (const float z : depth)
        n += z < 1;
    return n;
}

const std::vector<float> REST = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
} // namespace

TEST_CASE("a pixel holds the depth at exactly its column and row")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Mesh mesh = Flat(1.75f, 3.75f, 5.25f, 9.25f, 0.175f, 0.525f); // Depth is a tenth of x.
    std::vector<float> depth;
    REQUIRE(Depth(*card, 16, 12, {0, 0, 16, 12}, {DrawOf(Shape::Solid, mesh, Pixels(16, 12))}, depth));
    for (int y = 0; y < 12; ++y)
        for (int x = 0; x < 16; ++x)
        {
            const bool in = x >= 2 && x <= 5 && y >= 4 && y <= 9;
            const float z = depth[static_cast<std::size_t>(y * 16 + x)];
            CHECK(in ? std::fabs(z - static_cast<float>(x) / 10) < 1e-6f : z == 1);
        }
}

TEST_CASE("a rectangle of a larger picture is filled, and nothing beside it")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Mesh mesh = Flat(-50, -50, 90, 90);
    std::vector<float> depth;
    REQUIRE(Depth(*card, 64, 40, {13, 7, 20, 9}, {DrawOf(Shape::Solid, mesh, Pixels(20, 9))}, depth));
    for (int y = 0; y < 40; ++y)
        for (int x = 0; x < 64; ++x)
            CHECK_EQ(depth[static_cast<std::size_t>(y * 64 + x)], x >= 13 && x < 33 && y >= 7 && y < 16 ? 0.5f : 1.0f);
}

TEST_CASE("the nearest wins, and a triangle has two sides")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Mesh near = Flat(1, 1, 7, 7, 0.25f, 0.25f), far = Flat(0, 0, 8, 8, 0.75f, 0.75f);
    card::Mesh turned = near;
    turned.triangles = {0, 2, 1, 2, 3, 1};
    card::Draw a = DrawOf(Shape::Solid, near, Pixels(8, 8));
    const card::Draw b = DrawOf(Shape::Solid, far, Pixels(8, 8));
    std::vector<float> first, second, third;
    REQUIRE(Depth(*card, 8, 8, {0, 0, 8, 8}, {a, b}, first));
    REQUIRE(Depth(*card, 8, 8, {0, 0, 8, 8}, {b, a}, second));
    a.mesh = &turned;
    REQUIRE(Depth(*card, 8, 8, {0, 0, 8, 8}, {b, a}, third));
    CHECK_EQ(first[3 * 8 + 3], 0.25f);
    CHECK_EQ(first[0], 0.75f);
    CHECK(first == second);
    CHECK(first == third);
}

TEST_CASE("holes are where the alpha says, and the picture repeats")
{
    card::Card* card = Here();
    if (!card)
        return;
    card::Mesh mesh = Flat(0, 0, 32, 8);
    // Four times across: solid, hole, solid, hole...
    Corner corners[4];
    std::memcpy(corners, mesh.rows.data(), sizeof(corners));
    corners[0].picture[0] = corners[2].picture[0] = -1;
    corners[1].picture[0] = corners[3].picture[0] = 3;
    std::memcpy(mesh.rows.data(), corners, sizeof(corners));
    const card::Picture picture = Alpha(8, 1, {255, 255, 255, 255, 0, 0, 0, 0});
    Numbers numbers = Pixels(32, 8);
    numbers.cutOff = CutOffFor(Test::Above, 100).number;
    std::vector<float> depth;
    REQUIRE(Depth(*card, 32, 8, {0, 0, 32, 8}, {DrawOf(Shape::Holes, mesh, numbers, &picture)}, depth));
    for (std::size_t x = 0; x < 32; ++x)
        if (x % 4 != 0) // There the smooth edge lies.
            CHECK_EQ(depth[3 * 32 + x] < 1, x % 8 < 4);
}

TEST_CASE("an alpha beside the border is judged right, with every test")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Mesh mesh = Flat(-1, -1, 5, 5);
    for (const int cut : {0, 1, 84, 128, 200, 254, 255})
        for (const float beside : {-1.0f, -0.6f, -0.4f, 0.0f, 0.4f, 0.6f, 1.0f})
        {
            const float alpha = static_cast<float>(cut) + beside;
            if (alpha < 0 || alpha > 255)
                continue;
            const int whole = static_cast<int>(alpha + 0.5f);
            const card::Picture picture = Everywhere(alpha / 255);
            for (const Test test :
                 {Test::Above, Test::AtOrAbove, Test::Same, Test::NotSame, Test::Below, Test::AtOrBelow})
            {
                const CutOff off = CutOffFor(test, static_cast<std::uint8_t>(cut));
                if (off.kept == Kept::Nothing || off.kept == Kept::Everything)
                    continue; // Nothing is drawn with holes then.
                Numbers numbers = Pixels(4, 4);
                numbers.cutOff = off.number;
                std::vector<float> depth;
                REQUIRE(
                    Depth(*card, 4, 4, {0, 0, 4, 4}, {DrawOf(Shape::Holes, mesh, numbers, &picture, off.kept)}, depth));
                const bool stays = test == Test::Above       ? whole > cut
                                   : test == Test::AtOrAbove ? whole >= cut
                                   : test == Test::Same      ? whole == cut
                                   : test == Test::NotSame   ? whole != cut
                                   : test == Test::Below     ? whole < cut
                                                             : whole <= cut;
                CHECK_EQ(Drawn(depth), stays ? std::size_t{16} : std::size_t{0});
            }
        }
}

TEST_CASE("corners land where a slow calculation puts them, in every shape")
{
    card::Card* card = Here();
    if (!card)
        return;
    std::mt19937 random(7);
    const auto some = [&](float most) { return (static_cast<float>(random() % 20001) / 10000 - 1) * most; };
    for (int round = 0; round < 8; ++round)
    {
        std::vector<Corner> corners(200);
        for (Corner& c : corners)
        {
            for (float& p : c.place)
                p = some(300);
            // Three weights whose sum may be a hair above 1.
            const float a = std::fabs(some(1)), b = (1 - a) * std::fabs(some(1));
            c.weights[0] = a;
            c.weights[1] = b;
            c.weights[2] = random() % 2 ? 1 - a - b + 1e-7f : (1 - a - b) / 2;
            for (std::uint8_t& bone : c.bones)
                bone = static_cast<std::uint8_t>(random() % MOST_BONES);
        }
        const card::Mesh mesh = MeshOf(corners, {0, 1, 2});
        Numbers numbers{};
        for (int r = 0; r < 4; ++r)
            for (int k = 0; k < 4; ++k)
                numbers.toScreen[r][k] = round % 2 && r == 3 ? (k == 3 ? 1.0f : 0.0f) : some(k == 3 ? 100.0f : 1.0f);
        std::vector<float> bones(MOST_BONES * 12);
        for (std::size_t i = 0; i < bones.size(); ++i)
            bones[i] = some(i % 4 == 3 ? 500.0f : 1.0f);
        std::vector<float> all(100 * 12, 1e9f);
        BoneRows rows(all.data(), all.size() * 4);
        for (int i = 0; i <= round % 3; ++i)
            numbers.firstBoneRow = rows.Put(bones.data(), MOST_BONES);

        std::vector<std::array<float, 4>> got[4];
        std::string error;
        for (int shape = 0; shape < 4; ++shape)
        {
            card::Draw draw = DrawOf(static_cast<Shape>(shape), mesh, numbers);
            draw.rows = all;
            REQUIRE(Corners(*card, draw, got[shape], error));
            double worst = 0;
            for (std::size_t i = 0; i < corners.size(); ++i)
            {
                double p[4] = {corners[i].place[0], corners[i].place[1], corners[i].place[2], 1};
                if (shape >= 2)
                {
                    const float* w = corners[i].weights;
                    const double pull[4] = {w[0], w[1], w[2], 1.0 - w[0] - w[1] - w[2]};
                    double q[3] = {};
                    for (int b = 0; b < 4; ++b)
                        for (int r = 0; r < 3; ++r)
                            for (int k = 0; k < 4; ++k)
                                q[r] += pull[b] *
                                        bones[static_cast<std::size_t>(corners[i].bones[b] * 12 + r * 4 + k)] * p[k];
                    std::copy(q, q + 3, p);
                }
                for (int r = 0; r < 4; ++r)
                {
                    double want = 0, size = 1;
                    for (int k = 0; k < 4; ++k)
                    {
                        want += numbers.toScreen[r][k] * p[k];
                        size += std::fabs(numbers.toScreen[r][k] * p[k]);
                    }
                    worst = std::max(worst, std::fabs(got[shape][i][static_cast<std::size_t>(r)] - want) / size);
                }
            }
            CHECK(worst < 2e-6);
        }
        // The same corner in another shape: the same to the last bit, or light shines through.
        CHECK(std::memcmp(got[0].data(), got[1].data(), got[0].size() * 16) == 0);
        CHECK(std::memcmp(got[2].data(), got[3].data(), got[2].size() * 16) == 0);
    }
}

TEST_CASE("a body moves with its bones, and can have holes")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Mesh mesh = Flat(1.6f, 1.6f, 5.4f, 5.4f);
    const card::Picture half = Alpha(2, 1, {255, 0});
    std::vector<float> bones = REST;
    bones.insert(bones.end(), REST.begin(), REST.end());
    bones[12 + 3] = 8; // The second body: to the right.
    Numbers numbers = Pixels(16, 8);
    numbers.cutOff = CutOffFor(Test::Above, 128).number;
    std::vector<float> rest, moved, holes;
    const auto draw = [&](Shape shape, std::uint32_t firstBoneRow, std::vector<float>& depth)
    {
        numbers.firstBoneRow = firstBoneRow;
        card::Draw d = DrawOf(shape, mesh, numbers, &half);
        d.rows = bones;
        return Depth(*card, 16, 8, {0, 0, 16, 8}, {d}, depth);
    };
    REQUIRE(draw(Shape::Body, 0, rest));
    REQUIRE(draw(Shape::Body, 3, moved));
    REQUIRE(draw(Shape::BodyHoles, 3, holes));
    CHECK_EQ(Drawn(rest), std::size_t{16});
    CHECK_EQ(Drawn(moved), std::size_t{16});
    for (std::size_t y = 0; y < 8; ++y)
        for (std::size_t x = 0; x < 8; ++x)
        {
            CHECK_EQ(rest[y * 16 + x] < 1, moved[y * 16 + x + 8] < 1);
            CHECK_EQ(holes[y * 16 + x + 8] < 1, moved[y * 16 + x + 8] < 1 && x < 4);
        }
}
