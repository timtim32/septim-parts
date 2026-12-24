// What a program gives to the shaders of water, without a graphics card.
#include "Check.h"
#include "septim/water/Surface.h"

#include <cmath>
#include <vector>

using namespace septim::water;

namespace
{
bool Near(double a, double b, double room = 1e-4) { return std::fabs(a - b) <= room; }

// Where a spot in the world reads a picture, seen from an eye.
double Read(const float (&times)[2], const float (&plus)[2], const double (&eye)[2], double x, double y, int k)
{
    const float at = static_cast<float>((k == 0 ? x : y) - eye[k]);
    return static_cast<double>(at * times[k] + plus[k]);
}
} // namespace

TEST_CASE("a spot reads the same waves wherever the eye is, also far from the middle of the world")
{
    const float moved[2] = {0.25f, 0.9f};
    const double eyes[][2] = {{0, 0}, {-3000.5, 200.25}, {198000.75, -150000.5}, {197000, -152000}};
    for (const auto& eye : eyes)
    {
        Surface surface{};
        SetWaves(surface, eye, moved);
        for (const float plus : surface.wavesPlus)
            CHECK(plus >= 0 && plus <= 1);
        // This far away the picture has been laid down 146 and 111 times: only what is behind the comma counts.
        for (const double x : {eye[0] - 900, eye[0], eye[0] + 1500})
        {
            const double y = eye[1] + 300,
                         want[2] = {x / 4096 * 3 + 0.25, y / 4096 * 3 + static_cast<double>(moved[1])};
            for (int k = 0; k < 2; ++k)
            {
                const double off = Read(surface.wavesTimes, surface.wavesPlus, eye, x, y, k) - want[k];
                CHECK(Near(off, std::round(off), 2e-6));
            }
        }
    }
}

TEST_CASE("the depth picture covers three pieces of land each way, with +y at its top")
{
    const double eye[2] = {5000, -3000};
    Surface surface{};
    SetDepth(surface, eye, 1, -1); // The piece from 4096, -4096 to 8192, 0.
    CHECK(Near(Read(surface.depthTimes, surface.depthPlus, eye, 0, 0, 0), 0));
    CHECK(Near(Read(surface.depthTimes, surface.depthPlus, eye, 12288, 0, 0), 1));
    CHECK(Near(Read(surface.depthTimes, surface.depthPlus, eye, 0, 4096, 1), 0));
    CHECK(Near(Read(surface.depthTimes, surface.depthPlus, eye, 0, -8192, 1), 1));
    CHECK(Near(Read(surface.depthTimes, surface.depthPlus, eye, 6144, -2048, 0), 0.5));
    CHECK(Near(Read(surface.depthTimes, surface.depthPlus, eye, 6144, -2048, 1), 0.5));
}

TEST_CASE("rings come up in one second and go in five, and patches never overlap")
{
    float share = 0;
    for (int i = 0; i < 30; ++i)
        share = RingShare(share, true, 1 / 60.0f);
    CHECK(Near(static_cast<double>(share), 0.5));
    share = RingShare(share, true, 10);
    CHECK(share == 1.0f);
    share = RingShare(share, false, 2.5f);
    CHECK(Near(static_cast<double>(share), 0.5));
    CHECK(RingShare(share, false, 10) == 0.0f);

    CHECK(RingSize(5000) == 1.0f);
    CHECK(RingSize(1024) == 1.0f);
    CHECK(RingSize(0) == 0.0f);
    for (const float apart : {100.0f, 512.0f, 900.0f}) // Two circles, each half of the patch times its size.
        CHECK(2 * RingSize(apart) * PATCH / 2 <= apart * 1.0001f);
}

TEST_CASE("fog without a width divides by nothing, and rows that do not fit are not written")
{
    Surface surface{};
    SetFog(surface, 100, 100);
    CHECK(std::isfinite(surface.fogRise) && surface.fogRise > 0);

    std::vector<float> memory(2 * sizeof(Surface) / 4 - 1, 7.0f);
    Rows rows(memory.data(), memory.size() * 4);
    const std::uint32_t first = rows.Put(surface), second = rows.Put(surface);
    CHECK(first == 0);
    CHECK(second == NONE);
    CHECK(rows.BytesUsed() == sizeof(Surface));
    CHECK(memory[sizeof(Surface) / 4] == 7.0f);
}
