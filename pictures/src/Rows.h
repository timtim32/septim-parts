// Rows of points in any format, as red, green, blue and alpha, and back.
#ifndef SEPTIM_PICTURES_ROWS_H
#define SEPTIM_PICTURES_ROWS_H

#include "Dxt.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace septim::pictures::detail
{
// Numbers with a sign or a point are worked with as float, where 1 is full. For all others 65535 is full.
bool NeedsFloat(Format format) noexcept;

inline constexpr std::uint32_t FULL = 65535;
inline float To255(std::uint16_t v) { return static_cast<float>(v) * (255.0f / FULL); }
inline float To255(float v) { return v > 0 ? (v < 1 ? v * 255 : 255) : 0; } // Also 0 for what is no number.
inline std::uint8_t ToByte(std::uint16_t v) { return static_cast<std::uint8_t>((v * 255u + FULL / 2) / FULL); }
inline std::uint8_t ToByte(float v) { return static_cast<std::uint8_t>(To255(v) + 0.5f); }

// Unpacks one level as it is asked for, row by row. T is std::uint16_t or float, as NeedsFloat says or float for any.
template <class T> class RowReader
{
public:
    // `bytes` holds one whole slice of this size.
    RowReader(Format format, const std::uint8_t* bytes, std::uint32_t width, std::uint32_t height);

    // Width times 4 numbers. They stay until a row of another four is asked for, counted from the top.
    const T* Row(std::uint32_t y);

private:
    void Load(std::uint32_t four);

    Format m_format;
    const std::uint8_t* m_bytes;
    std::uint32_t m_width, m_height, m_loaded = 0xFFFFFFFF;
    std::vector<T> m_rows;
};

// Not for the DXT formats.
template <class T> void PackRow(Format format, const T* row, std::uint32_t width, std::uint8_t* to) noexcept;

// `rowOf(y)` gives width times 4 numbers, and is asked from the top down. In DXT1 a point with an alpha below
// `solidFrom` is a hole; other formats keep their alpha.
template <class T, class RowOf>
void PackLevel(Format format, std::uint32_t width, std::uint32_t height, RowOf&& rowOf, float solidFrom,
               std::uint8_t* to)
{
    const std::size_t unit = UnitBytes(format);
    if (!IsDxt(format))
    {
        for (std::uint32_t y = 0; y < height; ++y)
            PackRow(format, rowOf(y), width, to + y * (width * unit));
        return;
    }
    const std::uint32_t across = (width + 3) / 4;
    std::vector<float> blocks(std::size_t{across} * 64);
    for (std::uint32_t top = 0; top < height; top += 4)
    {
        for (std::uint32_t y = 0; y < 4; ++y)
        {
            // Beyond the edge the last points go on.
            const T* row = rowOf(std::min(top + y, height - 1));
            for (std::uint32_t b = 0; b < across; ++b)
            {
                // Four points beside each other, sixteen numbers at once.
                T beside[16];
                if (b * 4 + 4 <= width)
                    std::memcpy(beside, row + std::size_t{b} * 16, sizeof(beside));
                else
                    for (std::uint32_t x = 0; x < 4; ++x)
                        std::memcpy(beside + x * 4, row + std::size_t{std::min(b * 4 + x, width - 1)} * 4,
                                    4 * sizeof(T));
                float* numbers = &blocks[std::size_t{b} * 64 + y * 16];
                for (int i = 0; i < 16; ++i)
                    numbers[i] = To255(beside[i]);
                for (int i = 3; format == Format::Dxt1 && i < 16; i += 4)
                    numbers[i] = static_cast<float>(beside[i]) >= solidFrom ? 255.0f : 0.0f;
            }
        }
        for (std::uint32_t b = 0; b < across; ++b, to += unit)
        {
            float points[16][4];
            std::memcpy(points, &blocks[std::size_t{b} * 64], sizeof(points));
            PackBlock(format, points, to);
        }
    }
}
} // namespace septim::pictures::detail

#endif
