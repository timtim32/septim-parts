// What the tests that draw on a graphics card share.
#ifndef SEPTIM_CARD_TEST_H
#define SEPTIM_CARD_TEST_H

#include "Check.h"
#include "Made.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace made
{
// The card, with the shaders of this program. Nothing where there is none; then a test has nothing to do, unless
// SEPTIM_CARD is set.
inline card::Card* Here()
{
    static std::string error;
    static const std::unique_ptr<card::Card> found = card::Card::Find(SHADERS_COMPILED, error);
    static const int told = std::printf("%s\n", found ? found->Name().c_str() : ("skipped: " + error).c_str());
    static_cast<void>(told);
    if (!found)
    {
        const char* must = std::getenv("SEPTIM_CARD");
        CHECK(!must || !*must);
    }
    return found.get();
}

// Says why something did not succeed.
inline bool Good(bool good, const std::string& error)
{
    if (!good)
        std::printf("%s\n", error.c_str());
    return good;
}

// Colour and alpha of one pixel of a draw into a picture of side x side, counted from the left and from the top. All -1
// where nothing was drawn, and -2 with an error. `deep`: its depth.
inline Four Pixel(card::Card& card, const card::Draw& draw, std::uint32_t side, std::size_t x, std::size_t y,
                  float* deep = nullptr)
{
    std::vector<float> colour, depth, alpha;
    std::string error;
    if (!CHECK(Good(card.Render(side, side, {0, 0, side, side}, {draw}, &colour, depth, error, &alpha), error)))
        return {-2, -2, -2, -2};
    const std::size_t at = y * side + x;
    if (deep)
        *deep = depth[at];
    if (!(depth[at] < 1))
        return {-1, -1, -1, -1};
    return {colour[3 * at], colour[3 * at + 1], colour[3 * at + 2], alpha[at]};
}

// Everything that comes out of draws into a square picture.
struct Result
{
    std::uint32_t side = 0;
    std::vector<float> colour, depth, alpha;
    bool good = false;
    Four At(std::uint32_t x, std::uint32_t y) const
    {
        const std::size_t i = std::size_t{y} * side + x;
        return {colour.at(3 * i), colour.at(3 * i + 1), colour.at(3 * i + 2), alpha.at(i)};
    }
};
inline Result Render(card::Card& card, const std::vector<card::Draw>& draws, float ground = 0, std::uint32_t side = 16)
{
    Result r;
    std::string error;
    r.side = side;
    r.good =
        Good(card.Render(side, side, {0, 0, side, side}, draws, &r.colour, r.depth, error, &r.alpha, &ground), error);
    return r;
}

inline bool Near(float a, float b, float room = 0.006f)
{
    const bool good = std::fabs(a - b) <= room;
    if (!good)
        std::printf("  got %g, not %g\n", static_cast<double>(a), static_cast<double>(b));
    return good;
}
template <std::size_t N> bool Near(const std::array<float, N>& a, float r, float g, float b, float room = 0.006f)
{
    const bool red = Near(a[0], r, room), green = Near(a[1], g, room), blue = Near(a[2], b, room);
    return red && green && blue;
}
template <std::size_t N> bool Near(const std::array<float, N>& a, float all) { return Near(a, all, all, all); }

// For what must be the same but for the rounding of a card.
inline bool Close(float a, float b, float room = 0.002f) { return std::fabs(a - b) <= room; }
} // namespace made

#endif
