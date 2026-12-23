#include "Rows.h"

#include <cmath>

namespace septim::pictures::detail
{
namespace
{
// From whole numbers of `most` steps, and to them.
template <class T> T From(std::uint32_t v, std::uint32_t most);
template <> std::uint16_t From(std::uint32_t v, std::uint32_t most)
{
    return static_cast<std::uint16_t>((v * FULL + most / 2) / most);
}
template <> float From(std::uint32_t v, std::uint32_t most) { return static_cast<float>(v) / static_cast<float>(most); }

std::uint32_t To(std::uint16_t v, std::uint32_t most) { return (v * most + FULL / 2) / FULL; }
std::uint32_t To(float v, std::uint32_t most)
{
    const float m = static_cast<float>(most);
    return static_cast<std::uint32_t>((v > 0 ? (v < 1 ? v : 1) : 0) * m + 0.5f);
}

float ToFloat(std::uint16_t v) { return static_cast<float>(v) / FULL; }
float ToFloat(float v) { return v; }
template <class T> T FromFloat(float v);
template <> float FromFloat(float v) { return v; }
template <> std::uint16_t FromFloat(float v) { return static_cast<std::uint16_t>(To(v, FULL)); }

std::uint32_t Word(const std::uint8_t* b) { return b[0] | std::uint32_t{b[1]} << 8; }
void PutWord(std::uint8_t* b, std::uint32_t v)
{
    b[0] = static_cast<std::uint8_t>(v);
    b[1] = static_cast<std::uint8_t>(v >> 8);
}
float Float(const std::uint8_t* b)
{
    const std::uint32_t bits = Word(b) | Word(b + 2) << 16;
    float v;
    std::memcpy(&v, &bits, 4);
    return v;
}
void PutFloat(std::uint8_t* b, float v)
{
    std::uint32_t bits;
    std::memcpy(&bits, &v, 4);
    PutWord(b, bits & 0xFFFF);
    PutWord(b + 2, bits >> 16);
}

// Numbers with a point of 16 bits: a sign, 5 bits for the power of two and 10 for the rest. [doc] IEEE 754, binary16.
float Half(const std::uint8_t* b)
{
    const std::uint32_t v = Word(b), power = v >> 10 & 31, rest = v & 1023;
    const float size = power == 31 ? (rest ? NAN : INFINITY)
                       : power     ? std::ldexp(static_cast<float>(1024 + rest), static_cast<int>(power) - 25)
                                   : std::ldexp(static_cast<float>(rest), -24);
    return v & 0x8000 ? -size : size;
}
void PutHalf(std::uint8_t* b, float v)
{
    const float size = std::fabs(v);
    std::uint32_t out;
    if (!(size < 65520.0f)) // Rounds to a power that is too large, or is no number.
        out = size >= 65520.0f ? 0x7C00 : 0x7E00;
    else
    {
        int power = 0;
        std::frexp(size, &power);
        power = std::max(power, -13); // Below that all numbers have the same steps.
        const auto rest = static_cast<std::uint32_t>(std::ldexp(size, 11 - power) + 0.5f);
        // A rest that is rounded up to 2048 makes the power one larger by itself.
        out = rest < 1024 ? rest : static_cast<std::uint32_t>(power + 13) * 1024 + rest;
    }
    PutWord(b, out | (std::signbit(v) ? 0x8000u : 0u));
}

// A colour of 5 or 6 bits: the highest bits are repeated at the end, as in DXT.
std::uint32_t Wide5(std::uint32_t v) { return v << 3 | v >> 2; }
std::uint32_t Wide6(std::uint32_t v) { return v << 2 | v >> 4; }

template <class T> void UnpackRow(Format format, const std::uint8_t* from, std::uint32_t width, T* to)
{
    const T full = From<T>(1, 1), none{};
    const auto each = [&](std::size_t bytes, auto point)
    {
        for (std::uint32_t x = 0; x < width; ++x)
            point(from + x * bytes, to + std::size_t{x} * 4);
    };
    const auto put = [](T* p, T r, T g, T b, T a)
    {
        p[0] = r;
        p[1] = g;
        p[2] = b;
        p[3] = a;
    };
    const auto byte = [](std::uint32_t v) { return From<T>(v, 255); };
    using In = const std::uint8_t*;
    switch (format)
    {
    case Format::Bgra8:
        return each(4, [&](In b, T* p) { put(p, byte(b[2]), byte(b[1]), byte(b[0]), byte(b[3])); });
    case Format::Bgrx8:
        return each(4, [&](In b, T* p) { put(p, byte(b[2]), byte(b[1]), byte(b[0]), full); });
    case Format::Rgba8:
        return each(4, [&](In b, T* p) { put(p, byte(b[0]), byte(b[1]), byte(b[2]), byte(b[3])); });
    case Format::Rgbx8:
        return each(4, [&](In b, T* p) { put(p, byte(b[0]), byte(b[1]), byte(b[2]), full); });
    case Format::Bgr8:
        return each(3, [&](In b, T* p) { put(p, byte(b[2]), byte(b[1]), byte(b[0]), full); });
    case Format::Rgb8:
        return each(3, [&](In b, T* p) { put(p, byte(b[0]), byte(b[1]), byte(b[2]), full); });
    case Format::R5G6B5:
        return each(2,
                    [&](In b, T* p)
                    {
                        const std::uint32_t v = Word(b);
                        put(p, byte(Wide5(v >> 11)), byte(Wide6(v >> 5 & 63)), byte(Wide5(v & 31)), full);
                    });
    case Format::A1Rgb5:
    case Format::X1Rgb5:
        return each(2,
                    [&](In b, T* p)
                    {
                        const std::uint32_t v = Word(b);
                        put(p, byte(Wide5(v >> 10 & 31)), byte(Wide5(v >> 5 & 31)), byte(Wide5(v & 31)),
                            format == Format::X1Rgb5 || v >> 15 ? full : none);
                    });
    case Format::A4Rgb4:
    case Format::X4Rgb4:
        return each(2,
                    [&](In b, T* p)
                    {
                        const std::uint32_t v = Word(b);
                        put(p, From<T>(v >> 8 & 15, 15), From<T>(v >> 4 & 15, 15), From<T>(v & 15, 15),
                            format == Format::X4Rgb4 ? full : From<T>(v >> 12, 15));
                    });
    case Format::Grey8:
        return each(1, [&](In b, T* p) { put(p, byte(b[0]), byte(b[0]), byte(b[0]), full); });
    case Format::Grey8A8:
        return each(2, [&](In b, T* p) { put(p, byte(b[0]), byte(b[0]), byte(b[0]), byte(b[1])); });
    case Format::A8:
        return each(1, [&](In b, T* p) { put(p, none, none, none, byte(b[0])); });
    case Format::Grey16:
        return each(2,
                    [&](In b, T* p)
                    {
                        const T grey = From<T>(Word(b), FULL);
                        put(p, grey, grey, grey, full);
                    });
    case Format::Signed8x2:
    {
        const auto sign = [](std::uint8_t v)
        { return FromFloat<T>(static_cast<float>(std::max(v < 128 ? int{v} : int{v} - 256, -127)) / 127); };
        return each(2, [&](In b, T* p) { put(p, sign(b[0]), sign(b[1]), full, full); });
    }
    case Format::Half1:
        return each(2, [&](In b, T* p) { put(p, FromFloat<T>(Half(b)), full, full, full); });
    case Format::Half2:
        return each(4, [&](In b, T* p) { put(p, FromFloat<T>(Half(b)), FromFloat<T>(Half(b + 2)), full, full); });
    case Format::Half4:
        return each(8,
                    [&](In b, T* p)
                    {
                        put(p, FromFloat<T>(Half(b)), FromFloat<T>(Half(b + 2)), FromFloat<T>(Half(b + 4)),
                            FromFloat<T>(Half(b + 6)));
                    });
    case Format::Float1:
        return each(4, [&](In b, T* p) { put(p, FromFloat<T>(Float(b)), full, full, full); });
    case Format::Float2:
        return each(8, [&](In b, T* p) { put(p, FromFloat<T>(Float(b)), FromFloat<T>(Float(b + 4)), full, full); });
    case Format::Float4:
        return each(16,
                    [&](In b, T* p)
                    {
                        put(p, FromFloat<T>(Float(b)), FromFloat<T>(Float(b + 4)), FromFloat<T>(Float(b + 8)),
                            FromFloat<T>(Float(b + 12)));
                    });
    case Format::Dxt1:
    case Format::Dxt2:
    case Format::Dxt3:
    case Format::Dxt4:
    case Format::Dxt5:
        break;
    }
}
} // namespace

bool NeedsFloat(Format format) noexcept { return format >= Format::Signed8x2; }

template <class T>
RowReader<T>::RowReader(Format format, const std::uint8_t* bytes, std::uint32_t width, std::uint32_t height)
    : m_format(format), m_bytes(bytes), m_width(width), m_height(height), m_rows(std::size_t{(width + 3) / 4 * 4} * 16)
{
}

template <class T> const T* RowReader<T>::Row(std::uint32_t y)
{
    if (y / 4 != m_loaded)
        Load(y / 4);
    return &m_rows[std::size_t{y % 4} * ((m_width + 3) / 4 * 4) * 4];
}

template <class T> void RowReader<T>::Load(std::uint32_t four)
{
    m_loaded = four;
    const std::size_t unit = UnitBytes(m_format), across = (m_width + 3) / 4, stride = across * 16;
    if (!IsDxt(m_format))
    {
        for (std::uint32_t y = four * 4; y < std::min(four * 4 + 4, m_height); ++y)
            UnpackRow(m_format, m_bytes + y * (m_width * unit), m_width, &m_rows[y % 4 * stride]);
        return;
    }
    const std::uint8_t* block = m_bytes + four * (across * unit);
    for (std::size_t b = 0; b < across; ++b, block += unit)
    {
        std::uint8_t points[16][4];
        UnpackBlock(m_format, block, points);
        // Sixteen numbers at once: four points beside each other.
        for (std::size_t y = 0; y < 4; ++y)
        {
            std::uint8_t beside[16];
            std::memcpy(beside, points[4 * y], sizeof(beside));
            T* to = &m_rows[y * stride + b * 16];
            for (std::size_t i = 0; i < 16; ++i)
                to[i] = From<T>(beside[i], 255);
        }
    }
}

template <class T> void PackRow(Format format, const T* row, std::uint32_t width, std::uint8_t* to) noexcept
{
    const std::size_t unit = UnitBytes(format);
    for (std::uint32_t x = 0; x < width; ++x, row += 4, to += unit)
    {
        switch (format)
        {
        case Format::Bgra8:
        case Format::Bgrx8:
        case Format::Bgr8:
            to[0] = ToByte(row[2]);
            to[1] = ToByte(row[1]);
            to[2] = ToByte(row[0]);
            break;
        case Format::Rgba8:
        case Format::Rgbx8:
        case Format::Rgb8:
            to[0] = ToByte(row[0]);
            to[1] = ToByte(row[1]);
            to[2] = ToByte(row[2]);
            break;
        case Format::R5G6B5:
            PutWord(to, To(row[0], 31) << 11 | To(row[1], 63) << 5 | To(row[2], 31));
            break;
        case Format::A1Rgb5:
        case Format::X1Rgb5:
            PutWord(to, (format == Format::X1Rgb5 ? 1 : To(row[3], 1)) << 15 | To(row[0], 31) << 10 |
                            To(row[1], 31) << 5 | To(row[2], 31));
            break;
        case Format::A4Rgb4:
        case Format::X4Rgb4:
            PutWord(to, (format == Format::X4Rgb4 ? 15 : To(row[3], 15)) << 12 | To(row[0], 15) << 8 |
                            To(row[1], 15) << 4 | To(row[2], 15));
            break;
        case Format::Grey8A8:
            to[1] = ToByte(row[3]);
            [[fallthrough]];
        case Format::Grey8:
            to[0] = ToByte(row[0]);
            break;
        case Format::A8:
            to[0] = ToByte(row[3]);
            break;
        case Format::Grey16:
            PutWord(to, To(row[0], FULL));
            break;
        case Format::Signed8x2:
            for (std::size_t c = 0; c < 2; ++c)
            {
                const float v = ToFloat(row[c]), kept = v > -1 ? (v < 1 ? v : 1) : -1; // -1 for what is no number.
                to[c] = static_cast<std::uint8_t>(static_cast<int>(std::floor(kept * 127 + 0.5f)));
            }
            break;
        case Format::Half1:
        case Format::Half2:
        case Format::Half4:
            for (std::size_t c = 0; c < unit / 2; ++c)
                PutHalf(to + 2 * c, ToFloat(row[c]));
            break;
        case Format::Float1:
        case Format::Float2:
        case Format::Float4:
            for (std::size_t c = 0; c < unit / 4; ++c)
                PutFloat(to + 4 * c, ToFloat(row[c]));
            break;
        case Format::Dxt1:
        case Format::Dxt2:
        case Format::Dxt3:
        case Format::Dxt4:
        case Format::Dxt5:
            return;
        }
        if (format == Format::Bgra8 || format == Format::Rgba8)
            to[3] = ToByte(row[3]);
        else if (format == Format::Bgrx8 || format == Format::Rgbx8)
            to[3] = 255;
    }
}

template class RowReader<std::uint16_t>;
template class RowReader<float>;
template void PackRow(Format, const std::uint16_t*, std::uint32_t, std::uint8_t*) noexcept;
template void PackRow(Format, const float*, std::uint32_t, std::uint8_t*) noexcept;
} // namespace septim::pictures::detail
