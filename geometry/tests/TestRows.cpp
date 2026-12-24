#include "Check.h"

#include "septim/geometry/Rows.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <thread>
#include <vector>

using namespace septim::geometry;

namespace
{

struct Dice
{
    std::uint64_t state;
    std::uint32_t Roll(std::uint32_t sides)
    {
        state = state * 6364136223846793005u + 1442695040888963407u;
        return static_cast<std::uint32_t>(state >> 33) % sides;
    }
    std::uint32_t Bits() { return Roll(0x10000) << 16 | Roll(0x10000); }
};

constexpr int LISTS = static_cast<int>(Value::Bones); // All lists of floats.

// A mesh with lists of its own, and a part of it. The floats have any bits, also those that are no number.
struct Cloth
{
    Mesh mesh;
    BodyPart part;
    std::vector<float> lists[LISTS];
    std::uint8_t widths[LISTS] = {};
    std::vector<std::uint16_t> vertices, numbers, partNumbers;
    std::vector<std::uint8_t> bones;

    Cloth(Dice& dice, std::uint32_t count, int missing)
    {
        const auto fill = [&](int list, std::uint32_t rows)
        {
            widths[list] = static_cast<std::uint8_t>(1 + dice.Roll(4));
            lists[list].resize(std::size_t{rows} * widths[list]);
            for (float& number : lists[list])
            {
                const std::uint32_t bits = dice.Bits();
                std::memcpy(&number, &bits, 4);
            }
            return Floats{lists[list].data(), lists[list].size(), widths[list]};
        };
        mesh.vertices = count;
        mesh.inUse = count - dice.Roll(count / 3 + 1);
        Floats* const all[] = {&mesh.place, &mesh.normal, &mesh.tangent, &mesh.bitangent, &mesh.colour};
        for (int i = 0; i < static_cast<int>(Value::Weights); ++i)
        {
            if (missing != 0 && dice.Roll(static_cast<std::uint32_t>(missing)) == 0)
                continue;
            Floats& list = i < 5 ? *all[i] : i < 13 ? mesh.pictures[i - 5] : mesh.extras[i - 13];
            list = fill(i, count);
        }
        for (std::uint32_t i = 0; i < 3 * count; ++i)
            numbers.push_back(static_cast<std::uint16_t>(dice.Roll(count)));
        mesh.triangles = {numbers.data(), numbers.size(), false};

        part.vertexCount = 1 + dice.Roll(count);
        for (std::uint32_t i = 0; i < part.vertexCount; ++i)
        {
            vertices.push_back(static_cast<std::uint16_t>(dice.Roll(count)));
            partNumbers.push_back(static_cast<std::uint16_t>(dice.Roll(part.vertexCount)));
        }
        part.vertices = vertices.data();
        part.weights = fill(static_cast<int>(Value::Weights), part.vertexCount);
        part.boneCount = 1 + dice.Roll(256);
        part.bonesWidth = static_cast<std::uint8_t>(1 + dice.Roll(4));
        part.boneNumbers = std::size_t{part.vertexCount} * part.bonesWidth;
        for (std::size_t i = 0; i < part.boneNumbers; ++i)
            bones.push_back(static_cast<std::uint8_t>(dice.Roll(part.boneCount)));
        part.bones = bones.data();
        part.triangles = {partNumbers.data(), partNumbers.size(), true};
    }
};

// The bytes of one value of one row, worked out in the plainest way.
std::vector<std::uint8_t> Expected(const Cloth& made, bool inPart, const Layout::Placed& e, std::uint32_t row)
{
    std::vector<std::uint8_t> bytes(SizeOf(e.form), 0);
    const std::uint32_t vertex = inPart ? made.vertices[row] : row;
    if (e.value == Value::Bones)
    {
        for (std::uint32_t i = 0; inPart && i < made.part.bonesWidth; ++i)
            bytes[i] = made.bones[std::size_t{row} * made.part.bonesWidth + i];
        return bytes;
    }
    const int list = static_cast<int>(e.value);
    const std::vector<float>& numbers = made.lists[list];
    const bool own = e.value == Value::Weights;
    const bool has = !numbers.empty() && (!own || inPart);
    for (std::uint32_t i = 0; i < bytes.size() / 4; ++i)
    {
        float number = !has && e.value == Value::Colour ? 1.0f : 0.0f;
        if (has && i < made.widths[list])
            std::memcpy(&number, &numbers[std::size_t{own ? row : vertex} * made.widths[list] + i], 4);
        std::memcpy(&bytes[std::size_t{i} * 4], &number, 4);
    }
    return bytes;
}

struct Simple
{
    std::vector<float> place = std::vector<float>(12, 1.0f), colour = std::vector<float>(16, 0.5f);
    std::vector<std::uint16_t> numbers = {0, 1, 2, 3}, vertices = {3, 1, 0};
    std::vector<std::uint16_t> partNumbers = {0, 1, 2};
    std::vector<float> weights = std::vector<float>(12, 0.25f);
    std::vector<std::uint8_t> bones = std::vector<std::uint8_t>(12, 5);
    Mesh mesh;
    BodyPart part;

    Simple()
    {
        mesh.vertices = mesh.inUse = 4;
        mesh.place = {place.data(), place.size(), 3};
        mesh.colour = {colour.data(), colour.size(), 4};
        mesh.triangles = {numbers.data(), numbers.size(), true};
        part.vertices = vertices.data();
        part.vertexCount = 3;
        part.weights = {weights.data(), weights.size(), 4};
        part.bones = bones.data();
        part.boneNumbers = bones.size();
        part.bonesWidth = 4;
        part.boneCount = 6;
        part.triangles = {partNumbers.data(), partNumbers.size(), false};
    }
};

} // namespace

TEST_CASE("rows: every layout, random meshes, whole and in pieces")
{
    Dice dice{1};
    bool right = true, untouched = true;
    for (int l = 0; l < static_cast<int>(GameLayout::Count); ++l)
    {
        const Layout layout = LayoutOf(static_cast<GameLayout>(l));
        for (int turn = 0; turn < 60; ++turn)
        {
            const Cloth made(dice, 1 + dice.Roll(turn == 0 ? 3000 : 60), turn % 3 == 0 ? 0 : 4);
            const bool inPart = turn % 2 == 1;
            const BodyPart* part = inPart ? &made.part : nullptr;
            const std::uint32_t rows = RowCount(made.mesh, part);
            RowsWanted wanted;
            if (turn % 5 >= 3)
            {
                wanted.first = dice.Roll(rows + 2);
                wanted.count = dice.Roll(rows + 2);
            }
            if (turn % 4 == 2)
                wanted.groups = dice.Roll(64);
            const std::uint32_t first = std::min(wanted.first, rows);
            const std::uint32_t count = std::min(wanted.count, rows - first);
            const std::size_t size = std::size_t{count} * layout.RowSize();
            std::vector<std::uint8_t> out(size + 16, 0xCD);
            std::string error;
            if (!CHECK(WriteRows(made.mesh, part, layout, wanted, out.data(), size, error)))
                std::printf("  %s\n", error.c_str());
            for (std::uint32_t row = 0; row < count; ++row)
            {
                for (const Layout::Placed& e : layout)
                {
                    static const Groups GROUPS[] = {PLACES, NORMALS, NORMALS, NORMALS, COLOURS};
                    const int v = static_cast<int>(e.value);
                    const bool now = v < 5    ? (wanted.groups & GROUPS[v]) != 0
                                     : v < 13 ? (wanted.groups & PICTURES) != 0
                                     : v < 17 ? (wanted.groups & EXTRAS) != 0
                                              : wanted.groups == EVERYTHING;
                    const std::uint8_t* got = &out[std::size_t{row} * layout.RowSize() + e.offset];
                    std::vector<std::uint8_t> expected(SizeOf(e.form), 0xCD);
                    if (now)
                        expected = Expected(made, inPart, e, first + row);
                    right = right && std::memcmp(got, expected.data(), expected.size()) == 0;
                }
            }
            for (std::size_t i = size; i < out.size(); ++i)
                untouched = untouched && out[i] == 0xCD;
        }
    }
    CHECK(right);
    CHECK(untouched);
}

TEST_CASE("rows: damaged meshes give an error and no rows")
{
    const Layout layout = LayoutOf(GameLayout::CommonOnBody);
    const auto refused = [&](const Simple& s, bool inPart, const char* why)
    {
        std::vector<std::uint8_t> out(4 * 88, 0xCD);
        std::string error;
        const bool written =
            WriteRows(s.mesh, inPart ? &s.part : nullptr, layout, RowsWanted(), out.data(), out.size(), error);
        const bool clean = out == std::vector<std::uint8_t>(4 * 88, 0xCD);
        if (!CHECK(!written && clean && error.find(why) != std::string::npos))
            std::printf("  \"%s\" and not \"%s\"\n", error.c_str(), why);
    };
    const auto change = [&](bool inPart, const char* why, auto how)
    {
        Simple s;
        how(s);
        refused(s, inPart, why);
    };
    {
        const Simple good;
        std::vector<std::uint8_t> out(4 * 88);
        std::string error;
        CHECK(WriteRows(good.mesh, nullptr, layout, RowsWanted(), out.data(), out.size(), error));
        CHECK(WriteRows(good.mesh, &good.part, layout, RowsWanted(), out.data(), 3 * 88, error));
        CHECK(!WriteRows(good.mesh, &good.part, layout, RowsWanted(), out.data(), 3 * 88 - 1, error));
        CHECK(error == "no room for so many rows");
    }
    change(false, "too many vertices", [](Simple& s) { s.mesh.vertices = 65536; });
    change(true, "too many vertices", [](Simple& s) { s.part.vertexCount = 65536; });
    change(false, "more vertices in use", [](Simple& s) { s.mesh.inUse = 5; });
    change(false, "fewer places than", [](Simple& s) { s.mesh.place.size = 11; });
    change(false, "fewer colours than", [](Simple& s) { s.mesh.colour.size = 15; });
    change(true, "fewer colours than", [](Simple& s) { s.mesh.colour.size = 15; });
    change(false, "the places have no numbers", [](Simple& s) { s.mesh.place.width = 0; });
    change(false, "the places have no numbers", [](Simple& s) { s.mesh.place.width = 5; });
    change(false, "a triangle with a vertex", [](Simple& s) { s.numbers[2] = 4; });
    change(false, "a triangle that is not whole", [](Simple& s) { s.mesh.triangles.strip = false; });
    change(false, "triangles without numbers", [](Simple& s) { s.mesh.triangles.numbers = nullptr; });
    change(true, "a triangle with a vertex", [](Simple& s) { s.partNumbers[0] = 3; });
    change(true, "a part without vertices", [](Simple& s) { s.part.vertices = nullptr; });
    change(true, "a part with a vertex", [](Simple& s) { s.vertices[2] = 4; });
    change(true, "fewer weights than", [](Simple& s) { s.part.weights.size = 11; });
    change(true, "fewer bone numbers than", [](Simple& s) { s.part.boneNumbers = 11; });
    change(true, "the bone numbers have", [](Simple& s) { s.part.bonesWidth = 0; });
    change(true, "the bone numbers have", [](Simple& s) { s.part.bonesWidth = 5; });
    change(true, "a bone that does not exist", [](Simple& s) { s.bones[11] = 6; });
}

TEST_CASE("rows: a bone that does not exist, without a weight")
{
    const Layout layout = LayoutOf(GameLayout::DecalOnBody); // Weights at 12, bone numbers at 24.
    std::string error;
    std::vector<std::uint8_t> out(3 * 40);
    const auto write = [&](const Simple& s)
    { return WriteRows(s.mesh, &s.part, layout, RowsWanted(), out.data(), out.size(), error); };
    for (std::size_t place = 0; place < 12; ++place)
    {
        for (int bone : {6, 7, 255})
        {
            Simple s;
            s.bones[place] = static_cast<std::uint8_t>(bone);
            CHECK(!write(s));
            s.weights[place] = -0.0f;
            REQUIRE(write(s));
            for (std::size_t i = 0; i < 12; ++i)
                CHECK_EQ(static_cast<int>(out[i / 4 * 40 + 24 + i % 4]), i == place ? 0 : 5);
            // The weight of another bone of the same vertex does not count, and what is no number is a weight.
            s.weights[place] = 0.25f;
            s.weights[place ^ 1] = 0;
            CHECK(!write(s));
            s.weights[place] = std::nanf("");
            CHECK(!write(s));
        }
    }
    // Without weights, or with fewer than bones, nothing says that it is 0.
    Simple s;
    s.bones[3] = 6;
    s.part.weights = {s.weights.data(), 9, 3};
    CHECK(!write(s));
    s.part.weights = {};
    CHECK(!write(s));
}

TEST_CASE("rows: the most vertices a mesh can have")
{
    std::vector<float> place(3 * 65535);
    place.back() = 7;
    std::vector<std::uint16_t> numbers = {0, 1, 65534};
    Mesh mesh;
    mesh.vertices = mesh.inUse = 65535;
    mesh.place = {place.data(), place.size(), 3};
    mesh.triangles = {numbers.data(), numbers.size(), false};
    const Layout layout = LayoutOf(GameLayout::Decal);
    std::vector<std::uint8_t> out(std::size_t{65535} * 24);
    std::string error;
    CHECK(WriteRows(mesh, nullptr, layout, RowsWanted(), out.data(), out.size(), error));
    float last = 0;
    std::memcpy(&last, &out[out.size() - 16], 4);
    CHECK_EQ(last, 7.0f);
    numbers[0] = 65535;
    CHECK(!Check(mesh, nullptr, error));
}

TEST_CASE("rows: colours in four bytes")
{
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    std::vector<float> colours = {0, 0.5f, 1, nan, inf, -inf, -0.0f, 1.0f / 255, 0.00196f, 0.00197f, 0.998f, 0.9981f};
    std::vector<float> places(9);
    Mesh mesh;
    mesh.vertices = mesh.inUse = 3;
    mesh.place = {places.data(), places.size(), 3};
    mesh.colour = {colours.data(), colours.size(), 4};
    const Layout layout = LayoutWithout(mesh);
    CHECK_EQ(layout.RowSize(), 24u);
    std::vector<std::uint8_t> out(72);
    std::string error;
    CHECK(WriteRows(mesh, nullptr, layout, RowsWanted(), out.data(), out.size(), error));
    // Blue, green, red, alpha.
    const std::uint8_t expected[3][4] = {{255, 128, 0, 0}, {0, 0, 255, 1}, {254, 1, 0, 255}};
    for (std::size_t i = 0; i < 3; ++i)
        CHECK(std::memcmp(&out[i * 24 + 12], expected[i], 4) == 0);
}

TEST_CASE("rows: smaller layouts")
{
    const Layout common = LayoutOf(GameLayout::Common), body = LayoutOf(GameLayout::CommonOnBody);
    CHECK_EQ(common.Smaller(3).RowSize(), 36u);
    CHECK_EQ(body.Smaller(3).RowSize(), 44u);
    CHECK_EQ(common.Smaller(0).RowSize(), 52u);
    // The extra list of leaves holds four numbers that are no direction, whatever the caller says.
    CHECK_EQ(LayoutOf(GameLayout::Leaves).Smaller(1).RowSize(), 12u + 4 + 8 + 16);

    Simple s;
    std::vector<float> normals = {1, -1, 0, 0.5f, -0.5f, 2, 0, 0, 1, -7, 0.25f, std::nanf("")};
    s.mesh.normal = {normals.data(), normals.size(), 3};
    s.weights = {1, 0, 0, 0, 0.5f, 0.3f, 0.2f, 0, 0.4f, 0.3f, 0.2f, 0.1f};
    s.part.weights.numbers = s.weights.data();
    const Layout small = body.Smaller(3);
    std::vector<std::uint8_t> out(3 * 44);
    std::string error;
    CHECK(WriteRows(s.mesh, &s.part, small, RowsWanted(), out.data(), out.size(), error));
    const std::uint8_t weights[3][4] = {{255, 0, 0, 0}, {128, 77, 51, 0}, {102, 77, 51, 0}};
    const int directions[3][4] = {{-127, 32, 0, 0}, {64, -64, 127, 0}, {127, -127, 0, 0}};
    for (std::size_t i = 0; i < 3; ++i)
    {
        CHECK(std::memcmp(&out[i * 44 + 12], weights[i], 4) == 0);
        for (std::size_t j = 0; j < 4; ++j)
            CHECK_EQ(static_cast<int>(static_cast<std::int8_t>(out[i * 44 + 20 + j])), directions[i][j]);
    }
}

TEST_CASE("layouts: what cannot be, and what serves what")
{
    std::string error;
    const auto make = [&error](std::initializer_list<Element> e) { return Layout::Make(e.begin(), e.size(), error); };
    CHECK(!make({}));
    CHECK(!make({{Value::Place, Form::Float3}, {Value::Place, Form::Float3}}));
    CHECK(error == "value 1 stands in the layout twice");
    CHECK(!make({{Value::Weights, Form::Float4}}));
    CHECK(!make({{Value::Bones, Form::Float4}}));
    CHECK(!make({{Value::Place, Form::Numbers4}}));
    CHECK(!make({{Value::Place, Form::Colour4}}));
    CHECK(!make({{Value::Picture0, Form::Direction4}}));
    CHECK(!make({{Value::Count, Form::Float1}}));
    CHECK(!make({{Value::Place, Form::Count}}));
    const std::vector<Element> many(30, {Value::Place, Form::Float3});
    CHECK(!Layout::Make(many.data(), many.size(), error));

    // Land is also drawn with layouts that hold only its first values.
    const Layout land = LayoutOf(GameLayout::Land), common = LayoutOf(GameLayout::Common);
    CHECK(land.Serves(common));
    CHECK(land.Serves(land));
    CHECK(land.Serves(LayoutOf(GameLayout::Decal)));
    CHECK(!common.Serves(land));
    CHECK(!land.Serves(LayoutOf(GameLayout::Plain))); // The picture's place stands elsewhere.
    CHECK(!land.Serves(LayoutOf(GameLayout::DecalOnBody)));
    CHECK(LayoutOf(GameLayout::Fronds).Serves(LayoutOf(GameLayout::Grouped))); // One float of four.
    CHECK(!LayoutOf(GameLayout::Grouped).Serves(LayoutOf(GameLayout::Fronds)));
    CHECK(!common.Smaller(3).Serves(common));
    CHECK(land == land && land != common);
}

TEST_CASE("rows: what to make again")
{
    Simple s;
    const Layout layout = LayoutOf(GameLayout::Common);
    const auto what = [&](const Made* made, Changes changes, Groups changed)
    { return WhatToMake(made, s.mesh, nullptr, layout, changes, changed); };
    for (Changes changes : {Changes::Never, Changes::NowAndThen, Changes::EveryFrame})
    {
        const ToMake first = what(nullptr, changes, NOTHING);
        CHECK(first.anew && first.groups == EVERYTHING);
    }
    const Made made{layout, 4, 4};
    CHECK_EQ(what(&made, Changes::Never, COLOURS).groups, NOTHING);
    CHECK_EQ(what(&made, Changes::NowAndThen, NOTHING).groups, NOTHING);
    CHECK_EQ(what(&made, Changes::NowAndThen, COLOURS | PLACES).groups, COLOURS | PLACES);
    CHECK_EQ(what(&made, Changes::EveryFrame, NOTHING).groups, EVERYTHING);
    CHECK(!what(&made, Changes::EveryFrame, NOTHING).anew);
    // Fewer in use: what is there stays good.
    s.mesh.inUse = 2;
    CHECK_EQ(what(&made, Changes::Never, NOTHING).groups, NOTHING);
    s.mesh.inUse = 4;
    for (const Made& old : {Made{layout, 3, 4}, {layout, 4, 3},
                                              {LayoutOf(GameLayout::Land), 4, 4}})
    {
        const ToMake again = what(&old, Changes::Never, NOTHING);
        CHECK(again.anew && again.groups == EVERYTHING);
    }
}

TEST_CASE("rows: what to draw")
{
    Simple s;
    Draw draw = WhatToDraw(s.mesh, nullptr, 100, 50);
    CHECK(draw.strip && draw.firstRow == 100 && draw.firstNumber == 50 && draw.numberCount == 4);
    draw = WhatToDraw(s.mesh, &s.part, 7, 8);
    CHECK(!draw.strip && draw.firstRow == 7 && draw.firstNumber == 8 && draw.numberCount == 3);
    s.mesh.inUse = 0;
    CHECK_EQ(WhatToDraw(s.mesh, nullptr, 0, 0).numberCount, 0u);
    std::string error;
    CHECK(WriteRows(s.mesh, nullptr, LayoutOf(GameLayout::Common), RowsWanted(), nullptr, 0, error));
    s.mesh.inUse = 4;
    s.mesh.triangles.size = 2;
    CHECK_EQ(WhatToDraw(s.mesh, nullptr, 0, 0).numberCount, 0u);
}

TEST_CASE("rows: many threads, and how fast")
{
    Dice dice{9};
    const Cloth made(dice, 20000, 0);
    const Layout layout = LayoutOf(GameLayout::CommonOnBody);
    const std::size_t size = std::size_t{RowCount(made.mesh, &made.part)} * layout.RowSize();
    std::string error;
    std::vector<std::uint8_t> one(size);
    REQUIRE(WriteRows(made.mesh, &made.part, layout, RowsWanted(), one.data(), size, error));
    std::vector<std::vector<std::uint8_t>> results(4, std::vector<std::uint8_t>(size));
    std::vector<std::thread> threads;
    for (auto& result : results)
    {
        threads.emplace_back(
            [&made, &layout, &result, size]
            {
                std::string mine;
                for (int i = 0; i < 20; ++i)
                    WriteRows(made.mesh, &made.part, layout, RowsWanted(), result.data(), size, mine);
            });
    }
    for (std::thread& thread : threads)
        thread.join();
    for (const auto& result : results)
        CHECK(result == one);

    // Only told: how busy the computer is says nothing about the code.
    for (const GameLayout l : {GameLayout::Common, GameLayout::CommonOnBody, GameLayout::Plain})
    {
        const Layout rows = LayoutOf(l);
        const BodyPart* part = l == GameLayout::CommonOnBody ? &made.part : nullptr;
        std::vector<std::uint8_t> out(std::size_t{RowCount(made.mesh, part)} * rows.RowSize());
        double best = 1e9;
        for (int i = 0; i < 20; ++i)
        {
            const auto start = std::chrono::steady_clock::now();
            WriteRows(made.mesh, part, rows, RowsWanted(), out.data(), out.size(), error);
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
        }
        std::printf("  rows of %u bytes: %.1f GB per second\n", rows.RowSize(), static_cast<double>(out.size()) / best / 1e9);
    }
}
