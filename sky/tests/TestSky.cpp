// What a program works out before it draws. No graphics card.
#include "Check.h"
#include "septim/sky/Sky.h"

#include <cmath>
#include <cstring>

using namespace septim::sky;

namespace
{
bool Close(double a, double b, double by = 1e-5) { return std::fabs(a - b) <= by; }

// As the shader: the place of a drop in one direction.
double PlaceOf(const Drops& d, int i, double start)
{
    const double inBox = start / std::fabs(d.size[i]) + d.moved[i];
    return d.edge[i] + d.size[i] * (inBox - std::floor(inBox));
}
} // namespace

TEST_CASE("The brightness of the weather scales every colour, also above 1")
{
    DomeNumbers dome{};
    SetColours(dome, {1, 0, 0.5f}, {0, 1, 0}, {0, 0.5f, 1}, 1.5f);
    CHECK_EQ(dome.nearHorizon[0], 1.5f);
    CHECK_EQ(dome.nearHorizon[2], 0.75f);
    CHECK_EQ(dome.low[1], 1.5f);
    CHECK_EQ(dome.high[1], 0.75f);
    PictureNumbers picture;
    CHECK_EQ(picture.tint[2], 1.0f);
    CHECK_EQ(picture.solid, 1.0f);
    CHECK_EQ(picture.fade[3], 1.0f);
    SetTint(picture, {1, 0.5f, 0.25f}, 2);
    CHECK_EQ(picture.tint[0], 2.0f);
    CHECK_EQ(picture.tint[2], 0.5f);
}

TEST_CASE("Stars come in over 7 units, from any height")
{
    PictureNumbers p;
    SetFade(p, {0, 0, 1, 2}, 5);
    const auto left = [&](float z) { return p.fade[2] * z + p.fade[3]; };
    CHECK(Close(left(3), 0));
    CHECK(Close(left(6.5f), 0.5));
    CHECK(Close(left(10), 1));
}

TEST_CASE("A drop falls through its box and comes in again at the top")
{
    // The table of BEHAVIOUR.md.
    const float low[3] = {-100, -100, 0}, high[3] = {100, 100, 400};
    const double places[4][3] = {{-90, 20, 300}, {-87, 20, 200}, {-84, 20, 100}, {-81, 20, 400}};
    for (int n = 0; n < 4; ++n)
    {
        const double seconds = 10 + 0.1 * n;
        Drops d{};
        SetBox(d, low, high, {30 * seconds, 0, -1000 * seconds});
        CHECK(Close(PlaceOf(d, 0, 10), places[n][0], 1e-3));
        CHECK(Close(PlaceOf(d, 1, 20), places[n][1], 1e-3));
        const double height = PlaceOf(d, 2, 300);
        // The top and the bottom are the same place.
        CHECK(Close(height, places[n][2], 1e-3) || (n == 3 && Close(height, 0, 1e-3)));
        Mirror(d, 1);
        CHECK(Close(PlaceOf(d, 1, 20), -20, 1e-3));
    }
}

TEST_CASE("After a year of rain a drop still falls evenly")
{
    const float low[3] = {-850, -850, -910}, high[3] = {850, 850, 1536};
    const double year = 978.361755 * 3600 * 24 * 365;
    double before = 0;
    for (int n = 0; n < 5; ++n)
    {
        Drops d{};
        SetBox(d, low, high, {0, 0, -(year + 0.25 * n)});
        CHECK(d.moved[2] >= 0 && d.moved[2] <= 1);
        const double now = PlaceOf(d, 2, 300);
        CHECK(n == 0 || Close(before - now, 0.25, 2e-3));
        before = now;
    }
}

TEST_CASE("A box without room gives numbers, not nonsense")
{
    Drops d{};
    SetBox(d, {5, 5, 5}, {5, 4, 6}, {1, 2, 3});
    for (int i = 0; i < 3; ++i)
        CHECK(d.size[i] > 0 && std::isfinite(d.moved[i]));
}

TEST_CASE("The turn of snow stays small, and only snow turns")
{
    Drops d{};
    StandUpright(d, {1, 2, 3});
    CHECK_EQ(d.turns, 0.0f);
    CHECK_EQ(d.upright, 1.0f);
    CHECK_EQ(d.up[2], 1.0f);
    CHECK_EQ(d.eye[1], 2.0f);
    FaceEye(d, {1, 2, 3}, {0, 1, 0});
    CHECK_EQ(d.upright, 0.0f);
    CHECK_EQ(d.up[1], 1.0f);
    SetTurned(d, 0.5 + 6.283185307179586 * 1000000);
    CHECK_EQ(d.turns, 1.0f);
    CHECK(Close(d.turned, 0.5, 1e-4));
}

TEST_CASE("A layer goes into the rows of the frame, or says that there is no room")
{
    alignas(16) unsigned char memory[112];
    Rows rows(memory, sizeof(memory));
    Drops d{};
    d.skyLight[1] = 0.25f;
    const std::uint32_t first = rows.Put(d);
    CHECK_EQ(first, 0u);
    CHECK(std::memcmp(memory, &d, sizeof(d)) == 0);
    CHECK_EQ(rows.BytesUsed(), sizeof(d));
    const std::uint32_t second = rows.Put(d);
    CHECK_EQ(second, NONE);
}
