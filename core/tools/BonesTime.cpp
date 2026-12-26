// bones_time: how long the bones of a frame take, and the corners of a mesh that is hit, both made up.
#include "septim/core/Bones.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <random>
#include <vector>

using namespace septim::core;

namespace
{
double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

volatile float kept; // So that no work is left out.

// `work` does all of it once and gives a number. The quickest round and the middle one, for each of `count`.
template <class Work> void Time(const char* what, std::size_t count, Work work)
{
    std::vector<double> rounds;
    const double until = Now() + 0.5;
    while (Now() < until || rounds.size() < 5)
    {
        const double begin = Now();
        kept = work();
        rounds.push_back(Now() - begin);
    }
    std::sort(rounds.begin(), rounds.end());
    const double each = 1e9 / static_cast<double>(count);
    std::printf("%-40s %6.1f ns each, middle %6.1f, all %7.1f microseconds\n", what, rounds.front() * each,
                rounds[rounds.size() / 2] * each, rounds.front() * 1e6);
}
} // namespace

int main()
{
    constexpr std::uint32_t PIECES = 139, CORNERS = 3000; // 2,502 bones, as the most of a frame.
    std::mt19937 random(1);
    const auto between = [&](float low, float high)
    { return low + (high - low) * (static_cast<float>(random() >> 8) / 16777216.0f); };
    const auto point = [&](float size) {
        return Point3{between(-size, size), between(-size, size), between(-size, size)};
    };
    const auto placement = [&](float size) {
        return Placement{FromAnglesXYZ(between(-3, 3), between(-3, 3), between(-3, 3)), point(size),
                         between(0.8f, 1.1f)};
    };

    std::vector<Placement> stands, fixed;
    std::vector<std::uint16_t> list;
    for (std::uint32_t i = 0; i < PIECES * MOST_PIECE_BONES; ++i)
    {
        stands.push_back(placement(5000));
        fixed.push_back(placement(100));
        list.push_back(static_cast<std::uint16_t>(MOST_PIECE_BONES - 1 - i % MOST_PIECE_BONES));
    }
    std::vector<BoneRows> rows(stands.size());
    const auto bones = [&](const Placement& into)
    {
        for (std::size_t first = 0; first < rows.size(); first += MOST_PIECE_BONES)
            if (RowsOfBones({&stands[first], MOST_PIECE_BONES, &fixed[first], MOST_PIECE_BONES}, into, &list[first],
                            MOST_PIECE_BONES, &rows[first], MOST_PIECE_BONES))
                return -1.0f;
        return rows.back().m[0][3];
    };
    Time("a bone, to draw", rows.size(), [&] { return bones({Identity(), {1000, 2000, 300}, 1}); });
    Time("a bone, into the space of a body", rows.size(), [&] { return bones(placement(5000)); });

    std::vector<Point3> places, facings, placesNow(CORNERS), facingsNow(CORNERS);
    std::vector<float> weights;
    std::vector<std::uint8_t> numbers;
    for (std::uint32_t i = 0; i < CORNERS; ++i)
    {
        places.push_back(point(100));
        facings.push_back(point(1));
        weights.insert(weights.end(), {0.5f, 0.25f, 0.125f});
        for (int k = 0; k < 4; ++k)
            numbers.push_back(static_cast<std::uint8_t>(random() % MOST_PIECE_BONES));
    }
    Skin skin;
    skin.places = places.data();
    skin.facings = facings.data();
    skin.meshCorners = skin.corners = CORNERS;
    skin.weights = weights.data();
    skin.bones = numbers.data();
    const auto carry = [&](Point3* ways)
    {
        return CarryCorners(rows.data(), MOST_PIECE_BONES, skin, nullptr, 0, placesNow.data(), ways, CORNERS)
                   ? -1.0f
                   : placesNow.back().x;
    };
    Time("a corner with its facing, four bones", CORNERS, [&] { return carry(facingsNow.data()); });
    Time("a corner without", CORNERS, [&] { return carry(nullptr); });
}
