#include "Colours.h"

#include <algorithm>
#include <cmath>

namespace septim::movie
{
namespace
{

// Everything fits in 16 bits, so that a processor can do eight pixels at once. A step of a byte is 32 here.
constexpr int BITS = 5;

// The upper half of a product: a * b / 65536.
std::int16_t Part(std::int16_t a, std::int16_t b)
{
    return static_cast<std::int16_t>((static_cast<std::int32_t>(a) * b) >> 16);
}
std::int16_t Whole(double number)
{
    return static_cast<std::int16_t>(std::lround(std::clamp(number, -32768.0, 32767.0)));
}

// Each pixel lies at a quarter of the way between two samples of colour, in both directions, so the samples around it
// count for 9, 3, 3 and 1. First between two rows. `out` has room for one sample more on both sides.
void BetweenRows(const std::uint8_t* near, const std::uint8_t* far, std::size_t count, std::int16_t* out)
{
    for (std::size_t i = 0; i < count; ++i)
        out[i + 1] = static_cast<std::int16_t>(3 * near[i] + far[i] - 4 * 128);
    out[0] = out[1];
    out[count + 1] = out[count];
}

// So many pixels at a time. Their colours stand on the stack, so that the compiler sees that no list overlaps another;
// otherwise it does the pixels one by one, which takes twice as long.
constexpr std::size_t BLOCK = 64;

// Then along the row. `samples` begins one sample before the first pixel.
void BetweenSamples(const std::int16_t* samples, std::size_t pixels, std::int16_t (&out)[BLOCK])
{
    for (std::size_t i = 0; i < (pixels + 1) / 2; ++i)
    {
        const int here = 3 * samples[i + 1];
        out[2 * i] = static_cast<std::int16_t>((here + samples[i]) * 16);
        out[2 * i + 1] = static_cast<std::int16_t>((here + samples[i + 2]) * 16);
    }
}

std::uint8_t Byte(int number)
{
    return static_cast<std::uint8_t>(std::min(std::max((number + (1 << (BITS - 1))) >> BITS, 0), 255));
}

// `brightness` is 128 times as large as in the movie when it is multiplied, and the colours 256 times.
struct Numbers
{
    std::int16_t scale, black, redFromRed, blueFromBlue, greenFromBlue, greenFromRed;
};

void Mix(const std::uint8_t* brightness, const std::int16_t* blue, const std::int16_t* red, std::size_t width,
         const Numbers n, std::uint8_t* out)
{
    for (std::size_t i = 0; i < width; ++i)
    {
        const int light = Part(static_cast<std::int16_t>(brightness[i] << 7), n.scale) - n.black;
        out[4 * i] = Byte(light + Part(blue[i], n.blueFromBlue));
        out[4 * i + 1] = Byte(light + Part(blue[i], n.greenFromBlue) + Part(red[i], n.greenFromRed));
        out[4 * i + 2] = Byte(light + Part(red[i], n.redFromRed));
        out[4 * i + 3] = 255;
    }
}

} // namespace

void Colours::Convert(const Planes& p, const ColourMatrix& m, std::uint8_t* pixels, std::ptrdiff_t rowBytes)
{
    if (p.width <= 0 || p.height <= 0)
        return;
    const std::size_t width = static_cast<std::size_t>(p.width), half = (width + 1) / 2;
    const int halfHeight = (p.height + 1) / 2;
    rows_.resize(2 * (half + 2));
    std::int16_t* const blue = rows_.data();
    std::int16_t* const red = blue + half + 2;

    const auto light = [](double number) { return Whole(number * 65536 / 128 * (1 << BITS)); };
    const auto colour = [](double number) { return Whole(number * 65536 / 256 * (1 << BITS)); };
    const Numbers numbers{light(m.scale),         Whole(m.black * m.scale * (1 << BITS)),
                          colour(m.redFromRed),   colour(m.blueFromBlue),
                          colour(m.greenFromBlue), colour(m.greenFromRed)};

    for (int row = 0; row < p.height; ++row)
    {
        const int near = row / 2;
        const int far = std::clamp(row % 2 == 0 ? near - 1 : near + 1, 0, halfHeight - 1);
        BetweenRows(p.blue + near * p.blueRow, p.blue + far * p.blueRow, half, blue);
        BetweenRows(p.red + near * p.redRow, p.red + far * p.redRow, half, red);
        for (std::size_t at = 0; at < width; at += BLOCK)
        {
            const std::size_t count = std::min(BLOCK, width - at);
            std::int16_t blues[BLOCK], reds[BLOCK];
            BetweenSamples(blue + at / 2, count, blues);
            BetweenSamples(red + at / 2, count, reds);
            Mix(p.brightness + row * p.brightnessRow + at, blues, reds, count, numbers, pixels + row * rowBytes + 4 * at);
        }
    }
}

} // namespace septim::movie
