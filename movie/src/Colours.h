// From the colours of a movie to those of the screen, for the usual kind of movie: one byte of brightness for each pixel,
// and two bytes of colour for each two by two pixels. The colours in between are worked out, not doubled, so the edge of
// something red has no steps and no dark specks.
#ifndef SEPTIM_MOVIE_COLOURS_H
#define SEPTIM_MOVIE_COLOURS_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace septim::movie
{

struct Planes
{
    int width = 0, height = 0;
    const std::uint8_t* brightness = nullptr;
    const std::uint8_t* blue = nullptr; // Half as wide and high, rounded up. Also called Cb,
    const std::uint8_t* red = nullptr;  // and this one Cr.
    std::ptrdiff_t brightnessRow = 0, blueRow = 0, redRow = 0; // Bytes from one row to the next.
};

// How much each value counts: red = scale * (brightness - black) + redFromRed * (Cr - 128), and so on. These are the
// numbers of BT.601 with a range of 16 to 235.
struct ColourMatrix
{
    double black = 16, scale = 255.0 / 219;
    double redFromRed = 1.596, blueFromBlue = 2.017, greenFromBlue = -0.392, greenFromRed = -0.813;
};

class Colours
{
public:
    // Writes blue, green, red and 255 for each pixel.
    void Convert(const Planes& planes, const ColourMatrix& matrix, std::uint8_t* pixels, std::ptrdiff_t rowBytes);

private:
    std::vector<std::int16_t> rows_; // The colours of one row, kept so that not every picture asks for memory.
};

} // namespace septim::movie

#endif
