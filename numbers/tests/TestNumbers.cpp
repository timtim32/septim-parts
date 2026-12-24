#include "Check.h"
#include "septim/numbers/Numbers.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <map>
#include <random>

using namespace septim::numbers;

namespace
{
constexpr Stage V = Stage::Vertex, P = Stage::Pixel;

struct Four
{
    float x, y, z, w;
};

std::uint32_t Half(Shaders& s, Stage stage, const std::vector<Read>& reads, Packing packing = Packing::Close)
{
    std::string error;
    return s.Add(stage, reads, packing, error);
}

bool Same(const void* a, const Four& b) { return std::memcmp(a, &b, sizeof(b)) == 0; }

// Register `r` of a draw is exactly this.
bool Holds(const Shaders& s, std::uint32_t half, const Block& b, std::uint32_t r, const Four& f)
{
    const std::uint32_t at = s.PlaceOf(half, r);
    return at != NONE && at + REGISTER_BYTES <= b.bytes && Same(b.data + at, f);
}

bool SetOne(Numbers& n, Stage stage, std::uint32_t name, const Four& f) { return n.Set(stage, name, &f, 1); }

std::uint32_t BytesChanged(const Block& b)
{
    std::uint32_t sum = 0;
    for (std::uint32_t i = 0; i < b.changes; ++i)
        sum += b.changed[i].bytes;
    return sum;
}
} // namespace

TEST_CASE("numbers: a matrix with a row that is not read")
{
    Shaders s;
    const std::uint32_t half =
        Half(s, V, {{"object to screen", 0, 2, 0}, {"object to screen", 3, 1, 3}, {"fog", 23, 1, 0}});
    REQUIRE(half != NONE);
    CHECK_EQ(s.Bytes(half), 64U);
    CHECK_EQ(s.PlaceOf(half, 3), 32U);
    CHECK_EQ(s.PlaceOf(half, 2), NONE);
    Numbers n(s);
    Four m[4] = {{1, 2, 3, 4}, {5, 6, 7, 8}, {9, 10, 11, 12}, {13, 14, 15, 16}};
    const std::uint32_t toScreen = s.Name(V, "object to screen");
    CHECK(n.Set(V, toScreen, m, 4));
    CHECK(SetOne(n, V, s.Name(V, "fog"), {500000, 0, 0, 0}));
    Block b = n.Draw(half);
    REQUIRE(b.data != nullptr);
    CHECK(Holds(s, half, b, 0, m[0]) && Holds(s, half, b, 1, m[1]) && Holds(s, half, b, 3, m[3]));
    CHECK(Holds(s, half, b, 23, {500000, 0, 0, 0}));
    // The first time all is new. Then nothing, also when the row that is not read changes.
    CHECK_EQ(b.changes, 1U);
    CHECK_EQ(BytesChanged(b), 64U);
    m[2].x = 0;
    CHECK(n.Set(V, toScreen, m, 4));
    CHECK_EQ(n.Draw(half).changes, 0U);
    m[3].x = 0;
    CHECK(n.Set(V, toScreen, m, 4));
    b = n.Draw(half);
    REQUIRE(b.changes == 1);
    CHECK(b.changed[0].at == 32 && b.changed[0].bytes == 16);
    CHECK(Holds(s, half, b, 3, m[3]));
}

TEST_CASE("numbers: two halves that name one register differently each get their own")
{
    Shaders s;
    const std::uint32_t most = Half(s, V, {{"fog distances", 23, 1, 0}}), land = Half(s, V, {{"land", 22, 2, 0}});
    Numbers n(s);
    const Four fog{9000, 4000, 0, 0}, ground[2] = {{1, 1, 1, 1}, {2, 2, 2, 2}};
    CHECK(SetOne(n, V, s.Name(V, "fog distances"), fog) && n.Set(V, s.Name(V, "land"), ground, 2));
    for (int i = 0; i < 4; ++i)
    {
        const Block a = n.Draw(most);
        CHECK(Holds(s, most, a, 23, fog));
        CHECK_EQ(a.changes, i == 0 ? 1U : 0U);
        const Block b = n.Draw(land);
        CHECK(Holds(s, land, b, 22, ground[0]) && Holds(s, land, b, 23, ground[1]));
        CHECK_EQ(b.changes, i == 0 ? 1U : 0U);
    }
}

TEST_CASE("numbers: a register without a name holds what was put there last")
{
    Shaders s;
    const std::uint32_t a = Half(s, V, {{"wind", 20, 3, 0}}), b = Half(s, V, {{"", 21, 1, 0}, {"other", 5, 1, 0}}),
                        c = Half(s, V, {{"leaves", 21, 1, 0}}), pixel = Half(s, P, {{"", 21, 1, 0}});
    Numbers n(s);
    const Four wind[3] = {{1, 0, 0, 0}, {2, 0, 0, 0}, {3, 0, 0, 0}}, leaves{7, 7, 7, 7}, zeros{0, 0, 0, 0};
    CHECK(Holds(s, b, n.Draw(b), 21, zeros)); // Nobody has put anything there.
    CHECK(n.Set(V, s.Name(V, "wind"), wind, 3) && SetOne(n, V, s.Name(V, "leaves"), leaves));
    CHECK(Holds(s, b, n.Draw(b), 21, zeros)); // Set, but no half has put it in a register.
    n.Draw(a);
    Block out = n.Draw(b);
    CHECK(Holds(s, b, out, 21, wind[1]));
    CHECK_EQ(BytesChanged(out), 16U);
    n.Draw(c);
    CHECK(Holds(s, b, n.Draw(b), 21, leaves));
    // Nothing is set, and still `a` puts its own number back.
    CHECK_EQ(n.Draw(a).changes, 0U);
    CHECK(Holds(s, b, n.Draw(b), 21, wind[1]));
    CHECK(Holds(s, pixel, n.Draw(pixel), 21, zeros)); // The other stage has registers of its own.
    CHECK(n.SetRegisters(V, 21, &leaves, 1));
    CHECK(Holds(s, b, n.Draw(b), 21, leaves));
}

TEST_CASE("numbers: fewer bones than before leave the others, and more than were set come from the registers")
{
    Shaders s;
    const std::uint32_t half = Half(s, V, {{"bones", 42, 9, 0}});
    Numbers n(s);
    std::vector<Four> bones(9);
    for (std::size_t i = 0; i < bones.size(); ++i)
        bones[i] = {static_cast<float>(i), 1, 2, 3};
    const std::uint32_t name = s.Name(V, "bones");
    CHECK(n.Set(V, name, bones.data(), 3));
    const Four before{4, 4, 4, 4};
    CHECK(n.SetRegisters(V, 47, &before, 1));
    Block b = n.Draw(half);
    CHECK(Holds(s, half, b, 44, bones[2]) && Holds(s, half, b, 47, before) && Holds(s, half, b, 50, {0, 0, 0, 0}));
    CHECK(n.Set(V, name, bones.data(), 9));
    b = n.Draw(half);
    CHECK_EQ(BytesChanged(b), 96U);
    bones[0].x = 50;
    bones[5].x = 60;
    CHECK(n.Set(V, name, bones.data(), 3));
    b = n.Draw(half);
    CHECK_EQ(BytesChanged(b), 16U);
    CHECK(Holds(s, half, b, 42, bones[0]) && Holds(s, half, b, 47, {5, 1, 2, 3}));
    // One row in the middle, and one with a gap below it.
    CHECK(n.Set(V, name, &bones[5], 1, 5));
    CHECK(Holds(s, half, n.Draw(half), 47, bones[5]));
    CHECK(n.Set(V, name, &bones[5], 1, 9));
    CHECK(!n.Set(V, name, &bones[5], 1, 11));
}

TEST_CASE("numbers: the same means the same bits")
{
    Shaders s;
    const std::uint32_t half = Half(s, P, {{"a", 0, 1, 0}, {"b", 1, 1, 0}});
    Numbers n(s);
    const float odd = std::numeric_limits<float>::quiet_NaN();
    const std::uint32_t a = s.Name(P, "a"), b = s.Name(P, "b");
    CHECK(SetOne(n, P, a, {0, 0, 0, 0}) && SetOne(n, P, b, {odd, 1, 2, 3}));
    CHECK(Holds(s, half, n.Draw(half), 1, {odd, 1, 2, 3}));
    CHECK(SetOne(n, P, b, {odd, 1, 2, 3}));
    CHECK_EQ(n.Draw(half).changes, 0U);
    CHECK(SetOne(n, P, a, {-0.0f, 0, 0, 0}));
    const Block out = n.Draw(half);
    CHECK_EQ(BytesChanged(out), 16U);
    CHECK(Holds(s, half, out, 0, {-0.0f, 0, 0, 0}));
}

TEST_CASE("numbers: each register at its own place, one number in two places, and a buffer that is new")
{
    Shaders s;
    const std::uint32_t half = Half(s, V, {{"fog", 23, 1, 0}, {"eye", 9, 1, 0}, {"fog", 8, 1, 0}}, Packing::ByRegister);
    CHECK_EQ(s.Bytes(half), 24U * 16);
    CHECK_EQ(s.PlaceOf(half, 23), 23U * 16);
    Numbers n(s);
    const Four fog{3, 2, 0, 0}, eye{1, 1, 1, 0};
    CHECK(SetOne(n, V, s.Name(V, "fog"), fog) && SetOne(n, V, s.Name(V, "eye"), eye));
    Block b = n.Draw(half);
    CHECK(Holds(s, half, b, 8, fog) && Holds(s, half, b, 9, eye) && Holds(s, half, b, 23, fog));
    REQUIRE(b.changes == 2); // 8 and 9 beside each other, and 23. Never what is not read.
    CHECK(b.changed[0].at == 128 && b.changed[0].bytes == 32 && b.changed[1].at == 368 && b.changed[1].bytes == 16);
    CHECK_EQ(n.Draw(half).changes, 0U);
    n.Forget(half);
    CHECK_EQ(BytesChanged(n.Draw(half)), 48U);
    n.ForgetAll();
    CHECK_EQ(BytesChanged(n.Draw(half)), 48U);
    // A copy goes on by itself.
    Numbers copy = n;
    CHECK(SetOne(copy, V, s.Name(V, "eye"), fog));
    CHECK_EQ(BytesChanged(copy.Draw(half)), 16U);
    CHECK_EQ(n.Draw(half).changes, 0U);
}

TEST_CASE("numbers: what cannot be is refused")
{
    Shaders s;
    std::string error;
    CHECK_EQ(s.Add(V, {{"a", 3, 2, 0}, {"b", 4, 1, 0}}, Packing::Close, error), NONE);
    CHECK_EQ(error, std::string("register 4 is read twice"));
    CHECK_EQ(s.Add(V, {{"a", 255, 2, 0}}, Packing::Close, error), NONE);
    CHECK(!error.empty());
    CHECK_EQ(s.Add(V, {{"a", 0, 0, 0}}, Packing::Close, error), NONE);
    CHECK_EQ(s.Add(V, {{"a", 0xFFFFFFFF, 2, 0}}, Packing::Close, error), NONE);
    CHECK_EQ(s.Add(V, {{"a", 0, 2, 0xFFFFFFFF}}, Packing::Close, error), NONE);
    const std::uint32_t last = s.Add(V, {{"a", 255, 1, 255}}, Packing::Close, error), nothing = Half(s, P, {});
    CHECK(last != NONE && nothing != NONE);
    CHECK(error.empty());
    Numbers n(s);
    const Four f{1, 2, 3, 4};
    CHECK(n.Draw(NONE).data == nullptr && n.Draw(2).data == nullptr);
    CHECK_EQ(n.Draw(nothing).bytes, 0U);
    CHECK_EQ(s.Name(V, ""), NONE);
    CHECK(!SetOne(n, V, NONE, f) && !SetOne(n, P, s.Name(V, "a"), f));
    CHECK(!n.Set(V, s.Name(V, "a"), &f, 257) && !n.Set(V, s.Name(V, "a"), &f, 1, 256));
    CHECK(!n.SetRegisters(V, 256, &f, 1) && !n.SetRegisters(V, 0xFFFFFFFF, &f, 2));
    n.Forget(NONE);
    // A half and a name that come later.
    const std::uint32_t later = Half(s, V, {{"new", 0, 1, 0}});
    CHECK(SetOne(n, V, s.Name(V, "new"), f));
    CHECK(Holds(s, later, n.Draw(later), 0, f));
}

// Against the plainest way there is: all registers written for each draw, one by one.
TEST_CASE("numbers: many random draws, against a plain model")
{
    std::mt19937 random(5);
    const auto below = [&](std::uint32_t most) { return static_cast<std::uint32_t>(random() % most); };
    int wrong = 0, draws = 0;
    for (int round = 0; round < 60; ++round)
    {
        Shaders s;
        const std::vector<std::string> names{"", "a", "b", "c", "d"};
        std::vector<std::vector<Read>> reads;
        std::vector<Stage> stages;
        for (int h = 0; h < 6; ++h)
        {
            std::vector<Read> r;
            for (std::uint32_t at = below(4); at < 24;)
            {
                const std::uint32_t count = 1 + below(5);
                r.push_back({names[below(5)], at, count, below(3)});
                at += count + below(4);
            }
            std::shuffle(r.begin(), r.end(), random);
            stages.push_back(below(3) == 0 ? P : V);
            reads.push_back(r);
            const std::uint32_t half = Half(s, stages.back(), r, below(2) == 0 ? Packing::Close : Packing::ByRegister);
            REQUIRE(half == static_cast<std::uint32_t>(h));
        }
        Numbers n(s);
        std::map<std::string, std::vector<Four>> set[2];
        Four registers[2][32] = {};
        std::map<std::uint32_t, std::vector<std::uint8_t>> before;
        for (int step = 0; step < 400; ++step)
        {
            const Stage stage = below(3) == 0 ? P : V;
            const std::size_t t = stage == V ? 0 : 1;
            Four values[6];
            for (Four& f : values)
                f = {static_cast<float>(below(3)), below(2) == 0 ? 0.0f : -0.0f, 0, 1};
            if (below(2) == 0)
            {
                const std::string& name = names[1 + below(4)];
                const std::uint32_t rows = 1 + below(6), row = below(3);
                std::vector<Four>& v = set[t][name];
                const bool fits = row <= v.size();
                wrong += n.Set(stage, s.Name(stage, name), values, rows, row) != fits;
                if (fits)
                {
                    v.resize(std::max<std::size_t>(v.size(), row + rows));
                    std::copy(values, values + rows, v.begin() + row);
                }
                continue;
            }
            if (below(12) == 0)
            {
                const std::uint32_t first = below(20);
                wrong += !n.SetRegisters(stage, first, values, 6);
                std::copy(values, values + 6, registers[t] + first);
                continue;
            }
            const std::uint32_t half = below(6);
            const std::size_t own = stages[half] == V ? 0 : 1;
            for (const Read& r : reads[half])
                for (std::uint32_t i = 0; i < r.count && !r.name.empty(); ++i)
                    if (r.row + i < set[own][r.name].size())
                        registers[own][r.first + i] = set[own][r.name][r.row + i];
            const Block b = n.Draw(half);
            ++draws;
            std::vector<std::uint8_t> now(b.data, b.data + b.bytes);
            std::vector<bool> told(b.bytes, false);
            for (std::uint32_t i = 0; i < b.changes; ++i)
                std::fill_n(told.begin() + b.changed[i].at, b.changed[i].bytes, true);
            for (const Read& r : reads[half])
                for (std::uint32_t i = r.first; i < r.first + r.count; ++i)
                {
                    const std::uint32_t at = s.PlaceOf(half, i);
                    wrong += !Same(b.data + at, registers[own][i]);
                    const bool isNew =
                        before.count(half) == 0 || std::memcmp(&before[half][at], &now[at], REGISTER_BYTES) != 0;
                    wrong += told[at] != isNew;
                }
            before[half] = now;
        }
    }
    CHECK_EQ(wrong, 0);
    CHECK(draws > 5000);
}
