// Makes waves and rings on a graphics card with the shaders of this part, for its tests and its tool.
#ifndef SEPTIM_WATER_MAKING_H
#define SEPTIM_WATER_MAKING_H

#include "Card.h"
#include "Recording.h"
#include "septim/water/Water.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace making
{
using namespace septim::water;
using Dots = std::vector<std::array<float, 4>>;

inline card::Picture PictureOf(const Dots& dots, std::uint32_t width)
{
    card::Picture p;
    p.kind = card::Kind::Floats;
    p.width = width;
    p.height = static_cast<std::uint32_t>(dots.size()) / width;
    p.bytes.resize(dots.size() * sizeof(dots[0]));
    std::memcpy(p.bytes.data(), dots.data(), p.bytes.size());
    return p;
}

class Maker
{
public:
    explicit Maker(card::Card& its) : card(its)
    {
        mesh.rowBytes = 4;
        mesh.rows.resize(12);
        mesh.triangles = {0, 1, 2};
    }

    template <class T>
    card::Draw DrawOf(const char* pixel, const T& numbers, const std::vector<const card::Picture*>& pictures,
                      const std::vector<float>& rows = std::vector<float>(4)) const
    {
        card::Draw draw;
        draw.vertex = "sheet.vert";
        draw.pixel = pixel;
        draw.mesh = &mesh;
        draw.numbers = recording::BytesOf(numbers);
        draw.rows = rows;
        draw.pictures = pictures;
        return draw;
    }

    Dots Draw(const card::Draw& draw, std::uint32_t width, std::uint32_t height)
    {
        std::vector<float> colour, depth;
        std::string error;
        Dots dots(width * height);
        if (!card.Render(width, height, {0, 0, width, height}, {draw}, &colour, depth, error))
        {
            std::printf("%s\n", error.c_str());
            failed = true;
            return dots;
        }
        for (std::size_t i = 0; i < dots.size(); ++i)
            dots[i] = {colour[3 * i], colour[3 * i + 1], colour[3 * i + 2], 1};
        return dots;
    }

    static std::vector<float> RowsOf(const Wind& wind, std::uint32_t chance = CHANCE)
    {
        std::vector<float> rows(4 * WAVE_ROWS);
        WaveRows(wind, reinterpret_cast<float(*)[4]>(rows.data()), chance);
        return rows;
    }

    Dots Waves(const std::vector<float>& rows, float now, std::uint32_t dots = 128)
    {
        const Dots across = Draw(DrawOf("waves_across.frag", Across{0, dots, now}, {}, rows), dots, ACROSS_HEIGHT);
        const card::Picture picture = PictureOf(across, dots);
        return Draw(DrawOf("waves.frag", septim::water::Waves{dots}, {&picture}), dots, dots);
    }

    Dots Next(const Dots& sheet, Step step, const std::vector<Press>& presses, bool wading)
    {
        std::vector<float> rows(4 * std::max<std::size_t>(presses.size(), 1));
        if (!presses.empty())
            std::memcpy(rows.data(), presses.data(), presses.size() * sizeof(Press));
        step.firstRow = 0;
        step.presses = static_cast<std::uint32_t>(presses.size());
        const card::Picture last = PictureOf(sheet, RINGS_DOTS);
        return Draw(DrawOf(wading ? "rings_step_wading.frag" : "rings_step.frag", step, {&last}, rows), RINGS_DOTS,
                    RINGS_DOTS);
    }

    Dots RainOver(const Dots& sheet, const Dots& waves, std::uint32_t wavesDots, float show, float share)
    {
        const card::Picture rings = PictureOf(sheet, RINGS_DOTS);
        card::Picture under = PictureOf(waves, wavesDots);
        under.smooth = true;
        return Draw(DrawOf("rings.frag", Rings{show, share}, {&rings, &under}), RINGS_DOTS, RINGS_DOTS);
    }

    Dots WadingRings(const Dots& sheet, float show)
    {
        const card::Picture rings = PictureOf(sheet, RINGS_DOTS);
        return Draw(DrawOf("rings_wading.frag", Rings{show, 1}, {&rings}), RINGS_DOTS, RINGS_DOTS);
    }

    Dots Raining(const RingKind& kind, float dropsInSecond, int steps)
    {
        Dots sheet(RINGS_DOTS * RINGS_DOTS);
        Rain rain;
        for (int i = 0; i < steps; ++i)
        {
            Press drops[MOST_DROPS_IN_STEP];
            const std::uint32_t count = rain.Step(dropsInSecond, drops);
            sheet = Next(sheet, RainStep(kind, 0, count), {drops, drops + count}, false);
        }
        return sheet;
    }

    card::Card& card;
    card::Mesh mesh;
    bool failed = false;
};
} // namespace making

#endif
