// The shaders on a graphics card, with made-up trees. Without a card everything passes, unless SEPTIM_CARD is set.
#include "Card.h"
#include "Check.h"
#include "septim/foliage/Foliage.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>

using namespace septim::foliage;

namespace
{
card::Card* Here()
{
    static std::string error;
    static const std::unique_ptr<card::Card> found = card::Card::Find(FOLIAGE_COMPILED, error);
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

struct LeafRow
{
    Three place, facing;
    float picture[2];
    float share, group, corner, size;
};

card::Mesh MeshOf(const std::vector<LeafRow>& corners)
{
    card::Mesh m;
    m.rowBytes = sizeof(LeafRow);
    m.values = {{PLACE, 3, offsetof(LeafRow, place)},
                {PICTURE_PLACE, 2, offsetof(LeafRow, picture)},
                {TREE_VALUES, 4, offsetof(LeafRow, share)}};
    m.rows.resize(corners.size() * sizeof(LeafRow));
    std::memcpy(m.rows.data(), corners.data(), m.rows.size());
    for (std::uint16_t i = 0; i + 3 < corners.size(); i = static_cast<std::uint16_t>(i + 4))
        for (const int k : {0, 1, 2, 0, 2, 3})
            m.triangles.push_back(static_cast<std::uint16_t>(i + k));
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
        d.numbers.resize(sizeof(numbers));
        std::memcpy(d.numbers.data(), &numbers, sizeof(numbers));
        d.vertex = vertex;
        d.pixel = pixel;
        d.mesh = &mesh;
        return d;
    }
};

constexpr std::uint32_t SHADOW_FLOATS = 6;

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
