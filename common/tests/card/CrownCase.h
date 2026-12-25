// The shadow of tree crowns in the recordings and points of the describing side, for the tools that draw them.
#ifndef SEPTIM_CROWN_CASE_H
#define SEPTIM_CROWN_CASE_H

#include "Recording.h"
#include "septim/common/Frame.h"

#include <string>
#include <vector>

namespace crowns
{
using namespace made;

// `from`: the "crown shadow" of a case or a point, which must be there.
inline septim::common::Crowns Read(const json::Value& from)
{
    float corner[2] = {};
    recording::Fill(corner, from["corner"]);
    const double sway[2] = {from["sway"].list.at(0).number, from["sway"].list.at(1).number};
    const json::Value& strength = from["strength"]; // Ground has none in the points: it is 1 there.
    return septim::common::CrownsOf(corner, from["size"].Float(), sway, from["repeats every"].Float(),
                                    strength.kind == json::Value::Kind::Number ? strength.Float() : 1);
}

// The same for a thing of which `stands` says how it stands in the world.
inline septim::common::TurnedCrowns ReadTurned(const json::Value& from, const json::Value& stands)
{
    float corner[2] = {}, toWorld[3][4] = {};
    recording::Fill(corner, from["corner"]);
    recording::FillRows(toWorld, stands);
    const double sway[2] = {from["sway"].list.at(0).number, from["sway"].list.at(1).number};
    return septim::common::TurnedCrownsOf(toWorld, corner, from["size"].Float(), sway, from["repeats every"].Float());
}

// What a point is drawn with, one after another: what it has read there itself, for its colour, and then pictures that
// tell in white light where they are read: the pattern in red and green, the mask first to the right and then down.
constexpr std::size_t LOOKS = 4;
struct Look
{
    card::Picture mask, pattern;
};
inline Look LookOf(const json::Value& point, std::size_t look)
{
    constexpr std::uint32_t SIDE = 256;
    const float mask = point["mask"].Float();
    Four pattern = {0, 0, 0, 1};
    recording::Fill(pattern, point["pattern"]);
    if (look == 0)
        return {OneDot({mask, mask, mask, 1}), OneDot(pattern)};
    if (look == 1)
        return {OneDot({1, 1, 1, 1}), Places(1, SIDE)};
    card::Picture places = Places(1, SIDE);
    if (look == 3)
    {
        std::vector<Four> dots;
        for (std::uint32_t i = 0; i < SIDE * SIDE; ++i)
            dots.push_back({static_cast<float>(i / SIDE) / SIDE, 0, 0, 1});
        places = PictureOf(SIDE, SIDE, dots, true);
    }
    return {places, OneDot({0, 0, 0, 1})};
}

// For each point its colour, its place in the pattern and its place in the mask: seven numbers. `colour` is a picture
// one dot high, with LOOKS dots for each point.
inline std::vector<float> Answers(const std::vector<float>& colour)
{
    std::vector<float> answers;
    for (std::size_t at = 0; at + 3 * LOOKS <= colour.size(); at += 3 * LOOKS)
    {
        answers.insert(answers.end(), colour.begin() + static_cast<std::ptrdiff_t>(at),
                       colour.begin() + static_cast<std::ptrdiff_t>(at) + 5);
        answers.push_back(1 - colour[at + 6]);
        answers.push_back(1 - colour[at + 9]);
    }
    return answers;
}
} // namespace crowns

#endif
