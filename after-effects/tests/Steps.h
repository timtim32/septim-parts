// Draws a step on the test card: for the tests, and for the tool that draws the recorded cases.
#ifndef SEPTIM_AFTER_EFFECTS_STEPS_H
#define SEPTIM_AFTER_EFFECTS_STEPS_H

#include "Card.h"
#include "septim/after_effects/AfterEffects.h"

#include <cstring>
#include <string>
#include <vector>

namespace steps
{
// Red, green, blue and alpha as floats, read smoothly, and its edge goes on.
inline card::Picture PictureOf(std::uint32_t width, std::uint32_t height, const std::vector<float>& four)
{
    card::Picture p;
    p.kind = card::Kind::Floats;
    p.smooth = true;
    p.repeats = false;
    p.width = width;
    p.height = height;
    p.bytes.resize(four.size() * 4);
    std::memcpy(p.bytes.data(), four.data(), p.bytes.size());
    return p;
}

struct Step
{
    card::Mesh mesh; // Nothing reads it, but the test card wants one.
    card::Draw draw;

    template <class T> Step(const char* pixel, const T& numbers, const std::vector<const card::Picture*>& pictures)
    {
        mesh.rowBytes = 4;
        mesh.rows.assign(12, 0);
        for (std::uint16_t i = 0; i < 3; ++i)
            mesh.triangles.push_back(i);
        draw.vertex = "whole.vert";
        draw.pixel = pixel;
        draw.numbers.resize(sizeof(numbers));
        std::memcpy(draw.numbers.data(), &numbers, sizeof(numbers));
        draw.rows.assign(4, 0.0f);
        draw.pictures = pictures;
        draw.mesh = &mesh;
    }
    Step(const Step&) = delete;
    Step& operator=(const Step&) = delete;
};

// What comes out, with alpha 1, ready for the next step. Nothing with an error.
inline card::Picture Draw(card::Card& card, std::uint32_t width, std::uint32_t height, const Step& step,
                          std::string& error)
{
    std::vector<float> colour, depth, four;
    if (!card.Render(width, height, {0, 0, width, height}, {step.draw}, &colour, depth, error))
        return {};
    for (std::size_t i = 0; i < colour.size(); i += 3)
        four.insert(four.end(), {colour[i], colour[i + 1], colour[i + 2], 1});
    return PictureOf(width, height, four);
}

inline std::vector<float> Floats(const card::Picture& p)
{
    std::vector<float> four(p.bytes.size() / 4);
    std::memcpy(four.data(), p.bytes.data(), p.bytes.size());
    return four;
}
} // namespace steps

#endif
