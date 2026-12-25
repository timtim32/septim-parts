// The shaders on a graphics card. Without a card everything passes, unless SEPTIM_CARD is set. The numbers that are
// expected stand in the tables of water/BEHAVIOUR.md.
#include "CardTest.h"
#include "Making.h"

using namespace making;
using made::Here;

namespace
{
float Part(const Dots& dots, std::size_t i, std::size_t axis) { return 2 * dots[i][axis] - 1; }

struct Seen
{
    float steep[2], middle, most; // Rooted middle of the squares; degrees that 50 and 90 of 100 dots lean less than.
    float alike[2][4];            // With the dots 1, 2, 4 and 8 further to x, and to y.
};

Seen SeenOf(const Dots& dots, std::size_t side)
{
    Seen seen{};
    std::vector<float> degrees;
    double steep[2] = {}, all = 0, alike[2][4] = {};
    for (std::size_t i = 0; i < dots.size(); ++i)
    {
        const float x = Part(dots, i, 0), y = Part(dots, i, 1), up = std::max(Part(dots, i, 2), 0.01f);
        steep[0] += x / up * x / up;
        steep[1] += y / up * y / up;
        all += x * x + y * y;
        degrees.push_back(std::atan2(std::hypot(x, y), up) * 57.29578f);
        for (std::size_t k = 0; k < 4; ++k)
        {
            const std::size_t far = std::size_t{1} << k, row = i / side, column = i % side;
            const std::size_t right = row * side + (column + far) % side, up2 = (row + far) % side * side + column;
            alike[0][k] += x * Part(dots, right, 0) + y * Part(dots, right, 1);
            alike[1][k] += x * Part(dots, up2, 0) + y * Part(dots, up2, 1);
        }
    }
    std::sort(degrees.begin(), degrees.end());
    seen.middle = degrees[degrees.size() / 2];
    seen.most = degrees[degrees.size() * 9 / 10];
    for (int axis = 0; axis < 2; ++axis)
    {
        seen.steep[axis] = static_cast<float>(std::sqrt(steep[axis] / static_cast<double>(dots.size())));
        for (int k = 0; k < 4; ++k)
            seen.alike[axis][k] = static_cast<float>(alike[axis][k] / std::max(all, 1e-9));
    }
    return seen;
}

void CheckLike(const Seen& is, const Seen& want)
{
    const auto close = [](float a, float b) { return std::fabs(a - b) <= 0.25f * b; };
    CHECK(close(is.middle, want.middle));
    CHECK(close(is.most, want.most));
    for (int axis = 0; axis < 2; ++axis)
    {
        CHECK(close(is.steep[axis], want.steep[axis]));
        for (int k = 0; k < 4; ++k)
            CHECK(std::fabs(is.alike[axis][k] - want.alike[axis][k]) <= (k == 3 ? 0.25f : 0.12f));
    }
}

const Wind DAY{5, 100, 0.15f}, CAVES{9, 35, 1}, LAVA{15, 62, 4};
const RingKind SEA{0.2f, 0.5f, 0.97f, 0.6f, 0.01f};

float Highest(const Dots& sheet)
{
    float most = 0;
    for (const auto& dot : sheet)
        most = std::max(most, std::fabs(dot[0]));
    return most;
}
} // namespace

TEST_CASE("waves lean as in the game: by day, in caves, and lava")
{
    if (!Here())
        return;
    Maker maker(*Here());
    CheckLike(SeenOf(maker.Waves(maker.RowsOf(DAY), 0), 128),
              {{0.10f, 0.06f}, 5, 10, {{0.53f, -0.12f, -0.17f, 0.04f}, {0.82f, 0.48f, 0.11f, 0.04f}}});
    CheckLike(SeenOf(maker.Waves(maker.RowsOf(CAVES), 0), 128),
              {{0.31f, 0.37f}, 20, 37, {{0.84f, 0.54f, 0.20f, 0.08f}, {0.79f, 0.42f, 0.03f, -0.13f}}});
    CheckLike(SeenOf(maker.Waves(maker.RowsOf(LAVA), 0), 128),
              {{1.01f, 0.72f}, 44, 62, {{0.85f, 0.58f, 0.28f, 0.05f}, {0.91f, 0.74f, 0.49f, 0.22f}}});
    CHECK(!maker.failed);
}

TEST_CASE("no wind makes flat water, and a finer picture has the same waves")
{
    if (!Here())
        return;
    Maker maker(*Here());
    for (const auto& dot : maker.Waves(maker.RowsOf({0, 100, 0.15f}), 0.3f))
        CHECK(dot[0] == 0.5f && dot[1] == 0.5f && dot[2] == 1);
    const Dots coarse = maker.Waves(maker.RowsOf(DAY), 0.3f), fine = maker.Waves(maker.RowsOf(DAY), 0.3f, 256);
    float worst = 0;
    for (std::size_t i = 0; i < coarse.size(); ++i)
        for (std::size_t axis = 0; axis < 3; ++axis)
            worst = std::max(worst, std::fabs(coarse[i][axis] - fine[i / 128 * 2 * 256 + i % 128 * 2][axis]));
    CHECK(worst < 0.001f);
    CHECK(!maker.failed);
}

TEST_CASE("a wave moves on by a quarter in the time of the table, along its way")
{
    if (!Here())
        return;
    Maker maker(*Here());
    // One wave alone, 4 times over the picture and running to +x: 341 units long, so 162 seconds for its length.
    std::vector<float> rows(4 * WAVE_ROWS);
    rows[4 * (MOST_WAVES * (MOST_WAVES + 1) + 4)] = 10;
    WaveTime time;
    const Dots before = maker.Waves(rows, time.Now());
    time.Go(162 / 4.0, 0.7f);
    const Dots after = maker.Waves(rows, time.Now());
    float worst = 0, most = 0;
    for (std::size_t x = 0; x < 128; ++x)
    {
        worst = std::max(worst, std::fabs(after[(x + 8) % 128][0] - before[x][0]));
        most = std::max(most, std::fabs(before[x][0] - 0.5f));
    }
    CHECK(most > 0.05f);
    CHECK(worst < 0.01f);

    // All of them hardly change in 3 seconds.
    const Dots first = maker.Waves(maker.RowsOf(DAY), 0);
    time = WaveTime();
    time.Go(3, 0.7f);
    const Dots later = maker.Waves(maker.RowsOf(DAY), time.Now());
    double both = 0, one = 0, other = 0;
    for (std::size_t i = 0; i < first.size(); ++i)
        for (std::size_t axis = 0; axis < 2; ++axis)
        {
            both += Part(first, i, axis) * Part(later, i, axis);
            one += Part(first, i, axis) * Part(first, i, axis);
            other += Part(later, i, axis) * Part(later, i, axis);
        }
    CHECK(both / std::sqrt(one * other) > 0.9);
    CHECK(both / std::sqrt(one * other) < 0.9999);
    CHECK(!maker.failed);
}

TEST_CASE("one drop makes the rings of the table")
{
    if (!Here())
        return;
    Maker maker(*Here());
    const struct
    {
        RingKind kind;
        std::vector<std::pair<int, float>> highest; // After so many steps.
    } cases[] = {
        {SEA, {{4, 0.14f}, {8, 0.08f}, {12, 0.11f}, {20, 0.055f}, {30, 0.030f}, {40, 0.018f}, {60, 0.007f}}},
        {{0.1f, 0.6f, 0.985f, 2, 0.01f},
         {{4, 0.14f}, {8, 0.17f}, {12, 0.11f}, {20, 0.079f}, {30, 0.052f}, {40, 0.041f}, {60, 0.023f}}},
        {{0.4f, 0.6f, 0.94f, 10, 0.01f}, {{4, 0.14f}, {8, 0.07f}, {12, 0.055f}, {20, 0.026f}, {30, 0.010f}}},
        {{0.4f, 0.6f, 0.985f, 10, 0.01f}, {{4, 0.17f}, {8, 0.10f}, {12, 0.096f}, {20, 0.066f}, {30, 0.040f}}},
    };
    for (const auto& its : cases)
    {
        // At the corner of the sheet, so that the ring goes over its edge.
        Dots sheet = maker.Next(Dots(256 * 256), RainStep(its.kind, 0, 1), {{{0, 0}, {0, 0}}}, false);
        CHECK(sheet[0][0] == 0.4f && sheet[255][0] == 0.4f && sheet[255 * 256][0] == 0.4f && sheet[1][0] == 0);
        int step = 0;
        for (const auto& [steps, highest] : its.highest)
        {
            for (; step < steps; ++step)
                sheet = maker.Next(sheet, RainStep(its.kind, 0, 0), {}, false);
            const float is = Highest(sheet);
            CHECK(std::fabs(is - highest) < 0.0051f && std::fabs(is - highest) < 0.1f * highest);
        }
    }
    CHECK(!maker.failed);
}

TEST_CASE("rings stay in the world when who wades goes on, and end before the edge")
{
    if (!Here())
        return;
    Maker maker(*Here());
    const RingKind kind{0.4f, 0.6f, 0.985f, 10, 0.05f};
    const Press line{{128, 128}, {133, 128}};
    const Dots first = maker.Next(Dots(256 * 256), WadingStep(kind, 0, 1), {{{128, 128}, {128, 128}}}, true);
    int wide = 0;
    for (std::size_t x = 0; x < 256; ++x)
        wide += first[128 * 256 + x][0] == 0.4f && first[128 * 256 + x][1] == 0;
    CHECK_EQ(wide, 4); // 3.8 dots.
    Dots stays = maker.Next(Dots(256 * 256), WadingStep(kind, 0, 1), {line}, true), goes = stays;
    for (int i = 0; i < 8; ++i)
    {
        Step step = WadingStep(kind, 0, 0);
        stays = maker.Next(stays, step, {}, true);
        step.moved[0] = 2;
        step.moved[1] = -1;
        goes = maker.Next(goes, step, {}, true);
    }
    float worst = 0;
    for (std::size_t y = 40; y < 200; ++y)
        for (std::size_t x = 40; x < 200; ++x)
            worst = std::max(worst, std::fabs(goes[(y + 8) * 256 + x - 16][0] - stays[y * 256 + x][0]));
    CHECK(Highest(stays) > 0.05f);
    CHECK(worst < 1e-5f);

    Step away = WadingStep(kind, 0, 0);
    away.moved[0] = away.moved[1] = 256;
    CHECK_EQ(Highest(maker.Next(stays, away, {}, true)), 0.0f);

    Dots sheet = maker.Next(Dots(256 * 256), WadingStep(kind, 0, 1), {{{200, 128}, {200, 128}}}, true);
    for (int i = 0; i < 90; ++i)
        sheet = maker.Next(sheet, WadingStep(kind, 0, 0), {}, true);
    CHECK(Highest(sheet) > 0.001f);
    float edge = 0;
    for (std::size_t i = 0; i < 256; ++i)
        edge =
            std::max({edge, std::fabs(sheet[i][0]), std::fabs(sheet[i * 256][0]), std::fabs(sheet[i * 256 + 255][0])});
    CHECK(edge < 1e-4f);
    const Dots flat = maker.WadingRings(Dots(256 * 256), 10);
    CHECK(flat[0][0] == 0.5f && flat[70000 % flat.size()][2] == 1);
    CHECK(!maker.failed);
}

TEST_CASE("the sheet of who wades is read between the four dots around, and stands still with them")
{
    if (!Here())
        return;
    Maker maker(*Here());
    RingKind still{0, 0, 1, 10, 0.01f}; // Nothing is pulled, and nothing gets lost.
    Dots sheet(256 * 256);
    sheet[120 * 256 + 100] = {0.8f, -0.4f, 0, 1};
    Step step = WadingStep(still, 0, 0);
    CHECK(maker.Next(sheet, step, {}, true)[120 * 256 + 100] == sheet[120 * 256 + 100]);
    step.moved[0] = 2.25f;
    step.moved[1] = -1.5f;
    const Dots next = maker.Next(sheet, step, {}, true); // It lies 2.25 to the left now, and 1.5 up.
    const struct
    {
        std::size_t x, y;
        float share;
    } parts[] = {{97, 121, 0.125f}, {98, 121, 0.375f}, {97, 122, 0.125f}, {98, 122, 0.375f}};
    float sum = 0;
    for (const auto& dot : next)
        sum += dot[0];
    CHECK(std::fabs(sum - 0.8f) < 1e-5f);
    for (const auto& part : parts)
    {
        CHECK(std::fabs(next[part.y * 256 + part.x][0] - 0.8f * part.share) < 1e-6f);
        CHECK(std::fabs(next[part.y * 256 + part.x][1] + 0.4f * part.share) < 1e-6f);
    }
    CHECK(!maker.failed);
}

TEST_CASE("the strip of who wades has straight ends, and is there however slowly and whichever way they go")
{
    if (!Here())
        return;
    Maker maker(*Here());
    const RingKind kind{0.4f, 0.6f, 0.94f, 10, 0.01f};
    const auto pressed = [&](const Press& line)
    {
        const Dots sheet = maker.Next(Dots(256 * 256), WadingStep(kind, 0, 1), {line}, true);
        std::vector<std::size_t> dots;
        for (std::size_t i = 0; i < sheet.size(); ++i)
            if (sheet[i][0] != 0)
            {
                CHECK(sheet[i][0] == 0.4f && sheet[i][1] == 0);
                dots.push_back(i);
            }
        return dots;
    };
    // Six dots long and four wide. With round ends more would lie before and behind it.
    const std::vector<std::size_t> dots = pressed({{122, 128}, {128, 128}});
    CHECK_EQ(dots.size(), 24u);
    for (const std::size_t dot : dots)
        CHECK(dot % 256 >= 122 && dot % 256 < 128 && dot / 256 >= 126 && dot / 256 < 130);

    for (int degrees = 0; degrees < 360; degrees += 15)
        for (const double units : {0.1, 2.0, 5.7})
        {
            Wader wader;
            Press line;
            float moved[2];
            wader.Go(500, 700, line, moved);
            const double way = degrees * 3.14159265358979 / 180;
            CHECK(wader.Go(500 + units * std::cos(way), 700 + units * std::sin(way), line, moved));
            const std::size_t count = pressed(line).size();
            CHECK(count >= 2 && count <= 6);
        }
    CHECK(!maker.failed);
}

TEST_CASE("the arms behind somebody who swims are soft")
{
    if (!Here())
        return;
    Maker maker(*Here());
    const RingKind kind{0.4f, 0.6f, 0.94f, 5, 0.01f};
    // How much a height differs from its neighbours, 16 to 32 dots away, as a share of the heights there.
    const auto rough = [&](bool parts)
    {
        Wader wader;
        Press line;
        float moved[2];
        Dots sheet(256 * 256);
        const double way = 17 * 3.14159265358979 / 180, step = 170 / 30.0;
        for (int i = 0; i < 60; ++i)
        {
            const bool goes = wader.Go(i * step * std::cos(way), i * step * std::sin(way), line, moved);
            Step next = WadingStep(kind, 0, goes);
            for (int axis = 0; axis < 2; ++axis)
                next.moved[axis] = parts ? moved[axis] : std::round(moved[axis]);
            sheet = maker.Next(sheet, next, goes ? std::vector<Press>{line} : std::vector<Press>(), true);
        }
        double differs = 0, all = 0;
        for (std::size_t y = 90; y < 166; ++y)
            for (std::size_t x = 90; x < 166; ++x)
            {
                const double far = std::hypot(static_cast<double>(x) - 127.5, static_cast<double>(y) - 127.5);
                if (far < 16 || far > 32)
                    continue;
                const std::size_t i = y * 256 + x;
                const float d =
                    sheet[i][0] - (sheet[i - 1][0] + sheet[i + 1][0] + sheet[i - 256][0] + sheet[i + 256][0]) / 4;
                differs += static_cast<double>(d * d);
                all += static_cast<double>(sheet[i][0] * sheet[i][0]);
            }
        return std::sqrt(differs / all);
    };
    const double soft = rough(true), sharp = rough(false);
    CHECK(soft > 0 && soft < sharp / 2);
    CHECK(!maker.failed);
}

TEST_CASE("green can be turned round, for waves and for rings, and nothing else changes")
{
    if (!Here())
        return;
    Maker maker(*Here());
    const auto turned = [](const Dots& is, const Dots& plain)
    {
        float worst = 0, most = 0;
        for (std::size_t i = 0; i < is.size(); ++i)
        {
            worst = std::max({worst, std::fabs(is[i][0] - plain[i][0]), std::fabs(is[i][1] + plain[i][1] - 1),
                              std::fabs(is[i][2] - plain[i][2])});
            most = std::max(most, std::fabs(plain[i][1] - 0.5f));
        }
        return worst < 1e-5f && most > 0.01f;
    };
    const std::vector<float> rows = maker.RowsOf(DAY);
    const Dots waves = maker.Waves(rows, 0), down = maker.Waves(rows, 0, 128, "waves_green_down.frag");
    CHECK(turned(down, waves));
    const Dots sheet = maker.Raining(SEA, FULL_RAIN, 40);
    CHECK(turned(maker.RainOver(sheet, down, 128, SEA.show, 0.6f, "rings_green_down.frag"),
                 maker.RainOver(sheet, waves, 128, SEA.show, 0.6f)));
    CHECK(turned(maker.WadingRings(sheet, 5, "rings_wading_green_down.frag"), maker.WadingRings(sheet, 5)));
    CHECK(!maker.failed);
}

TEST_CASE("full rain on the sea leans as in the game, and runs over from the waves")
{
    if (!Here())
        return;
    Maker maker(*Here());
    const Dots sheet = maker.Raining(SEA, FULL_RAIN, 200), waves = maker.Waves(maker.RowsOf(DAY), 0);
    const Dots rain = maker.RainOver(sheet, waves, 128, SEA.show, 1);
    CheckLike(SeenOf(rain, 256), {{0.073f, 0.073f}, 2.5f, 8.3f, {{0.6f, 0.03f, -0.05f, 0}, {0.6f, 0.03f, -0.05f, 0}}});
    CheckLike(SeenOf(maker.RainOver(maker.Raining(SEA, RECORDED_RAIN, 200), waves, 128, SEA.show, 1), 256),
              {{0.15f, 0.15f}, 7.5f, 17, {{0.59f, 0.03f, -0.06f, -0.01f}, {0.59f, 0.02f, -0.04f, 0}}});

    const Dots none = maker.RainOver(sheet, waves, 128, SEA.show, 0),
               half = maker.RainOver(sheet, waves, 128, SEA.show, 0.5f);
    float worst = 0;
    for (std::size_t i = 0; i < half.size(); ++i)
        worst = std::max(worst, std::fabs(half[i][0] - (none[i][0] + rain[i][0]) / 2));
    CHECK(worst < 1e-5f);
    CHECK(std::fabs(SeenOf(none, 256).steep[0] - 0.09f) < 0.025f);
    CHECK(!maker.failed);
}
