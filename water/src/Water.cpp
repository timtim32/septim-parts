#include "septim/water/Water.h"

#include <algorithm>
#include <cmath>

namespace septim
{
namespace water
{
namespace
{
constexpr double PI = 3.14159265358979323846;
constexpr double LONGEST = 0.006; // The longest strong wave is this times the speed twice, as a share of the picture.
constexpr double STEEP = 61.5;    // Game units. With it the picture leans as much as that of the game, in every wind.
constexpr double LOOP = 32300;    // Seconds at pace 0.7: a hundred times what the longest wave needs.

// SplitMix64, by Sebastiano Vigna, who gave it to the public domain.
std::uint64_t Next(std::uint64_t& state)
{
    std::uint64_t z = state += 0x9e3779b97f4a7c15u;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9u;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebu;
    return z ^ (z >> 31);
}
double Chance(std::uint64_t& state) { return static_cast<double>(Next(state) >> 11) / 9007199254740992.0; }
} // namespace

// The sea out of a wind after Phillips, as in Jerry Tessendorf's "Simulating Ocean Water": the strength of a wave goes
// with exp(-1 / (kL)^2) / k^4 and with how far it runs along the wind.
void WaveRows(const Wind& wind, float (*rows)[4], std::uint32_t chance)
{
    const double longest = LONGEST * wind.speed * wind.speed, angle = wind.direction * PI / 180;
    const double along[2] = {std::sin(angle), std::cos(angle)}, steep = STEEP * std::sqrt(std::max(wind.height, 0.0f));
    const int most = static_cast<int>(MOST_WAVES);
    std::uint64_t state = chance;
    for (int y = -most; y <= most; ++y)
        for (int x = 0; x <= most; ++x)
        {
            float* row = *rows++;
            for (const int side : {1, -1}) // The wave with x to the right, and the one to the left.
            {
                // Always taken, so that a wave keeps its own ones in another wind.
                const double size = std::sqrt(-2 * std::log(1 - Chance(state))), start = 2 * PI * Chance(state);
                const double k = std::hypot(x, y), runs = side * x * along[0] + y * along[1];
                const bool is = runs > 0 && k <= most && longest > 0 && (x > 0 || side > 0);
                const double strong =
                    is ? steep * std::exp(-0.5 / (k * k * longest * longest)) / (k * k) * runs / k * size : 0;
                *row++ = static_cast<float>(strong * std::cos(start));
                *row++ = static_cast<float>(strong * std::sin(start));
            }
        }
}

void WaveTime::Go(double seconds, float pace)
{
    now += seconds * pace / (0.7 * LOOP);
    now -= std::floor(now);
    if (Now() >= 1) // Rounded up.
        now = 0;
}

std::uint32_t StepTime::Go(double seconds)
{
    due = std::min(due + std::max(seconds, 0.0) * each, static_cast<double>(MOST_STEPS) + 0.5);
    const std::uint32_t steps = std::min(static_cast<std::uint32_t>(due), MOST_STEPS);
    due -= steps;
    return steps;
}

std::uint32_t Rain::Step(float dropsInSecond, Press (&drops)[MOST_DROPS_IN_STEP])
{
    due = std::min(due + std::max(dropsInSecond, 0.0f) / RAIN_STEPS, static_cast<double>(MOST_DROPS_IN_STEP));
    const std::uint32_t count = static_cast<std::uint32_t>(due);
    due -= count;
    for (std::uint32_t i = 0; i < count; ++i)
        for (int axis = 0; axis < 2; ++axis)
            drops[i].from[axis] = drops[i].to[axis] = static_cast<float>(Chance(state) * RINGS_DOTS);
    return count;
}

Step RainStep(const RingKind& kind, std::uint32_t firstRow, std::uint32_t drops)
{
    return {kind.pull, kind.speedToHeight, kind.left, kind.drop * RINGS_DOTS / 2, {0, 0}, 0.4f, firstRow, drops};
}

Step WadingStep(const RingKind& kind, std::uint32_t firstRow, std::uint32_t lines)
{
    return {kind.pull, kind.speedToHeight, kind.left, WADING_LINE, {0, 0}, 0.4f, firstRow, lines};
}

bool Wader::Go(double x, double y, Press& line, float (&moved)[2], std::uint32_t stepsLeft)
{
    constexpr double DOT = WADING_SIZE / RINGS_DOTS, HALF = RINGS_DOTS / 2.0;
    const double at[2] = {x, y};
    const bool goesOn = known && std::hypot(x - middle[0], y - middle[1]) < WADING_SIZE / 4;
    double way[2] = {};
    for (int axis = 0; axis < 2; ++axis)
    {
        const double before = middle[axis], part = (at[axis] - before) / std::max(stepsLeft, 1u);
        middle[axis] = goesOn && stepsLeft > 1 ? before + part : at[axis];
        way[axis] = goesOn ? (middle[axis] - before) / DOT : 0;
        moved[axis] = goesOn ? static_cast<float>(way[axis]) : static_cast<float>(RINGS_DOTS);
    }
    known = true;
    const double larger = std::max(std::fabs(way[0]), std::fabs(way[1]));
    for (int axis = 0; axis < 2; ++axis)
    {
        const double back = larger > 0 ? way[axis] * std::max(0.5, SHORTEST_LINE / larger) : 0;
        line.from[axis] = static_cast<float>(HALF - back);
        line.to[axis] = static_cast<float>(HALF);
    }
    return larger > 0;
}
} // namespace water
} // namespace septim
