// The shaders on a graphics card, with made-up trees. Without a card everything passes, unless SEPTIM_CARD is set.
#include "CardTest.h"
#include "septim/foliage/Foliage.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <random>
#include <string>

using namespace septim::foliage;
using namespace made;

namespace
{
struct LeafRow
{
    Three place, facing;
    float picture[2];
    float share, group, corner, size;
};

card::Mesh MeshOf(const std::vector<LeafRow>& corners)
{
    card::Mesh m = made::MeshOf(corners, {{PLACE, 3, offsetof(LeafRow, place)},
                                          {PICTURE_PLACE, 2, offsetof(LeafRow, picture)},
                                          {TREE_VALUES, 4, offsetof(LeafRow, share)},
                                          {FACING, 3, offsetof(LeafRow, facing)}});
    for (std::size_t i = 0; i + 3 < corners.size(); i += 4)
        for (const std::size_t k : {0, 1, 2, 0, 2, 3})
            m.triangles.push_back(static_cast<std::uint16_t>(i + k));
    return m;
}

struct BarkRow
{
    Three place, facing, right, up;
    float picture[2];
    float share, group, shade, unused;
};

// A flat piece of bark in the plane of x and z, from 0 to `side` both ways, that is seen from the front. By itself it
// faces up.
card::Mesh Bark(float side, float x = 0, float share = 0)
{
    std::vector<BarkRow> rows;
    for (const auto& [u, v] : {std::array<float, 2>{0, 0}, {1, 0}, {0, 1}, {1, 1}})
        rows.push_back({{x + u * side, 50, v * side}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}, {u, v}, share, 4, 0.5f, 0});
    card::Mesh m = made::MeshOf(rows, {{PLACE, 3, offsetof(BarkRow, place)},
                                       {PICTURE_PLACE, 2, offsetof(BarkRow, picture)},
                                       {TREE_VALUES, 4, offsetof(BarkRow, share)},
                                       {FACING, 3, offsetof(BarkRow, facing)},
                                       {BARK_RIGHT, 3, offsetof(BarkRow, right)},
                                       {BARK_UP, 3, offsetof(BarkRow, up)}});
    m.triangles = {0, 1, 2, 3};
    m.strip = true;
    return m;
}

// One card, from its middle 10 to each side with the corners of List.
void AddCard(std::vector<LeafRow>& to, Three place, float share = 0, float group = 0, float size = 1, float first = 0)
{
    const float picture[4][2] = {{1, 0}, {0, 0}, {0, 1}, {1, 1}};
    for (int i = 0; i < 4; ++i)
        to.push_back({place,
                      {1, 0, 0},
                      {picture[i][0], picture[i][1]},
                      share,
                      group,
                      first + static_cast<float>(i) + 0.75f,
                      size});
}

// Corner n is made up, but for the first four: a square.
Corners List()
{
    Corners c{};
    const float square[4][2] = {{10, 10}, {-10, 10}, {-10, -10}, {10, -10}};
    for (int i = 0; i < 48; ++i)
        for (int k = 0; k < 2; ++k)
            c.at[i][k] = i < 4 ? square[i][k] : static_cast<float>((k ? -7 : 5) * i % 23);
    return c;
}

// Everything that a tree needs, in a buffer whose first rows are something else.
struct Tree
{
    Numbers numbers{};
    Wind wind = NoWind();
    Card card{{1, 0, 0}, 0, {0, 0, 1}, 0};
    Corners corners = List();
    Light light{};
    TreeLight tree{};
    TurnedCrowns crowns{};

    // To screen as pixels: x across, z up from the lower edge, y the depth from 0 to 100.
    Tree(float width, float height)
    {
        const float rows[4][4] = {{2 / width, 0, 0, -1}, {0, 0, 2 / height, -1}, {0, 0.01f, 0, 0}, {0, 0, 0, 1}};
        std::memcpy(numbers.toScreen, rows, sizeof(rows));
    }
    card::Draw Draw(const card::Mesh& mesh, const char* vertex, const char* pixel)
    {
        card::Draw d;
        d.rows.assign(1000, 1e9f);
        Rows rows(d.rows.data(), d.rows.size() * 4);
        rows.Put(card);
        numbers.corners = rows.Put(corners);
        numbers.wind = rows.Put(wind);
        numbers.card = rows.Put(card);
        numbers.light = rows.Put(light);
        numbers.tree = rows.Put(tree, &crowns);
        d.numbers = BytesOf(numbers);
        d.vertex = vertex;
        d.pixel = pixel;
        d.mesh = &mesh;
        return d;
    }
};

constexpr std::uint32_t SHADOW_FLOATS = 6, LEAF_FLOATS = 15, TRUNK_FLOATS = 20, TRUNK_SHADOW_FLOATS = 5;

// Where the shadow half puts each corner, in the tree's own space.
bool Spots(card::Card& card, Tree tree, const card::Mesh& mesh, std::vector<Three>& spots)
{
    const float same[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    std::memcpy(tree.numbers.toScreen, same, sizeof(same));
    std::vector<float> seen;
    std::string error;
    if (!card.Corners(tree.Draw(mesh, "seen_leaves_shadow.vert", ""), SHADOW_FLOATS, seen, error))
        return false;
    spots.clear();
    for (std::size_t i = 0; i < seen.size(); i += SHADOW_FLOATS)
        spots.push_back({seen[i], seen[i + 1], seen[i + 2]});
    return true;
}

card::Picture Plain(std::uint8_t red, std::uint8_t green, std::uint8_t blue)
{
    card::Picture p;
    p.width = p.height = 1;
    p.bytes = {red, green, blue, 255};
    return p;
}

// Draws into 32 x 32 pixels.
bool Colours(card::Card& card, const card::Draw& draw, std::vector<Three>& pixels)
{
    std::vector<float> colour, depth;
    std::string error;
    if (!card.Render(32, 32, {0, 0, 32, 32}, {draw}, &colour, depth, error))
        return false;
    pixels.resize(32 * 32);
    for (std::size_t i = 0; i < pixels.size(); ++i)
        pixels[i] = {colour[3 * i], colour[3 * i + 1], colour[3 * i + 2]};
    return true;
}

constexpr std::size_t MIDDLE = 16 * 32 + 16;

float Between(const Three& a, const Three& b) { return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]); }
} // namespace

TEST_CASE("at rest a corner lies where the list and the size put it")
{
    card::Card* card = Here();
    if (!card)
        return;
    std::vector<LeafRow> rows;
    for (int i = 0; i < 12; ++i)
        AddCard(rows, {static_cast<float>(i * 9 - 50), 7, static_cast<float>(i * 5)}, 0.5f,
                static_cast<float>(i % 4 * 4), 1 + 0.1f * static_cast<float>(i), static_cast<float>(i * 4));
    Tree tree(1, 1);
    tree.card = {{0.6f, 0.8f, 0}, 0, {0, 0.28f, 0.96f}, 0};
    std::vector<Three> spots;
    REQUIRE(Spots(*card, tree, MeshOf(rows), spots));
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        const float* corner = tree.corners.at[i];
        Three want = rows[i].place;
        for (std::size_t k = 0; k < 3; ++k)
            want[k] += rows[i].size * (corner[0] * tree.card.right[k] + corner[1] * tree.card.up[k]);
        CHECK(Between(spots[i], want) < 1e-4f);
    }
}

TEST_CASE("the wind of a group moves a card as far as its share says")
{
    card::Card* card = Here();
    if (!card)
        return;
    std::vector<LeafRow> rows;
    for (int i = 0; i < 4; ++i)
        for (const float share : {0.0f, 0.25f, 1.0f})
            AddCard(rows, {30, -20, 100}, share, static_cast<float>(i * 4));
    Tree tree(1, 1);
    for (int g = 0; g < 4; ++g)
        for (int k = 0; k < 3; ++k)
            tree.wind.group[g][k][3] = static_cast<float>(10 * g + k + 1);
    std::vector<Three> spots;
    REQUIRE(Spots(*card, tree, MeshOf(rows), spots));
    for (std::size_t i = 0; i < rows.size(); ++i)
    {
        Three want = rows[i].place;
        want[0] += tree.corners.at[i % 4][0];
        want[2] += tree.corners.at[i % 4][1];
        for (std::size_t k = 0; k < 3; ++k)
            want[k] += rows[i].share * (rows[i].group / 4 * 10 + static_cast<float>(k) + 1);
        CHECK(Between(spots[i], want) < 1e-4f);
    }
}

TEST_CASE("our own wind moves a whole card, and more so further from the trunk")
{
    card::Card* card = Here();
    if (!card)
        return;
    std::vector<LeafRow> rows;
    AddCard(rows, {0, 0, 200}, 0.3f);
    AddCard(rows, {100, 0, 200}, 0.3f);
    AddCard(rows, {400, 0, 200}, 0.3f);
    AddCard(rows, {400, 0, 200}, 0);
    Tree tree(1, 1);
    std::vector<Three> still, spots;
    REQUIRE(Spots(*card, tree, MeshOf(rows), still));
    tree.wind.way[1] = 1;
    tree.wind.bob = 1e-6f;
    tree.wind.push = 0.02f;
    REQUIRE(Spots(*card, tree, MeshOf(rows), spots));
    float moved[4];
    for (std::size_t i = 0; i < 4; ++i)
    {
        moved[i] = spots[4 * i][1] - still[4 * i][1];
        for (std::size_t k = 1; k < 4; ++k)
            CHECK(std::fabs(spots[4 * i + k][1] - still[4 * i + k][1] - moved[i]) < 1e-3f);
    }
    CHECK_EQ(moved[0], 0.0f);
    CHECK_EQ(moved[3], 0.0f);
    CHECK(std::fabs(moved[1] - 1.5f * 0.02f * 10000 / 350) < 1e-3f);
    CHECK(std::fabs(moved[2] - 1.5f * 0.02f * 160000 / 650) < 1e-3f);
}

TEST_CASE("leaves swing like a pendulum, no further than the strength, and not together")
{
    card::Card* card = Here();
    if (!card)
        return;
    std::mt19937 random(5);
    std::uniform_real_distribution<float> where(-300, 300);
    std::vector<LeafRow> rows;
    for (int i = 0; i < 100; ++i)
        AddCard(rows, {where(random), where(random), where(random)});
    const card::Mesh mesh = MeshOf(rows);
    Tree tree(1, 1);
    std::vector<Three> still, spots;
    REQUIRE(Spots(*card, tree, mesh, still));
    const float corner = std::hypot(10.0f, 10.0f);
    for (const bool rustle : {false, true})
    {
        float& phase = rustle ? tree.wind.rustlePhase : tree.wind.rockPhase;
        tree.wind.rock = rustle ? 0 : 0.1f;
        tree.wind.rustle = rustle ? 0.1f : 0;
        const float reach = (rustle ? 10 : corner) * 0.1f; // Rustling turns only what lies beside the middle.
        std::array<float, 100> most{};
        for (int step = 0; step < 16; ++step)
        {
            phase = static_cast<float>(step) / 8;
            REQUIRE(Spots(*card, tree, mesh, spots));
            int to = 0;
            for (std::size_t i = 0; i < 100; ++i)
            {
                const float far = Between(spots[4 * i], still[4 * i]);
                CHECK(far <= reach + 1e-3f);
                most[i] = std::max(most[i], far);
                to += rustle ? spots[4 * i][1] > still[4 * i][1] : spots[4 * i][0] < still[4 * i][0];
                if (rustle)
                    CHECK(std::fabs(spots[4 * i][2] - still[4 * i][2]) < 1e-3f);
                else
                    CHECK(std::fabs(spots[4 * i][1] - still[4 * i][1]) < 1e-3f);
            }
            CHECK(to > 25 && to < 75);
        }
        CHECK(*std::min_element(most.begin(), most.end()) > 0.95f * reach);
        phase = 0;
        std::vector<Three> first, again;
        REQUIRE(Spots(*card, tree, mesh, first));
        phase = 2;
        REQUIRE(Spots(*card, tree, mesh, again));
        for (std::size_t i = 0; i < first.size(); ++i)
            CHECK(Between(first[i], again[i]) < 1e-3f);
        phase = 0;
    }
}

TEST_CASE("the shadow of a leaf has the holes of its picture, also without a colour picture beside it")
{
    card::Card* card = Here();
    if (!card)
        return;
    std::vector<LeafRow> rows;
    AddCard(rows, {16, 50, 16});
    const card::Mesh mesh = MeshOf(rows);
    card::Picture picture;
    picture.width = picture.height = 2; // Alpha: whole and 100, 70 and nothing.
    picture.bytes = {9, 9, 9, 255, 9, 9, 9, 100, 9, 9, 9, 70, 9, 9, 9, 0};
    Tree tree(32, 32);
    tree.numbers.cutOff = CutOffFor(84);
    card::Draw draw = tree.Draw(mesh, "leaves_shadow.vert", "leaves_shadow.frag");
    draw.pictures = {&picture};
    std::vector<float> depth;
    std::string error;
    REQUIRE(card->Render(40, 48, {4, 8, 32, 32}, {draw}, nullptr, depth, error));
    const auto at = [&](int x, int y) { return depth[static_cast<std::size_t>((y + 8) * 40 + x + 4)]; };
    // The middles of the four points of the picture. Up in the tree is up here.
    CHECK(std::fabs(at(11, 11) - 0.5f) < 1e-5f);
    CHECK(std::fabs(at(21, 11) - 0.5f) < 1e-5f);
    CHECK_EQ(at(11, 21), 1.0f);
    CHECK_EQ(at(21, 21), 1.0f);
    CHECK_EQ(at(3, 11), 1.0f);
    CHECK_EQ(at(28, 11), 1.0f);
}

TEST_CASE("a leaf gets the sky's light, the sun's by its angle, both less by its shade, and the lamp's")
{
    card::Card* card = Here();
    if (!card)
        return;
    std::vector<LeafRow> rows;
    AddCard(rows, {16, 50, 16});
    const card::Mesh mesh = MeshOf(rows);
    const card::Picture picture = Plain(255, 51, 255);
    Tree tree(32, 32);
    tree.light = {{0.1f, 0.2f, 0.3f}, 0, {1, 2, 3}, 0, {9, 9, 9}, 0};
    tree.tree.sunWay[0] = 0.5f;
    tree.tree.sunWay[1] = std::sqrt(0.75f);
    std::vector<Three> pixels;
    const auto draw = [&]
    {
        card::Draw d = tree.Draw(mesh, "leaves.vert", "leaves.frag");
        d.pictures = {&picture};
        return Colours(*card, d, pixels);
    };
    REQUIRE(draw());
    CHECK(Between(pixels[MIDDLE], {0.75f * 0.6f, 0.75f * 1.2f * 0.2f, 0.75f * 1.8f}) < 1e-5f); // Above 1 is fine.
    CHECK_EQ(pixels[0][0], -1.0f);
    tree.tree.sunWay[0] = -1; // From behind.
    tree.tree.sunWay[1] = 0;
    SetLamp(tree.tree, {0.5f, 0.5f, 1}, {10016, 50, 16}, 20000);
    REQUIRE(draw());
    CHECK(Between(pixels[MIDDLE], {0.075f + 0.375f, (0.15f + 0.375f) * 0.2f, 0.225f + 0.75f}) < 1e-4f);
    SetLamp(tree.tree, {0.5f, 0.5f, 1}, {10016, 50, 16}, 9900);
    REQUIRE(draw());
    CHECK(Between(pixels[MIDDLE], {0.075f, 0.03f, 0.225f}) < 1e-5f);
}

TEST_CASE("corners lean outward in the tree's own space, however the card is turned")
{
    card::Card* card = Here();
    if (!card)
        return;
    std::vector<LeafRow> rows;
    AddCard(rows, {16, 50, 16});
    const card::Mesh mesh = MeshOf(rows);
    Tree tree(32, 32);
    tree.tree.bulge = 2.5f;
    std::string error;
    for (const bool turned : {false, true})
    {
        if (turned)
            tree.card = {{0, 1, 0}, 0, {0.6f, 0, 0.8f}, 0};
        for (const bool front : {true, false})
        {
            // From the front all corners are lit alike. From the side only two are.
            tree.tree.sunWay[0] = front;
            tree.tree.sunWay[1] = !front;
            std::vector<float> seen;
            REQUIRE(card->Corners(tree.Draw(mesh, "seen_leaves.vert", ""), LEAF_FLOATS, seen, error));
            const float in = 1 / std::sqrt(7.25f), beside = 2.5f / std::sqrt(2.0f) * in;
            for (std::size_t i = 0; i < 4; ++i)
                CHECK(std::fabs(seen[i * LEAF_FLOATS + 7] - 0.75f * (front              ? in
                                                                     : i == 0 || i == 3 ? beside
                                                                                        : 0)) < 1e-5f);
        }
    }
}

TEST_CASE("our own light: a round crown, and light through the leaves against the sun")
{
    card::Card* card = Here();
    if (!card)
        return;
    std::vector<LeafRow> rows;
    AddCard(rows, {16, 50, 16});
    const card::Mesh mesh = MeshOf(rows);
    Tree tree(32, 32);
    std::string error;
    std::vector<float> seen;
    const auto look = [&]() -> bool
    { return card->Corners(tree.Draw(mesh, "seen_leaves.vert", ""), LEAF_FLOATS, seen, error); };
    // The leaf faces right and sits at the upper edge of its crown. The sun is above.
    tree.tree.sunWay[2] = 1;
    SetCrown(tree.tree, {16, 50, -84}, 100);
    REQUIRE(look());
    CHECK(std::fabs(seen[7]) < 1e-6f);
    tree.tree.softCrown = 1;
    REQUIRE(look());
    CHECK(std::fabs(seen[7] - 0.75f) < 1e-5f);
    CHECK_EQ(seen[10], 0.0f);
    CHECK_EQ(seen[11], 0.0f);
    // From below one looks into the sun, from above away from it.
    tree.tree.softCrown = 0;
    tree.tree.through = 0.5f;
    tree.tree.eye[0] = 16;
    tree.tree.eye[1] = 50;
    tree.tree.eye[2] = -1000;
    REQUIRE(look());
    CHECK(std::fabs(seen[10] - 0.75f * 0.5f * 0.2f) < 1e-5f);
    CHECK(std::fabs(seen[11] - 0.75f * 0.5f * 1.2f) < 1e-3f);
    tree.tree.eye[2] = 1000;
    REQUIRE(look());
    CHECK(std::fabs(seen[11]) < 1e-5f);
}

TEST_CASE("fog lies over a leaf, and counts longer toward the edge")
{
    card::Card* card = Here();
    if (!card)
        return;
    std::vector<LeafRow> rows;
    AddCard(rows, {16, 50, 16}, 0, 0, 1.6f);
    const card::Mesh mesh = MeshOf(rows);
    const card::Picture picture = Plain(255, 255, 255);
    Tree tree(32, 32);
    tree.light = {{0.5f, 0.5f, 0.5f}, 0, {0, 0, 0}, 0, {0.25f, 0.5f, 2}, 0};
    std::string error;
    std::vector<float> seen;
    SetFog(tree.light, -1, 9);
    REQUIRE(card->Corners(tree.Draw(mesh, "seen_leaves.vert", ""), LEAF_FLOATS, seen, error));
    CHECK(std::fabs(seen[9] - (std::sqrt(3.0f) + 1) / 10) < 1e-5f); // Its corners are those of the picture.
    std::vector<Three> pixels;
    const float white = 0.75f * 0.5f;
    for (const auto& [from, to, part] : {std::array<float, 3>{0.2f, 0.4f, 1}, {5, 9, 0}})
    {
        SetFog(tree.light, from, to);
        card::Draw d = tree.Draw(mesh, "leaves.vert", "leaves.frag");
        d.pictures = {&picture};
        REQUIRE(Colours(*card, d, pixels));
        CHECK(Between(pixels[MIDDLE], {white + part * (0.25f - white), white + part * (0.5f - white),
                                       white + part * (2 - white)}) < 1e-5f);
    }
}

TEST_CASE("a leaf and its shadow are at the same place to the last bit, in any wind")
{
    card::Card* card = Here();
    if (!card)
        return;
    std::mt19937 random(8);
    std::uniform_real_distribution<float> any(-1, 1);
    std::vector<LeafRow> rows;
    for (int i = 0; i < 300; ++i)
        AddCard(rows, {300 * any(random), 300 * any(random), 500 * any(random)}, 0.3f + 0.3f * any(random),
                static_cast<float>(i % 4 * 4), 1.5f + 0.3f * any(random), static_cast<float>(i % 12 * 4));
    const card::Mesh mesh = MeshOf(rows);
    Tree tree(1280, 720);
    for (auto& group : tree.wind.group)
        for (auto& row : group)
            for (float& x : row)
                x += 0.05f * any(random);
    tree.wind.way[0] = 0.6f;
    tree.wind.way[1] = 0.8f;
    tree.wind.bob = tree.wind.sway = tree.wind.push = 0.01f;
    tree.wind.rock = tree.wind.rustle = 0.2f;
    std::vector<float> leaf, shadow;
    std::string error;
    REQUIRE(card->Corners(tree.Draw(mesh, "seen_leaves.vert", ""), LEAF_FLOATS, leaf, error));
    REQUIRE(card->Corners(tree.Draw(mesh, "seen_leaves_shadow.vert", ""), SHADOW_FLOATS, shadow, error));
    bool same = true;
    for (std::size_t i = 0; i < rows.size(); ++i)
        same &= std::memcmp(&leaf[i * LEAF_FLOATS], &shadow[i * SHADOW_FLOATS], 16) == 0;
    CHECK(same);
}

TEST_CASE("what a program hangs in takes its share of the sun, and nothing of sky and lamp")
{
    card::Card* card = Here();
    if (!card)
        return;
    std::vector<LeafRow> rows;
    AddCard(rows, {0, 50, 16});
    const card::Mesh mesh = MeshOf(rows);
    const card::Picture picture = Plain(255, 255, 255);
    Tree tree(32, 32);
    tree.numbers.toScreen[0][3] = 0; // x = 0 in the middle of the picture.
    tree.light = {{0.1f, 0.1f, 0.1f}, 0, {1, 1, 1}, 0, {0, 0, 0}, 0};
    tree.tree.sunWay[0] = 1;
    std::vector<Three> open, plain;
    for (const float through : {0.0f, 1.0f})
    {
        tree.tree.through = through;
        tree.tree.eye[0] = -1000;
        tree.tree.eye[1] = 50;
        tree.tree.eye[2] = 16;
        for (const bool opened : {false, true})
        {
            card::Draw d = tree.Draw(mesh, "leaves.vert", opened ? "opened_leaves.frag" : "leaves.frag");
            d.pictures = {&picture};
            REQUIRE(Colours(*card, d, opened ? open : plain));
        }
        CHECK(Between(open[MIDDLE + 5], plain[MIDDLE + 5]) < 1e-6f);
        CHECK(Between(plain[MIDDLE - 5], plain[MIDDLE + 5]) < (through > 0 ? 0.1f : 1e-6f));
        CHECK(std::fabs(open[MIDDLE - 5][0] - 0.75f * (0.1f + 0.25f)) < 1e-5f);
        CHECK(through == 0 || plain[MIDDLE][0] > 0.75f * 1.1f + 0.3f);
    }
}

TEST_CASE("bark gets light by the way its bumps face, and not from the sky")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Mesh mesh = Bark(32);
    const card::Picture picture = OneDot({1, 0.5f, 0.25f, 1}), flat = OneDot({0.5f, 0.5f, 1, 0}),
                        right = OneDot({0.8f, 0.5f, 0.9f, 0});
    Tree tree(32, 32);
    tree.light = {{0.1f, 0.2f, 0.4f}, 0, {1, 2, 4}, 0, {0, 0, 0}, 0};
    tree.tree.sunWay[0] = 0.6f;
    tree.tree.sunWay[2] = 0.8f;
    std::vector<Three> pixels;
    const auto draw = [&](const card::Picture& bumps, const char* pixel = "trunk.frag")
    {
        card::Draw d = tree.Draw(mesh, "trunk.vert", pixel);
        d.pictures = {&picture, &bumps};
        return Colours(*card, d, pixels);
    };
    const auto is = [&](float light) { return Between(pixels[MIDDLE], {light, light, light}) < 1e-4f; };
    REQUIRE(draw(flat)); // All of it has the shade 0.5.
    CHECK(is(0.5f * (0.1f + 0.8f)));
    REQUIRE(draw(right)); // The bump is (0.6, 0, 0.8): right at the sun.
    CHECK(is(0.5f * (0.1f + 1)));
    tree.tree.sunWay[0] = -0.8f;
    tree.tree.sunWay[2] = -0.6f;
    REQUIRE(draw(right)); // From behind.
    CHECK(is(0.05f));
    SetLamp(tree.tree, {2, 4, 8}, {16, 50, 116}, 200); // Right above the middle, at half its reach.
    REQUIRE(draw(flat));
    CHECK(std::fabs(pixels[MIDDLE][0] - 0.5f * (0.1f + 2 * 0.75f)) < 0.02f);
    REQUIRE(draw(flat, "opened_trunk.frag"));
    CHECK(std::fabs(pixels[MIDDLE][0] - 0.5f * (0.1f + 2 * 0.75f)) < 0.02f);
}

TEST_CASE("shine lies over the bark, is never above 1, and dies out behind the edge")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Mesh mesh = Bark(32);
    const card::Picture black = OneDot({0, 0, 0, 1}), bumps = OneDot({0.5f, 0.5f, 1, 0.5f});
    Tree tree(32, 32);
    tree.light = {{1, 1, 1}, 0, {1, 1, 1}, 0, {0, 0, 0}, 0};
    tree.tree.shineLight[0] = 1;
    tree.tree.shineLight[1] = 9;
    tree.tree.shinePower = 4;
    std::vector<Three> pixels;
    // The sun and the eye stand at the same angle from the way the bark faces, each on its side; the eye far away.
    const auto draw = [&](float sun, float eye)
    {
        const float radian = 3.14159265f / 180;
        tree.tree.sunWay[0] = std::sin(sun * radian);
        tree.tree.sunWay[2] = std::cos(sun * radian);
        tree.tree.eye[0] = 16 + 1e5f * std::sin(eye * radian);
        tree.tree.eye[1] = 50;
        tree.tree.eye[2] = 16 + 1e5f * std::cos(eye * radian);
        card::Draw d = tree.Draw(mesh, "trunk.vert", "trunk.frag");
        d.pictures = {&black, &bumps};
        return Colours(*card, d, pixels);
    };
    REQUIRE(draw(30, -30));
    CHECK(Between(pixels[MIDDLE], {0.5f, 1, 0}) < 1e-3f);
    REQUIRE(draw(60, 0)); // 30 degrees beside the spot.
    CHECK(std::fabs(pixels[MIDDLE][0] - 0.5f * 0.5625f) < 1e-3f);
    REQUIRE(draw(90, -30));
    CHECK(std::fabs(pixels[MIDDLE][0] - 0.5f * 0.5f * 0.5625f) < 1e-3f);
    REQUIRE(draw(121, 0));
    CHECK(Between(pixels[MIDDLE], {0, 0, 0}) < 1e-6f);
    float before = 2; // Nowhere a step.
    for (int sun = 60; sun <= 125; ++sun)
    {
        REQUIRE(draw(static_cast<float>(sun), -30));
        CHECK(pixels[MIDDLE][0] <= before + 1e-4f);
        CHECK(before == 2 || before - pixels[MIDDLE][0] < 0.04f);
        before = pixels[MIDDLE][0];
    }
}

TEST_CASE("a trunk, its shadow and a leaf on it are at the same place in any wind")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Mesh bark = Bark(200, 100, 0.4f);
    std::vector<LeafRow> rows;
    for (const float z : {0.0f, 200.0f})
        for (const float x : {100.0f, 300.0f})
            rows.push_back({{x, 50, z}, {1, 0, 0}, {0, 0}, 0.4f, 4, 0.5f, 1});
    const card::Mesh leaves = MeshOf(rows);
    Tree tree(1280, 720);
    tree.corners = {};
    tree.wind.group[1][0][2] = 0.1f;
    tree.wind.group[1][1][3] = 9;
    tree.wind.way[0] = 1;
    tree.wind.bob = tree.wind.sway = tree.wind.push = 0.02f;
    tree.wind.rock = tree.wind.rustle = 0.3f;
    std::vector<float> trunk, shadow, leaf;
    std::string error;
    REQUIRE(card->Corners(tree.Draw(bark, "seen_trunk.vert", ""), TRUNK_FLOATS, trunk, error));
    REQUIRE(card->Corners(tree.Draw(bark, "seen_trunk_shadow.vert", ""), TRUNK_SHADOW_FLOATS, shadow, error));
    REQUIRE(card->Corners(tree.Draw(leaves, "seen_leaves.vert", ""), LEAF_FLOATS, leaf, error));
    for (std::size_t i = 0; i < 4; ++i)
    {
        CHECK(std::memcmp(&trunk[i * TRUNK_FLOATS], &shadow[i * TRUNK_SHADOW_FLOATS], 16) == 0);
        for (std::size_t k = 0; k < 4; ++k)
            CHECK(std::fabs(trunk[i * TRUNK_FLOATS + k] - leaf[i * LEAF_FLOATS + k]) < 1e-6f);
    }
    CHECK(std::fabs(trunk[0] - (2 * 100.0f / 1280 - 1)) > 1e-3f); // It did move.
}

TEST_CASE("what a program hangs in takes sun, shine and lamp from bark, and may light it by the sky")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Mesh mesh = Bark(32, -16);
    const card::Picture white = OneDot({1, 1, 1, 1}), bumps = OneDot({0.5f, 0.5f, 1, 1});
    Tree tree(32, 32);
    tree.numbers.toScreen[0][3] = 0;
    tree.tree.sunWay[2] = 1;
    tree.tree.eye[1] = 50;
    tree.tree.eye[2] = 1e5f;
    std::vector<Three> open, plain;
    for (int what = 0; what < 4; ++what)
    {
        const float sky = what == 0, sun = what == 1, lamp = what == 2, shine = what == 3;
        tree.light = {{sky, sky, sky}, 0, {sun, sun, sun}, 0, {0, 0, 0}, 0};
        SetLamp(tree.tree, {lamp, lamp, lamp}, {0, 50, 1e4f}, 1e6f);
        std::fill_n(tree.tree.shineLight, 3, shine);
        tree.tree.shinePower = 4;
        for (const bool opened : {false, true})
        {
            card::Draw d = tree.Draw(mesh, "trunk.vert", opened ? "opened_trunk.frag" : "trunk.frag");
            d.pictures = {&white, &bumps};
            REQUIRE(Colours(*card, d, opened ? open : plain));
        }
        const float share[4] = {1, 0.25f, 0.5f, 0.25f};
        CHECK(plain[MIDDLE][0] > 0.49f);
        CHECK(Between(open[MIDDLE + 5], plain[MIDDLE + 5]) < 1e-6f);
        CHECK(std::fabs(open[MIDDLE - 5][0] - share[what] * plain[MIDDLE - 5][0]) < 1e-5f);
    }
}

TEST_CASE("a program hears how much a shadow can take, and at the end how much of the light was sun")
{
    card::Card* card = Here();
    if (!card)
        return;
    // Sky, sun and lamp each have a colour of their own. The bark is dark, which must not show in what an opening is
    // given.
    const card::Mesh mesh = Bark(32, -16);
    const card::Picture dark = OneDot({0.1f, 0.1f, 0.1f, 1}), bumps = OneDot({0.5f, 0.5f, 1, 0.5f});
    Tree tree(32, 32);
    tree.numbers.toScreen[0][3] = 0;
    tree.tree.sunWay[2] = 1;
    tree.tree.eye[1] = 50;
    tree.tree.eye[2] = 1e5f;
    tree.light = {{0, 0, 0.5f}, 0, {0.8f, 0, 0}, 0, {9, 9, 9}, 0};
    SetLamp(tree.tree, {0, 1, 0}, {0, 50, 5e5f}, 1e6f); // Three quarters of it arrive.
    tree.tree.shineLight[0] = 1;                        // Half of it by the alpha of the bump picture.
    tree.tree.shinePower = 4;
    for (auto& row : tree.numbers.toScreen) // Four away, and still in the same place.
        for (float& x : row)
            x *= 4;
    const Three lit[5] = {{0.8f, 0, 0}, {0.8f, 0.75f, 0.5f}, {1.3f, 0, 0}, {0, 0.75f, 0}, {1, 4, 0}};
    const Three shaded[5] = {{0.2f, 0, 0}, {0.2f, 0.375f, 0.5f}, {1.3f, 0, 0}, {0, 0.75f, 0}, {0.25f, 4, 0}};
    for (std::size_t show = 0; show < 5; ++show)
    {
        const std::string pixel = "shown" + std::to_string(show + 1) + "_trunk.frag";
        card::Draw d = tree.Draw(mesh, "trunk.vert", pixel.c_str());
        d.pictures = {&dark, &bumps};
        std::vector<Three> pixels;
        REQUIRE(Colours(*card, d, pixels));
        CHECK(Between(pixels[MIDDLE + 5], lit[show]) < 1e-3f);
        CHECK(Between(pixels[MIDDLE - 5], shaded[show]) < 1e-3f);
    }
}

TEST_CASE("crowns of trees take light and shine of the sun from bark, after the wind has bent it, and nothing else")
{
    card::Card* card = Here();
    if (!card)
        return;
    const card::Picture white = OneDot({1, 1, 1, 1}), bumps = OneDot({0.5f, 0.5f, 1, 1}), all = OneDot({1, 0, 0, 1}),
                        half = OneDot({0.5f, 0, 0, 1}), pattern = OneDot({0, 0.5f, 1, 1}), leaves = Places(1, 256);
    Tree tree(32, 32);
    // Seen from the front it faces up, as Bark says; the shade is 0.5.
    tree.light = {{0.25f, 0.25f, 0.25f}, 0, {1, 1, 1}, 0, {0, 0, 0}, 0};
    tree.tree.sunWay[2] = 1;
    std::vector<Three> pixels;
    card::Mesh mesh = Bark(32);
    const auto draw = [&](const card::Picture& mask, const card::Picture& over, const char* pixel = "trunk_crowns.frag")
    {
        card::Draw d = tree.Draw(mesh, "trunk.vert", pixel);
        d.pictures = {&white, &bumps};
        d.pictures.resize(CROWN_PATTERN + 1, nullptr);
        d.pictures[CROWN_MASK] = &mask;
        d.pictures[CROWN_PATTERN] = &over;
        return Colours(*card, d, pixels);
    };
    const float still[3][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}};
    tree.crowns = septim::common::TurnedCrownsOf(still, {-100, -100}, 200, {0, 0}, 64);
    REQUIRE(draw(all, pattern));
    CHECK(Near(pixels[MIDDLE], 0.125f, 0.125f + 0.25f, 0.125f + 0.5f, 1e-4f));
    REQUIRE(draw(half, pattern));
    CHECK(Near(pixels[MIDDLE], 0.125f + 0.25f, 0.125f + 0.375f, 0.125f + 0.5f, 1e-4f));
    // On top of the shadow of a program, which leaves a quarter where x is below 0.
    mesh = Bark(32, -32);
    tree.numbers.toScreen[0][3] = 1;
    REQUIRE(draw(all, pattern, "opened_crowns_trunk.frag"));
    CHECK(Near(pixels[MIDDLE], 0.125f, 0.125f + 0.0625f, 0.125f + 0.125f, 1e-4f));
    tree.numbers.toScreen[0][3] = -1;
    mesh = Bark(32);
    // The lamp stays as it is, and the shine is held at 1 before it gets less.
    SetLamp(tree.tree, {0.5f, 0.5f, 0.5f}, {16, 50, 1e4f}, 1e7f);
    REQUIRE(draw(all, pattern));
    CHECK(Near(pixels[MIDDLE], 0.125f + 0.25f, 0.125f + 0.25f + 0.25f, 0.125f + 0.5f + 0.25f, 1e-3f));
    for (float& light : tree.tree.shineLight)
        light = 4;
    tree.tree.shinePower = 4;
    tree.tree.eye[2] = 1e7f;
    REQUIRE(draw(all, pattern));
    CHECK(Near(pixels[MIDDLE], 0.375f, 0.625f + 0.5f, 0.875f + 1, 1e-3f));

    // A tree that stands turned, far away: x of the tree goes north and y west. The wind moves the bark by 10 along
    // both.
    Tree bent(32, 32);
    bent.light.sun[0] = bent.light.sun[1] = 1;
    bent.tree.sunWay[2] = 1;
    const float turned[3][4] = {{0, -1, 0, 90000}, {1, 0, 0, -120000}, {0, 0, 1, 7}};
    bent.crowns = septim::common::TurnedCrownsOf(turned, {80000, -130000}, 20480, {3, -4}, 64);
    for (const float share : {0.0f, 0.5f, 1.0f})
    {
        mesh = Bark(32, 0, share);
        bent.wind.group[1][0][3] = bent.wind.group[1][1][3] = 10;
        // The screen goes along with it.
        bent.numbers.toScreen[0][3] = -1 - 10 * share / 16;
        tree = bent;
        REQUIRE(draw(all, leaves));
        // The middle of pixel 16, which lies half a pixel to the left on the bark.
        const double x = 16 + 10.0 * double{share}, y = 50 + 10.0 * double{share};
        const double at[2] = {(90000 - y + 3) / 64, (-120000 + x - 4) / 64};
        for (std::size_t k = 0; k < 2; ++k)
            CHECK(Near(2 * pixels[MIDDLE][k] + 0.5f / 256, static_cast<float>(at[k] - std::floor(at[k])), 0.001f));
    }
}
