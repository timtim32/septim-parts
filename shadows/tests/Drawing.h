// A draw with the shaders of this part, for the test card: for the tests and for the tool that draws the recorded ones.
#ifndef SEPTIM_SHADOWS_DRAWING_H
#define SEPTIM_SHADOWS_DRAWING_H

#include "Card.h"
#include "septim/shadows/Shadows.h"

#include <array>
#include <cstring>
#include <string>
#include <vector>

namespace drawing
{
using namespace septim::shadows;

// Without its bones. Those go into `rows`.
inline card::Draw DrawOf(Shape shape, const card::Mesh& mesh, const Numbers& numbers,
                         const card::Picture* picture = nullptr, Kept kept = Kept::Holes)
{
    static const char* const names[] = {"solid.vert", "holes.vert", "body.vert", "body_holes.vert"};
    card::Draw draw;
    draw.vertex = names[static_cast<int>(shape)];
    if (shape == Shape::Holes || shape == Shape::BodyHoles)
    {
        draw.pixel = "holes.frag";
        draw.pictures = {picture};
        draw.constant = TestNumber(kept);
    }
    draw.mesh = &mesh;
    draw.numbers.resize(BytesOf(shape)); // No more than it reads.
    std::memcpy(draw.numbers.data(), &numbers, draw.numbers.size());
    return draw;
}

// The four numbers that the vertex half hands to the card, for each row of the mesh.
inline bool Corners(card::Card& card, card::Draw draw, std::vector<std::array<float, 4>>& corners, std::string& error)
{
    constexpr std::uint32_t FLOATS = 5; // The last says nothing.
    std::vector<float> seen;
    draw.vertex = "seen_" + draw.vertex;
    draw.pictures.clear();
    if (!card.Corners(draw, FLOATS, seen, error))
        return false;
    corners.clear();
    for (std::size_t i = 0; i < seen.size(); i += FLOATS)
        corners.push_back({seen[i], seen[i + 1], seen[i + 2], seen[i + 3]});
    return true;
}
} // namespace drawing

#endif
