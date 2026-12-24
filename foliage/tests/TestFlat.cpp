// Trees that are one flat picture on a graphics card, with made-up trees. Without a card everything passes, unless
// SEPTIM_CARD is set. The numbers that are expected stand in the tables of foliage/BEHAVIOUR.md, or follow from it.
#include "CardTest.h"
#include "septim/foliage/Foliage.h"

#include <cmath>
#include <cstddef>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace septim::foliage;
using namespace made;

namespace
{
constexpr std::uint32_t SIDE = 9, WRITTEN = 11;
constexpr float ROUND = 6.28318531f;

struct Row
{
    Three place, facing;
    float picture[2];
};

// A far tree or a tree card, 20 wide and 20 high, that fills the whole picture when it looks as it stands here: the
// camera to the north, its foot at 0. A white picture, and a sun of 1 straight above.
struct Flat
{
    bool far;
    Row rows[4];
    FlatNumbers numbers{};
    Light light{};
    Woods woods{};
    std::vector<FarTree> trees{{{0, 0, 0}, 1, 0.91f}};
    Four dot{1, 1, 1, 1};
    const card::Picture* picture = nullptr;
    std::string opened; // "opened0_" and so on.

    explicit Flat(bool isFar) : far(isFar)
    {
        for (int i = 0; i < 4; ++i)
        {
            const float x = i & 1 ? 1.0f : 0.0f, z = i & 2 ? 1.0f : 0.0f;
            rows[i] = {{20 * x - 10, 0, 20 * z}, {0, 0, 1}, {x, 1 - z}};
        }
        const float to[4][4] = {{0.1f, 0, 0, 0}, {0, 0, 0.1f, -1}, {0, 0, 0, 0.5f}, {0, 0, 0, 1}};
        std::memcpy(numbers.toScreen, to, sizeof(to));
        numbers.sunWay[2] = 1;
        numbers.cutOff = far ? FAR_CUT_OFF : CutOffFor(84);
        light.sun[0] = light.sun[1] = light.sun[2] = 1;
        SetFog(light, 1e6f, 2e6f);
        SetView(woods, {0, 0, 0}, {0, 1, 0});
        SetEnd(woods, 1e6f, 1e6f);
    }

    struct Given
    {
        card::Mesh mesh, trees;
        card::Picture dot;
        card::Draw draw;
    };
    std::unique_ptr<Given> Give()
    {
        auto g = std::make_unique<Given>();
        g->mesh = SquareOf(rows, {{PLACE, 3, offsetof(Row, place)}, {PICTURE_PLACE, 2, offsetof(Row, picture)}});
        if (!far)
            g->mesh.values.push_back({FACING, 3, offsetof(Row, facing)});
        g->trees = MeshOf(
            trees, {{TREE_STANDS, 4, offsetof(FarTree, place)}, {TREE_BRIGHTNESS, 1, offsetof(FarTree, brightness)}});
        g->dot = OneDot(dot);
        card::Draw& draw = g->draw;
        draw.rows.assign(60, 1e9f);
        Rows to(draw.rows.data(), draw.rows.size() * 4);
        to.Put(Light{}); // Something else comes first.
        numbers.woods = to.Put(woods);
        numbers.light = to.Put(light);
        draw.numbers = BytesOf(numbers);
        const std::string name = far ? "far_tree" : "tree_card";
        draw.vertex = name + ".vert";
        draw.pixel = opened + name + ".frag";
        draw.pictures = {picture ? picture : &g->dot};
        draw.mesh = &g->mesh;
        draw.copies = far ? &g->trees : nullptr;
        return g;
    }
};

// Colour of one pixel, counted from the left and from the top; -1 where nothing was drawn.
Four Seen(card::Card& card, Flat flat, std::size_t x = SIDE / 2, std::size_t y = SIDE / 2)
{
    return Pixel(card, flat.Give()->draw, SIDE, x, y);
}

// Where each corner of each tree lands in the world.
std::vector<Three> Lands(card::Card& card, Flat flat)
{
    for (int k = 0; k < 4; ++k)
        for (int i = 0; i < 4; ++i)
            flat.numbers.toScreen[k][i] = k == i ? 1.0f : 0.0f;
    const auto given = flat.Give();
    given->draw.vertex = "seen_" + given->draw.vertex;
    std::vector<float> seen;
    std::vector<Three> lands;
    std::string error;
    if (!CHECK(Good(card.Corners(given->draw, WRITTEN, seen, error), error)))
        seen.assign(4 * WRITTEN * flat.trees.size(), -2);
    for (std::size_t i = 0; i < seen.size(); i += WRITTEN)
        lands.push_back({seen[i], seen[i + 1], seen[i + 2]});
    return lands;
}
} // namespace

TEST_CASE("a far tree stands upright and square to where the camera looks, not to the eye")
{
    card::Card* card = Here();
    if (!card)
        return;
    Flat flat(true);
    flat.rows[0].place = {-700, 0, 0};
    flat.rows[1].place = {700, 0, 1400};
    // The table: north, east. Looking down as well changes nothing, nor where the eye is.
    for (const float down : {0.0f, -0.5f, 3.0f})
        for (const float aside : {0.0f, 5000.0f})
        {
            SetView(flat.woods, {aside, -aside, 40}, {0, 1, down});
            std::vector<Three> lands = Lands(*card, flat);
            CHECK(Near(lands[0], -700, 0, 0, 0.001f) && Near(lands[1], 700, 0, 1400, 0.001f));
            SetView(flat.woods, {aside, -aside, 40}, {1, 0, down});
            lands = Lands(*card, flat);
            CHECK(Near(lands[0], 0, 700, 0, 0.001f) && Near(lands[1], 0, -700, 1400, 0.001f));
        }
    // Straight down: any way, but a tree of its own size, and no broken numbers.
    SetView(flat.woods, {0, 0, 5000}, {0, 0, -1});
    const std::vector<Three> lands = Lands(*card, flat);
    CHECK(Near(std::hypot(lands[1][0] - lands[0][0], lands[1][1] - lands[0][1]), 1400, 0.001f));
    CHECK(Near(lands[1][2], 1400, 0.001f));
}

TEST_CASE("each far tree has its own place and size")
{
    card::Card* card = Here();
    if (!card)
        return;
    Flat flat(true);
    flat.trees.clear();
    SetView(flat.woods, {0, 0, 0}, {0.6f, 0.8f, 0});
    for (int i = 0; i < 228; ++i)
        flat.trees.push_back(
            {{100.0f * static_cast<float>(i), -50.0f * static_cast<float>(i % 7), static_cast<float>(i)},
             0.5f + 0.01f * static_cast<float>(i),
             0.9f});
    const std::vector<Three> lands = Lands(*card, flat);
    REQUIRE(lands.size() == 4 * flat.trees.size());
    float worst = 0;
    for (std::size_t i = 0; i < lands.size(); ++i)
    {
        const FarTree& tree = flat.trees[i / 4];
        const Three& corner = flat.rows[i % 4].place;
        const Three want = {tree.place[0] + tree.size * corner[0] * 0.8f, tree.place[1] - tree.size * corner[0] * 0.6f,
                            tree.place[2] + tree.size * corner[2]};
        for (std::size_t k = 0; k < 3; ++k)
            worst = std::fmax(worst, std::fabs(lands[i][k] - want[k]));
    }
    CHECK(Near(worst, 0, 0.01f));
}

TEST_CASE("the picture lies as the corners say, and its edge goes on")
{
    card::Card* card = Here();
    if (!card)
        return;
    card::Picture places = Places();
    places.repeats = false;
    for (const bool far : {false, true})
    {
        Flat flat(far);
        flat.trees[0].brightness = 1;
        flat.numbers.sunWay[2] = far ? 1 : 1 / 0.85f; // Light of 1.
        flat.picture = &places;
        const Four low = Seen(*card, flat, 1, 7), high = Seen(*card, flat, 7, 1);
        CHECK(Near(low, 1.5f / 9, 7.5f / 9, 0, 0.09f) && Near(high, 7.5f / 9, 1.5f / 9, 0, 0.09f));
        for (Row& row : flat.rows)
            row.picture[1] += 2; // Below its lower edge.
        CHECK(Near(Seen(*card, flat, 1, 1)[1], 63.0f / 64));
    }
}

TEST_CASE("the picture of a flat tree is read as much sharper as the draw says")
{
    card::Card* card = Here();
    if (!card)
        return;
    // Twice as many dots as the tree has pixels: by itself a card reads the second size, which is white here and the
    // first black.
    std::vector<Four> dots(18 * 18, Four{0, 0, 0, 1});
    dots.insert(dots.end(), 9 * 9, Four{1, 1, 1, 1});
    card::Picture sizes = PictureOf(18, 18, dots, true);
    sizes.levels = 2;
    sizes.repeats = false;
    for (const bool far : {false, true})
    {
        Flat flat(far);
        flat.light.sun[0] = flat.light.sun[1] = flat.light.sun[2] = 0;
        flat.light.sky[0] = flat.light.sky[1] = flat.light.sky[2] = 1;
        flat.picture = &sizes;
        const float asItComes = far ? FAR_SIZE_SHIFT : CARD_SIZE_SHIFT;
        for (const float shift : {asItComes, 0.0f, -0.5f, -1.0f, -100.0f, 100.0f})
        {
            flat.numbers.sizeShift = shift;
            CHECK(Near(Seen(*card, flat)[0], std::fmin(std::fmax(1 + shift, 0.0f), 1.0f), 0.02f));
        }
    }
}

TEST_CASE("a flat tree is lit by the height of the sun and not by its side")
{
    card::Card* card = Here();
    if (!card)
        return;
    // Degrees; far tree; tree card. With a sky of 0.3.
    const float table[][3] = {{90, 1.21f, 1.15f}, {60, 1.09f, 1.04f}, {45, 0.94f, 0.9f}, {30, 0.75f, 0.73f},
                              {20, 0.61f, 0.59f}, {10, 0.46f, 0.45f}, {0, 0.3f, 0.3f},   {-40, 0.3f, 0.3f}};
    for (const auto& t : table)
        for (int side = 0; side < 4; ++side)
            for (const bool far : {false, true})
            {
                const float high = t[0] * ROUND / 360, turn = ROUND * static_cast<float>(side) / 4;
                Flat flat(far);
                flat.light.sky[0] = flat.light.sky[1] = flat.light.sky[2] = 0.3f;
                Set(flat.numbers.sunWay,
                    {std::cos(high) * std::cos(turn), std::cos(high) * std::sin(turn), std::sin(high)});
                CHECK(Near(Seen(*card, flat), t[far ? 1 : 2]));
            }
    // The brightness is the tree's own, takes nothing of the sky, and light and picture go colour by colour.
    Flat flat(true);
    flat.trees[0].brightness = 0.5f;
    flat.light = {{0.5f, 0, 1}, 1e6f, {1, 2, 4}, 0, {0, 0, 0}, 0};
    flat.dot = {1, 0.25f, 0.5f, 1};
    CHECK(Near(Seen(*card, flat), 1, 0.25f, 1.5f));
}

TEST_CASE("a tree card has its own way up")
{
    card::Card* card = Here();
    if (!card)
        return;
    Flat flat(false);
    for (Row& row : flat.rows)
        row.facing = {0, 1, 0};
    CHECK(Near(Seen(*card, flat), 0));
    Set(flat.numbers.sunWay, {0, 1, 0});
    CHECK(Near(Seen(*card, flat), 0.85f));
}

TEST_CASE("a flat tree has the holes of its picture, and a card goes by its cut-off")
{
    card::Card* card = Here();
    if (!card)
        return;
    const auto there = [&](bool far, float alpha, float cutOff)
    {
        Flat flat(far);
        flat.dot[3] = alpha;
        flat.numbers.cutOff = cutOff;
        return Seen(*card, flat)[0] >= 0;
    };
    CHECK(!there(true, 0, FAR_CUT_OFF) && !there(true, 0.44f, FAR_CUT_OFF));
    CHECK(there(true, 0.46f, FAR_CUT_OFF) && there(true, 1, FAR_CUT_OFF));
    for (const int cut : {84, 88, 113, 162})
    {
        const float at = CutOffFor(static_cast<std::uint8_t>(cut)), whole = static_cast<float>(cut);
        CHECK(!there(false, whole / 255, at) && there(false, (whole + 1) / 255, at));
    }
    CHECK(there(false, 1, CutOffFor(254)) && !there(false, 1, CutOffFor(255)));
}

TEST_CASE("a far tree is there, whole, until 96 % of the way, or its holes grow before")
{
    card::Card* card = Here();
    if (!card)
        return;
    Flat flat(true);
    const auto there = [&](float away, float alpha)
    {
        flat.dot[3] = alpha;
        SetView(flat.woods, {0.6f * away, 0, 0.8f * away}, {0, 1, 0}); // By all three numbers.
        const float seen = Seen(*card, flat)[0];
        CHECK(seen < 0 || Near(seen, 0.91f)); // Never see-through.
        return seen >= 0;
    };
    SetEnd(flat.woods, 100352, 12288);
    CHECK(there(100000, 0.46f) && there(112100, 0.46f));
    CHECK(!there(112200, 1) && !there(200000, 1));
    SetEnd(flat.woods, 100352, 12288, 4000);
    CHECK(there(108000, 0.46f) && !there(108000, 0.44f));
    CHECK(there(110100, 0.75f) && !there(110100, 0.7f)); // Halfway: 0.725.
    CHECK(there(112000, 1) && !there(112000, 0.95f) && !there(112200, 1));
}

TEST_CASE("one tree that is gone leaves the others of its draw")
{
    card::Card* card = Here();
    if (!card)
        return;
    Flat flat(true);
    SetEnd(flat.woods, 1000, 0);
    flat.trees = {{{0, 2000, 0}, 1, 1}, {{0, 900, 0}, 1, 0.5f}, {{0, 3000, 0}, 1, 1}};
    CHECK(Near(Seen(*card, flat), 0.5f));
}

TEST_CASE("fog lies over a flat tree by the distance and not the depth")
{
    card::Card* card = Here();
    if (!card)
        return;
    for (const bool far : {false, true})
    {
        Flat flat(far);
        SetFog(flat.light, 1000, 5000);
        flat.light.fog[2] = 1;
        flat.light.sun[0] = 1 / (far ? 0.91f : 0.85f);
        flat.dot = {1, 0, 0, 1};
        for (auto& row : flat.numbers.toScreen)
            for (float& number : row)
                number *= 2000;
        const float share = (2000 * std::sqrt(3.0f) - 1000) / 4000; // At every corner alike.
        CHECK(Near(Seen(*card, flat), 1 - share, 0, share));
        SetFog(flat.light, 10, 20); // In rain: fog and nothing else, but still there.
        CHECK(Near(Seen(*card, flat), 0, 0, 1));
        flat.dot[3] = 0;
        CHECK(Seen(*card, flat)[0] == -1);
    }
}

TEST_CASE("a program can put its shadow and its light of the sky on a tree card, and far trees take neither")
{
    card::Card* card = Here();
    if (!card)
        return;
    // Left of the middle the opening leaves a quarter of the sun, and takes the sky by how far "up" is up.
    const auto at = [&](bool far, int show, std::size_t x)
    {
        Flat flat(far);
        flat.light.sky[0] = flat.light.sky[1] = flat.light.sky[2] = 0.4f;
        for (Row& row : flat.rows)
            row.facing = {0, 0.6f, 0.8f};
        flat.dot = {0.5f, 0.5f, 0.5f, 1};
        flat.opened = "opened" + std::to_string(show) + "_";
        return Seen(*card, flat, x);
    };
    const float sun = 0.85f * 0.8f;
    CHECK(Near(at(false, 0, 1), 0.5f * (0.32f + 0.25f * sun)));
    CHECK(Near(at(false, 0, 7), 0.5f * (0.4f + sun)));
    CHECK(Near(at(false, 1, 1), 0.25f * sun) && Near(at(false, 2, 1), 0.32f + 0.25f * sun));
    CHECK(Near(at(false, 3, 1), sun) && Near(at(false, 5, 1), 0.25f, 1, 0));
    for (const std::size_t x : {std::size_t{1}, std::size_t{7}})
    {
        CHECK(Near(at(true, 0, x), 0.5f * (0.4f + 0.91f)));
        CHECK(Near(at(true, 1, x), 0.91f) && Near(at(true, 2, x), 1.31f));
        CHECK(Near(at(true, 3, x), -1) && Near(at(true, 5, x), 1, 1, 0)); // It is never asked.
    }
}
