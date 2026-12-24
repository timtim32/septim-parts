// sight_time: how long the questions take that are asked thousands of times in a frame, for 10,000 made-up things.
#include "septim/core/Camera.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <random>
#include <vector>

using namespace septim::core;

namespace
{
constexpr std::size_t COUNT = 10000;

double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

volatile std::uint32_t kept; // So that no work is left out.

// `ask` gives a number for each thing.
template <class Ask> void Time(const char* what, Ask ask)
{
    double best = 1e9;
    std::uint32_t sum = 0;
    const double until = Now() + 0.3;
    while (Now() < until)
    {
        const double begin = Now();
        sum = 0;
        for (std::size_t i = 0; i < COUNT; ++i)
            sum += ask(i);
        best = std::min(best, Now() - begin);
        kept = sum;
    }
    std::printf("%-44s %6.2f ns, sum %u\n", what, best * 1e9 / COUNT, static_cast<unsigned>(sum));
}
} // namespace

int main()
{
    std::mt19937 random(1);
    const auto between = [&](float low, float high)
    { return low + (high - low) * (static_cast<float>(random() >> 8) / 16777216.0f); };
    const auto point = [&](float size)
    { return Point3{between(-size, size), between(-size, size), between(-size, size)}; };

    const Placement camera{FromAnglesXYZ(0.2f, 0.1f, 1), {1000, 2000, 300}, 1};
    const View view{-0.7f, 0.7f, 0.4f, -0.4f, 5, 20000, false};
    const ViewPlanes planes = PlanesOf(view, camera.turn, camera.move);
    std::vector<Ball> all, ahead;
    std::vector<Point3> corners;
    for (std::size_t i = 0; i < COUNT; ++i)
    {
        all.push_back({camera.move + point(8000), between(10, 500)});
        const float away = between(1000, 15000);
        ahead.push_back({camera * Point3{away, between(-0.3f, 0.3f) * away, between(-0.5f, 0.5f) * away}, 50});
        const Point3 middle = camera * Point3{500, between(-300, 300), between(-300, 300)};
        for (int k = 0; k < 3; ++k)
            corners.push_back(middle + point(60));
    }
    const Ray ray = RayThrough(view, camera, {0.02f, 0.03f});

    Time("in sight, things all around, all planes on",
         [&](std::size_t i)
         {
             std::uint32_t used = 0x3F;
             return InSight(planes, all[i], used) ? used + 1 : 0u;
         });
    Time("in sight, things in the view, all planes on",
         [&](std::size_t i)
         {
             std::uint32_t used = 0x3F;
             return InSight(planes, ahead[i], used) ? used + 1 : 0u;
         });
    Time("in sight, things in the view, no plane on",
         [&](std::size_t i)
         {
             std::uint32_t used = 0;
             return InSight(planes, ahead[i], used) ? used + 1 : 0u;
         });
    Time("a ray against a ball", [&](std::size_t i) { return Meets(ray, all[i]) ? 1u : 0u; });
    Time("a ray against a triangle",
         [&](std::size_t i)
         {
             TriangleHit hit;
             return Meets(ray, corners[3 * i], corners[3 * i + 1], corners[3 * i + 2], false, hit) ? 1u : 0u;
         });
    Time("the rectangle of a ball on the screen",
         [&](std::size_t i) { return OnScreen(view, camera, all[i]).low.x > 0 ? 1u : 0u; });
    Time("two views that share space",
         [&](std::size_t i) { return Overlap(view, camera, view, {camera.turn, all[i].middle, 1}) ? 1u : 0u; });
}
