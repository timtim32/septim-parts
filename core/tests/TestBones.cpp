// How bones carry corners: the 17 cases of core/BONES.md by their numbers, and what follows from its rules.
#include "Check.h"

#include "septim/common/Frame.h"
#include "septim/core/Bones.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <random>
#include <vector>

using namespace septim::core;

static_assert(MOST_PIECE_BONES == septim::common::MOST_BONES && sizeof(BoneRows) == septim::common::BONE_BYTES, "");

namespace
{
const Matrix NO_TURN = Identity();
const Matrix TURNED{{{0, -1, 0}, {1, 0, 0}, {0, 0, 1}}}; // x to y.
const Matrix TIPPED{{{1, 0, 0}, {0, 0, -1}, {0, 1, 0}}}; // y to z.
const Matrix HALF_ROUND{{{-1, 0, 0}, {0, -1, 0}, {0, 0, 1}}};
const Placement NOWHERE{NO_TURN, {0, 0, 0}, 1};
constexpr float ENDLESS = std::numeric_limits<float>::infinity(), NO_NUMBER = std::numeric_limits<float>::quiet_NaN();
constexpr float MARK = 77;

Placement Moved(float x, float y, float z) { return {NO_TURN, {x, y, z}, 1}; }

bool Near(float a, float b, float limit = 1e-5f) { return std::fabs(a - b) <= limit; }
bool Near(const Point3& a, const Point3& b, float limit = 1e-5f)
{
    return Near(a.x, b.x, limit) && Near(a.y, b.y, limit) && Near(a.z, b.z, limit);
}
bool Near(const BoneRows& a, const BoneRows& b, float limit = 1e-5f)
{
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 4; ++c)
            if (!Near(a.m[r][c], b.m[r][c], limit))
                return false;
    return true;
}

BoneRows Marked()
{
    BoneRows r;
    for (auto& row : r.m)
        for (float& v : row)
            v = MARK;
    return r;
}

// One bone that is the whole body and the whole piece.
BoneRows One(const Placement& stands, const Placement& fixed, const Placement& into = NOWHERE)
{
    BoneRows out = Marked();
    const std::uint16_t list = 0;
    CHECK(RowsOfBones({&stands, 1, &fixed, 1}, into, &list, 1, &out, 1) == nullptr);
    return out;
}

std::vector<BoneRows> Standing(const std::vector<Placement>& bones)
{
    std::vector<BoneRows> r;
    for (const Placement& b : bones)
        r.push_back(One(b, NOWHERE));
    return r;
}

// One corner whose place and facing are the same three numbers.
struct Carried
{
    Point3 place{MARK, MARK, MARK}, facing{MARK, MARK, MARK};
    const char* wrong = nullptr;
};
Carried Carry(const std::vector<BoneRows>& rows, const std::vector<float>& weights,
              const std::vector<std::uint8_t>& bones, const Point3& corner)
{
    Skin skin;
    skin.places = skin.facings = &corner;
    skin.meshCorners = skin.corners = 1;
    skin.weights = weights.data();
    skin.weightsWidth = static_cast<std::uint32_t>(weights.size());
    skin.bones = bones.data();
    Carried c;
    c.wrong =
        CarryCorners(rows.data(), static_cast<std::uint32_t>(rows.size()), skin, nullptr, 0, &c.place, &c.facing, 1);
    return c;
}

struct Chance
{
    std::mt19937 random;
    explicit Chance(std::uint32_t seed) : random(seed) {}
    float Between(float low, float high)
    {
        return low + (high - low) * (static_cast<float>(random() >> 8) / 16777216.0f);
    }
    Point3 Point(float size) { return {Between(-size, size), Between(-size, size), Between(-size, size)}; }
    Placement Place(float size)
    {
        return {FromAnglesXYZ(Between(-3, 3), Between(-3, 3), Between(-3, 3)), Point(size), Between(0.8f, 1.1f)};
    }
};

// The sum of common/shaders/bones.glsl, line by line.
struct Four
{
    float v[4];
};
float Dot(const Four& a, const Four& b)
{
    return a.v[0] * b.v[0] + a.v[1] * b.v[1] + a.v[2] * b.v[2] + a.v[3] * b.v[3];
}
Point3 AsOnTheCard(const std::vector<float>& rows, const float* weights, const std::uint8_t* bones,
                   const Point3& corner)
{
    const float pull[4] = {weights[0], weights[1], weights[2], 1.0f - weights[0] - weights[1] - weights[2]};
    Four pose[3] = {};
    for (int i = 0; i < 4; ++i)
        for (std::size_t r = 0; r < 3; ++r)
            for (std::size_t c = 0; c < 4; ++c)
                pose[r].v[c] += pull[i] * rows[(3u * bones[i] + r) * 4 + c];
    const Four from{{corner.x, corner.y, corner.z, 1}};
    return {Dot(pose[0], from), Dot(pose[1], from), Dot(pose[2], from)};
}
} // namespace

TEST_CASE("bones, cases 1 to 5: the fixed placement hangs under the bone, seen from the asked space")
{
    const Placement fixed = Moved(1, 2, 3);
    CHECK(Near(One(Moved(10, 20, 30), fixed), {{{1, 0, 0, 11}, {0, 1, 0, 22}, {0, 0, 1, 33}}}));
    CHECK(Near(One({TURNED, {10, 20, 30}, 1}, fixed), {{{0, -1, 0, 8}, {1, 0, 0, 21}, {0, 0, 1, 33}}}));
    CHECK(Near(One({TURNED, {10, 20, 30}, 1.1f}, {TIPPED, {1, 2, 3}, 1}),
               {{{0, 0, 1.1f, 7.8f}, {1.1f, 0, 0, 21.1f}, {0, 1.1f, 0, 33.3f}}}));
    CHECK(Near(One(Moved(100010.25f, -49980.5f, 8030.125f), fixed, Moved(100000, -50000, 8000)),
               {{{1, 0, 0, 11.25f}, {0, 1, 0, 21.5f}, {0, 0, 1, 33.125f}}}, 0));
    CHECK(Near(One({TURNED, {10, 24, 30}, 2}, NOWHERE, {TURNED, {10, 20, 30}, 2}),
               {{{1, 0, 0, 2}, {0, 1, 0, 0}, {0, 0, 1, 0}}}));
}

TEST_CASE("bones, case 6: the origin is taken off first, so nothing is rounded away far out in the world")
{
    const BoneRows r = One(Moved(100010.25f, 0, 0), Moved(0.0123f, 0, 0), Moved(100000, 0, 0));
    CHECK(Near(r.m[0][3], 10.2623f));
    CHECK(!Near(r.m[0][3], 10.265625f, 0.003f)); // What comes out when it goes off last.
}

TEST_CASE("bones, case 7: the bones come in the order of the piece, and nothing is written behind them")
{
    const std::vector<Placement> stands{Moved(0, 0, 0), Moved(100, 0, 0), Moved(200, 0, 0)}, fixed(3, NOWHERE);
    const std::uint16_t list[] = {2, 0};
    BoneRows out[3] = {Marked(), Marked(), Marked()};
    CHECK(RowsOfBones({stands.data(), 3, fixed.data(), 3}, NOWHERE, list, 2, out, 2) == nullptr);
    CHECK(out[0].m[0][3] == 200 && out[1].m[0][3] == 0);
    const BoneRows marked = Marked();
    CHECK(std::memcmp(&out[2], &marked, sizeof(marked)) == 0);
}

TEST_CASE("bones, cases 8 to 11 and 15: a corner is the weighted middle of where its bones put it")
{
    const std::vector<BoneRows> third{One({TURNED, {10, 20, 30}, 1.1f}, {TIPPED, {1, 2, 3}, 1})};
    CHECK(Near(Carry(third, {1, 0, 0}, {0, 0, 0, 0}, {1, 2, 3}).place, {11.1f, 22.2f, 35.5f}));
    const std::vector<BoneRows> two = Standing({NOWHERE, {TURNED, {0, 0, 10}, 1}});
    CHECK(Near(Carry(two, {0.5f, 0.5f, 0}, {0, 1, 0, 0}, {2, 0, 0}).place, {1, 1, 5}));
    CHECK(Near(Carry(two, {0.5f, 0.5f, 0}, {0, 1, 0, 0}, {1, 0, 0}).facing, {0.707107f, 0.707107f, 0}));
    const std::vector<BoneRows> four = Standing({NOWHERE, Moved(10, 0, 0), Moved(20, 0, 0), Moved(30, 0, 0)});
    const Carried three = Carry(four, {0.5f, 0.3f, 0.15f}, {0, 1, 2, 3}, {1, 1, 1});
    CHECK(Near(three.place, {8.5f, 1, 1}));
    // A fourth weight in the list is not read.
    const Carried more = Carry(four, {0.5f, 0.3f, 0.15f, 0.9f}, {0, 1, 2, 3}, {1, 1, 1});
    CHECK(more.place == three.place && more.facing == three.facing);
    CHECK(Carry(four, {0.5f, 0.3f, 0.15f, NO_NUMBER}, {0, 1, 2, 3}, {1, 1, 1}).place == three.place);
}

TEST_CASE("bones, case 12: the fourth weight may fall a hair below 0, and still counts")
{
    const std::vector<BoneRows> four = Standing({NOWHERE, Moved(10, 0, 0), Moved(20, 0, 0), Moved(30, 0, 0)});
    CHECK(Near(Carry(four, {0.5f, 0.5f, 1.0f / 1024}, {0, 1, 2, 3}, {1, 1, 1}).place, {5.990234f, 1, 1}));
}

TEST_CASE("bones, cases 13 and 14: a facing that comes to nothing is 0, and a larger bone counts for more")
{
    const std::vector<BoneRows> against = Standing({NOWHERE, {HALF_ROUND, {0, 0, 0}, 1}});
    CHECK(Carry(against, {0.5f, 0.5f, 0}, {0, 1, 0, 0}, {1, 0, 0}).facing == (Point3{0, 0, 0}));
    const std::vector<BoneRows> larger = Standing({NOWHERE, {TURNED, {0, 0, 0}, 3}});
    CHECK(Near(Carry(larger, {0.5f, 0.5f, 0}, {0, 1, 0, 0}, {1, 0, 0}).facing, {0.316228f, 0.948683f, 0}));
}

TEST_CASE("bones, case 16: a bone number that the piece does not have is refused, unless its own weight is 0")
{
    const std::vector<BoneRows> four = Standing({NOWHERE, NOWHERE, NOWHERE, NOWHERE});
    for (std::size_t k = 0; k < 4; ++k)
    {
        std::vector<std::uint8_t> bones{0, 1, 2, 3};
        bones[k] = 200;
        const Carried bad = Carry(four, {0.25f, 0.25f, 0.25f}, bones, {1, 2, 3});
        CHECK(bad.wrong != nullptr && bad.place.x == MARK && bad.facing.x == MARK);
        std::vector<float> weights{0.5f, 0.25f, 0.25f};
        if (k < 3)
        {
            weights = {0.25f, 0.25f, 0.25f};
            weights[k] = 0;
        }
        const Carried good = Carry(four, weights, bones, {1, 2, 3});
        CHECK(good.wrong == nullptr && std::isfinite(good.place.x));
    }
    CHECK(Carry(four, {1, 0, 0}, {4, 0, 0, 0}, {1, 2, 3}).wrong != nullptr);
}

TEST_CASE("bones, case 16: a number that is endless or none is refused wherever it stands, and nothing is written")
{
    const auto number = [](Placement& p, int k) -> float& {
        return k < 9 ? p.turn.m[k / 3][k % 3] : k == 9 ? p.move.x : k == 10 ? p.move.y : k == 11 ? p.move.z : p.size;
    };
    const std::uint16_t list[] = {0, 1};
    const BoneRows marked = Marked();
    for (const float bad : {ENDLESS, -ENDLESS, NO_NUMBER})
        for (int k = 0; k < 13; ++k)
            for (int where = 0; where < 3; ++where)
            {
                std::vector<Placement> stands(3, NOWHERE), fixed(3, NOWHERE);
                Placement into = NOWHERE;
                number(where == 0 ? stands[1] : where == 1 ? fixed[1] : into, k) = bad;
                BoneRows out[2] = {marked, marked};
                CHECK(RowsOfBones({stands.data(), 3, fixed.data(), 3}, into, list, 2, out, 2) != nullptr);
                CHECK(std::memcmp(&out[0], &marked, 48) == 0 && std::memcmp(&out[1], &marked, 48) == 0);
            }
    // In a bone that the piece does not use it does not matter.
    std::vector<Placement> stands(3, NOWHERE), fixed(3, NOWHERE);
    stands[2].size = NO_NUMBER;
    BoneRows out[2];
    CHECK(RowsOfBones({stands.data(), 3, fixed.data(), 3}, NOWHERE, list, 2, out, 2) == nullptr);
    // Weights, places and rows too, and what goes beyond the largest float.
    const std::vector<BoneRows> one = Standing({NOWHERE});
    CHECK(Carry(one, {NO_NUMBER, 0, 0}, {0, 0, 0, 0}, {1, 2, 3}).wrong != nullptr);
    CHECK(Carry(one, {ENDLESS, 0, 0}, {0, 0, 0, 0}, {1, 2, 3}).wrong != nullptr);
    CHECK(Carry(one, {1, 0, 0}, {0, 0, 0, 0}, {1, NO_NUMBER, 3}).wrong != nullptr);
    std::vector<BoneRows> broken = one;
    broken[0].m[2][3] = ENDLESS;
    CHECK(Carry(broken, {1, 0, 0}, {0, 0, 0, 0}, {1, 2, 3}).wrong != nullptr);
    stands[1] = Moved(3e38f, 0, 0);
    CHECK(RowsOfBones({stands.data(), 3, fixed.data(), 3}, Moved(-3e38f, 0, 0), list, 2, out, 2) != nullptr);
}

TEST_CASE("bones, case 17: a corner comes where the card puts it, from the same rows")
{
    Chance chance(17);
    for (int body = 0; body < 50; ++body)
    {
        std::vector<Placement> stands, fixed;
        std::vector<std::uint16_t> list;
        for (std::uint16_t i = 0; i < MOST_PIECE_BONES; ++i)
        {
            stands.push_back(chance.Place(100));
            stands.back().move += Point3{100000, -50000, 8000};
            fixed.push_back(chance.Place(100));
            list.push_back(static_cast<std::uint16_t>(MOST_PIECE_BONES - 1 - i));
        }
        std::vector<BoneRows> rows(MOST_PIECE_BONES);
        CHECK(RowsOfBones({stands.data(), MOST_PIECE_BONES, fixed.data(), MOST_PIECE_BONES},
                          Moved(100000, -50000, 8000), list.data(), MOST_PIECE_BONES, rows.data(),
                          rows.size()) == nullptr);
        // Through the memory of a frame, as things and shadows read it.
        std::vector<float> frame(MOST_PIECE_BONES * 12);
        septim::common::Rows memory(frame.data(), frame.size() * 4);
        CHECK(memory.PutBones(&rows[0].m[0][0], MOST_PIECE_BONES) == 0);

        std::vector<Point3> corners;
        std::vector<float> weights;
        std::vector<std::uint8_t> bones;
        for (int i = 0; i < 100; ++i)
        {
            corners.push_back(chance.Point(100));
            float left = 1;
            for (int k = 0; k < 3; ++k)
            {
                weights.push_back(chance.Between(0, left));
                left -= weights.back();
            }
            for (int k = 0; k < 4; ++k)
                bones.push_back(static_cast<std::uint8_t>(chance.random() % MOST_PIECE_BONES));
        }
        Skin skin;
        skin.places = corners.data();
        skin.meshCorners = skin.corners = 100;
        skin.weights = weights.data();
        skin.bones = bones.data();
        std::vector<Point3> places(100);
        CHECK(CarryCorners(rows.data(), MOST_PIECE_BONES, skin, nullptr, 0, places.data(), nullptr, 100) == nullptr);
        for (std::size_t i = 0; i < 100; ++i)
            CHECK(Near(places[i], AsOnTheCard(frame, &weights[3 * i], &bones[4 * i], corners[i]), 0.001f));
    }
}

TEST_CASE("bones: a bone goes where placing twice puts it, and back into any space")
{
    Chance chance(3);
    for (int i = 0; i < 1000; ++i)
    {
        const Placement stands = chance.Place(200), fixed = chance.Place(200), into = chance.Place(200);
        const Point3 corner = chance.Point(100);
        const BoneRows r = One(stands, fixed, into);
        const std::vector<BoneRows> rows{r};
        const Point3 there = into * Carry(rows, {1, 0, 0}, {0, 0, 0, 0}, corner).place;
        CHECK(Near(there, stands * (fixed * corner), 0.002f));
    }
}

TEST_CASE("bones: a list of corners, a piece that has only some corners of its mesh, and what is not asked")
{
    const std::vector<BoneRows> rows = Standing({NOWHERE, Moved(0, 100, 0)});
    std::vector<Point3> places, facings;
    for (int i = 0; i < 6; ++i)
    {
        places.push_back({static_cast<float>(i), 0, 0});
        facings.push_back({0, 0, static_cast<float>(i)});
    }
    const std::uint16_t inMesh[] = {5, 3, 1};
    const float weights[] = {1, 0, 0, 0, 1, 0, 1, 0, 0};
    const std::uint8_t bones[] = {0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0};
    Skin skin;
    skin.places = places.data();
    skin.facings = facings.data();
    skin.meshCorners = 6;
    skin.inMesh = inMesh;
    skin.corners = 3;
    skin.weights = weights;
    skin.bones = bones;
    std::vector<Point3> at(4, {MARK, MARK, MARK}), way = at;
    CHECK(CarryCorners(rows.data(), 2, skin, nullptr, 0, at.data(), way.data(), 3) == nullptr);
    CHECK(at[0] == (Point3{5, 0, 0}) && at[1] == (Point3{3, 100, 0}) && at[2] == (Point3{1, 100, 0}));
    CHECK(way[0] == (Point3{0, 0, 1}) && way[2] == (Point3{0, 0, 1}) && at[3].x == MARK && way[3].x == MARK);

    const std::uint16_t which[] = {2, 0, 2, 1};
    CHECK(CarryCorners(rows.data(), 2, skin, which, 4, at.data(), nullptr, 4) == nullptr);
    CHECK(at[0].x == 1 && at[1].x == 5 && at[2].x == 1 && at[3].x == 3);

    // Everything that is refused leaves the answer alone.
    at.assign(4, {MARK, MARK, MARK});
    way = at;
    const auto refused =
        [&](const Skin& s, const std::uint16_t* list, std::uint32_t count, std::size_t room, std::uint32_t rowCount = 2)
    {
        return CarryCorners(rows.data(), rowCount, s, list, count, at.data(), way.data(), room) != nullptr &&
               at[0].x == MARK && way[0].x == MARK;
    };
    CHECK(refused(skin, nullptr, 0, 2)); // No room.
    CHECK(refused(skin, which, 4, 3));
    const std::uint16_t past[] = {0, 3};
    CHECK(refused(skin, past, 2, 4)); // A corner that is not there.
    CHECK(refused(skin, nullptr, 0, 4, MOST_PIECE_BONES + 1));
    Skin bad = skin;
    bad.meshCorners = 5;
    CHECK(refused(bad, nullptr, 0, 4));
    bad = skin;
    bad.facings = nullptr;
    CHECK(refused(bad, nullptr, 0, 4)); // Facings are asked and there are none.
    bad = skin;
    bad.weightsWidth = 2;
    CHECK(refused(bad, nullptr, 0, 4));
    bad = skin;
    bad.inMesh = nullptr;
    bad.corners = MOST_CORNERS + 1;
    CHECK(refused(bad, nullptr, 0, 100000));
    for (int k = 0; k < 3; ++k)
    {
        bad = skin;
        (k == 0 ? bad.places : bad.facings) = k == 0 ? nullptr : bad.facings;
        if (k == 1)
            bad.weights = nullptr;
        if (k == 2)
            bad.bones = nullptr;
        CHECK(refused(bad, nullptr, 0, 4));
    }
}

TEST_CASE("bones: what is refused, what is good, and that an empty list gives nothing")
{
    const std::vector<Placement> stands(20, NOWHERE), fixed(20, NOWHERE);
    std::vector<std::uint16_t> list(20, 1);
    std::vector<BoneRows> out(20, Marked());
    const auto ask = [&](std::uint32_t bones, std::uint32_t fixedCount, std::uint32_t count, std::size_t room,
                         const Placement& into = NOWHERE) {
        return RowsOfBones({stands.data(), bones, fixed.data(), fixedCount}, into, list.data(), count, out.data(),
                           room);
    };
    CHECK(ask(20, 20, 19, 20) != nullptr); // Too many for one piece.
    CHECK(ask(20, 19, 2, 20) != nullptr);  // Too few fixed placements.
    CHECK(ask(1, 1, 2, 20) != nullptr);    // The body has no bone 1.
    CHECK(ask(20, 20, 2, 1) != nullptr);   // No room.
    CHECK(ask(20, 20, 2, 20, {NO_TURN, {0, 0, 0}, 0}) != nullptr);
    CHECK(ask(20, 20, 2, 20, {NO_TURN, {0, 0, 0}, 1e-45f}) != nullptr); // So small that its way back is endless.
    CHECK(RowsOfBones({nullptr, 3, fixed.data(), 3}, NOWHERE, list.data(), 1, out.data(), 1) != nullptr);
    CHECK(out[0].m[0][0] == MARK);
    CHECK(ask(20, 20, 0, 0) == nullptr);
    CHECK(RowsOfBones(BodyBones(), NOWHERE, nullptr, 0, nullptr, 0) == nullptr);
    CHECK(CarryCorners(nullptr, 0, Skin(), nullptr, 0, nullptr, nullptr, 0) == nullptr);
    CHECK(out[0].m[0][0] == MARK);
    CHECK(ask(20, 20, MOST_PIECE_BONES, MOST_PIECE_BONES) == nullptr);

    // A bone of size 0 brings its corners together in one point.
    const std::vector<BoneRows> point{One({TURNED, {4, 5, 6}, 0}, Moved(1, 2, 3))};
    const Carried c = Carry(point, {1, 0, 0}, {0, 0, 0, 0}, {7, 8, 9});
    CHECK(c.wrong == nullptr && c.place == (Point3{4, 5, 6}) && c.facing == (Point3{0, 0, 0}));
}
