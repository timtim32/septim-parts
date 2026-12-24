#include "Dxt.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

// How a block is stored: [doc] Microsoft, "Texture Block Compression in Direct3D 9" and "BC1", "BC2", "BC3". How it is
// packed is our own: the line through the colours that is known as principal component analysis, and then the ends that
// fit best by least squares.
namespace septim::pictures::detail
{
namespace
{
struct Colour
{
    int r = 0, g = 0, b = 0;
};

Colour Wide(unsigned c)
{
    const int r = static_cast<int>(c >> 11 & 31), g = static_cast<int>(c >> 5 & 63), b = static_cast<int>(c & 31);
    return {r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2};
}

int Third(int near, int far) { return (2 * near + far + 1) / 3; }

// The four colours of a block. Returns whether the last one is a hole.
bool Palette(unsigned first, unsigned second, bool mayHaveHoles, Colour (&p)[4])
{
    const Colour a = Wide(first), b = Wide(second);
    p[0] = a;
    p[1] = b;
    if (mayHaveHoles && first <= second)
    {
        p[2] = {(a.r + b.r) / 2, (a.g + b.g) / 2, (a.b + b.b) / 2};
        p[3] = {};
        return true;
    }
    p[2] = {Third(a.r, b.r), Third(a.g, b.g), Third(a.b, b.b)};
    p[3] = {Third(b.r, a.r), Third(b.g, a.g), Third(b.b, a.b)};
    return false;
}

void AlphaPalette(int first, int second, int (&p)[8])
{
    p[0] = first;
    p[1] = second;
    if (first > second)
        for (int i = 1; i < 7; ++i)
            p[i + 1] = ((7 - i) * first + i * second + 3) / 7;
    else
    {
        for (int i = 1; i < 5; ++i)
            p[i + 1] = ((5 - i) * first + i * second + 2) / 5;
        p[6] = 0;
        p[7] = 255;
    }
}

unsigned Word(const std::uint8_t* b) { return b[0] | static_cast<unsigned>(b[1]) << 8; }
void PutWord(std::uint8_t* b, unsigned v)
{
    b[0] = static_cast<std::uint8_t>(v);
    b[1] = static_cast<std::uint8_t>(v >> 8);
}

int Whole(float v, int most) { return static_cast<int>(std::clamp(v, 0.0f, static_cast<float>(most)) + 0.5f); }

struct Vec
{
    float r = 0, g = 0, b = 0;
};

unsigned Narrow(const Vec& c)
{
    return static_cast<unsigned>(Whole(c.r * (31 / 255.0f), 31) << 11 | Whole(c.g * (63 / 255.0f), 63) << 5 |
                                 Whole(c.b * (31 / 255.0f), 31));
}

// For a colour that fills a whole block: the two ends of which the point at one third is nearest to each value.
struct Ends
{
    std::uint8_t near = 0, far = 0;
};
struct FlatTable
{
    Ends five[256], six[256];
    FlatTable()
    {
        Fill(five, 31, [](int v) { return v << 3 | v >> 2; });
        Fill(six, 63, [](int v) { return v << 2 | v >> 4; });
    }
    template <class WideOf> static void Fill(Ends (&table)[256], int most, WideOf wide)
    {
        for (int value = 0; value < 256; ++value)
        {
            int best = 1 << 20;
            for (int near = 0; near <= most; ++near)
                for (int far = std::max(near - 4, 0); far <= std::min(near + 4, most); ++far)
                {
                    // Of two that are as good, the ends that lie nearest: cards differ in how they round.
                    const int off = std::abs(Third(wide(near), wide(far)) - value) * 64 + std::abs(near - far);
                    if (off < best)
                    {
                        best = off;
                        table[value] = {static_cast<std::uint8_t>(near), static_cast<std::uint8_t>(far)};
                    }
                }
        }
    }
};

// The points of a block that have a colour.
struct Points
{
    float r[16], g[16], b[16];
    int where[16];
    int count = 0;
};

struct Fit
{
    unsigned first = 0, second = 0;
    std::uint8_t picks[16] = {}; // For each of the points.
    float error = 1e30f;
};

// Gives every point the nearest colour. With holes there are three colours, otherwise four.
Fit Try(const Points& points, unsigned first, unsigned second, bool holes)
{
    Fit fit;
    // The order of the two says whether there can be a hole.
    if (holes ? first > second : first < second)
        std::swap(first, second);
    fit.first = first;
    fit.second = second;
    fit.error = 0;
    Colour p[4];
    Palette(first, second, holes, p);
    const int colours = holes ? 3 : 4;
    float best[16];
    std::fill(best, best + 16, 1e30f);
    int pick[16] = {};
    for (int c = 0; c < colours; ++c)
    {
        const float r = static_cast<float>(p[c].r), g = static_cast<float>(p[c].g), b = static_cast<float>(p[c].b);
        for (int i = 0; i < 16; ++i)
        {
            const float dr = points.r[i] - r, dg = points.g[i] - g, db = points.b[i] - b;
            const float d = dr * dr + dg * dg + db * db;
            pick[i] = d < best[i] ? c : pick[i];
            best[i] = d < best[i] ? d : best[i];
        }
    }
    for (int i = 0; i < points.count; ++i)
    {
        fit.picks[i] = static_cast<std::uint8_t>(pick[i]);
        fit.error += best[i];
    }
    return fit;
}

// The two ends that fit best when every point keeps the colour it has.
bool Better(const Points& points, const Fit& fit, bool holes, Vec& first, Vec& second)
{
    static constexpr float FOUR[4] = {1, 0, 2 / 3.0f, 1 / 3.0f}, THREE[4] = {1, 0, 0.5f, 0};
    float aa = 0, ab = 0, bb = 0;
    Vec a, b;
    for (int i = 0; i < points.count; ++i)
    {
        const float s = holes ? THREE[fit.picks[i]] : FOUR[fit.picks[i]], t = 1 - s;
        aa += s * s;
        ab += s * t;
        bb += t * t;
        a = {a.r + s * points.r[i], a.g + s * points.g[i], a.b + s * points.b[i]};
        b = {b.r + t * points.r[i], b.g + t * points.g[i], b.b + t * points.b[i]};
    }
    const float whole = aa * bb - ab * ab;
    if (!(whole > 1e-4f))
        return false; // All points have one colour.
    const float f = 1 / whole;
    first = {(a.r * bb - b.r * ab) * f, (a.g * bb - b.g * ab) * f, (a.b * bb - b.b * ab) * f};
    second = {(b.r * aa - a.r * ab) * f, (b.g * aa - a.g * ab) * f, (b.b * aa - a.b * ab) * f};
    return true;
}

Fit PackColours(const Points& points, bool holes)
{
    const float share = 1 / static_cast<float>(points.count);
    Vec mean, low{255, 255, 255}, high;
    for (int i = 0; i < points.count; ++i)
    {
        mean = {mean.r + points.r[i] * share, mean.g + points.g[i] * share, mean.b + points.b[i] * share};
        low = {std::min(low.r, points.r[i]), std::min(low.g, points.g[i]), std::min(low.b, points.b[i])};
        high = {std::max(high.r, points.r[i]), std::max(high.g, points.g[i]), std::max(high.b, points.b[i])};
    }
    const float wide = std::max({high.r - low.r, high.g - low.g, high.b - low.b});
    if (wide < 1.5f && !holes)
    {
        static const FlatTable TABLE; // Never changes.
        const Ends r = TABLE.five[Whole(mean.r, 255)], g = TABLE.six[Whole(mean.g, 255)],
                   b = TABLE.five[Whole(mean.b, 255)];
        return Try(points, static_cast<unsigned>(r.near << 11 | g.near << 5 | b.near),
                   static_cast<unsigned>(r.far << 11 | g.far << 5 | b.far), false);
    }

    float rr = 0, rg = 0, rb = 0, gg = 0, gb = 0, bb = 0;
    for (int i = 0; i < points.count; ++i)
    {
        const float r = points.r[i] - mean.r, g = points.g[i] - mean.g, b = points.b[i] - mean.b;
        rr += r * r;
        rg += r * g;
        rb += r * b;
        gg += g * g;
        gb += g * b;
        bb += b * b;
    }
    // The direction in which the colours differ most: the matrix pulls any other toward it.
    Vec line = rr >= gg && rr >= bb ? Vec{rr, rg, rb} : gg >= bb ? Vec{rg, gg, gb} : Vec{rb, gb, bb};
    for (int i = 0; i < 6; ++i)
    {
        const float most = std::max({std::fabs(line.r), std::fabs(line.g), std::fabs(line.b)});
        if (!(most > 1e-6f))
            break;
        const Vec l{line.r / most, line.g / most, line.b / most};
        line = {rr * l.r + rg * l.g + rb * l.b, rg * l.r + gg * l.g + gb * l.b, rb * l.r + gb * l.g + bb * l.b};
    }
    int least = 0, most = 0;
    float leastAt = 1e30f, mostAt = -1e30f;
    for (int i = 0; i < points.count; ++i)
    {
        const float at = points.r[i] * line.r + points.g[i] * line.g + points.b[i] * line.b;
        if (at < leastAt)
        {
            leastAt = at;
            least = i;
        }
        if (at > mostAt)
        {
            mostAt = at;
            most = i;
        }
    }
    Fit fit = Try(points, Narrow({points.r[most], points.g[most], points.b[most]}),
                  Narrow({points.r[least], points.g[least], points.b[least]}), holes);
    for (int i = 0; i < 3 && fit.error > 0; ++i)
    {
        Vec first, second;
        if (!Better(points, fit, holes, first, second))
            break;
        const Fit next = Try(points, Narrow(first), Narrow(second), holes);
        if (!(next.error < fit.error))
            break;
        fit = next;
    }
    return fit;
}

void PackColourBlock(const float (&in)[16][4], bool mayHaveHoles, std::uint8_t* block)
{
    Points points;
    for (int i = 0; i < 16; ++i)
        if (!mayHaveHoles || in[i][3] >= 128)
        {
            points.r[points.count] = in[i][0];
            points.g[points.count] = in[i][1];
            points.b[points.count] = in[i][2];
            points.where[points.count++] = i;
        }
    const bool holes = points.count < 16;
    std::uint32_t picks = holes ? 0xFFFFFFFF : 0;
    Fit fit;
    if (points.count > 0)
    {
        for (int i = points.count; i < 16; ++i) // So that every loop can be over 16.
            points.r[i] = points.g[i] = points.b[i] = 0;
        fit = PackColours(points, holes);
        for (int i = 0; i < points.count; ++i)
        {
            const int at = 2 * points.where[i];
            picks = (picks & ~(3u << at)) | std::uint32_t{fit.picks[i]} << at;
        }
    }
    // Two ends that are equal make a block with holes. Then no point may pick the last colour.
    if (!holes && fit.first == fit.second)
        picks = 0;
    PutWord(block, fit.first);
    PutWord(block + 2, fit.second);
    PutWord(block + 4, picks & 0xFFFF);
    PutWord(block + 6, picks >> 16);
}

float TryAlpha(const float (&in)[16][4], int first, int second, std::uint8_t (&picks)[16])
{
    int p[8];
    AlphaPalette(first, second, p);
    float error = 0;
    for (int i = 0; i < 16; ++i)
    {
        float best = 1e30f;
        for (int c = 0; c < 8; ++c)
        {
            const float d = in[i][3] - static_cast<float>(p[c]);
            if (d * d < best)
            {
                best = d * d;
                picks[i] = static_cast<std::uint8_t>(c);
            }
        }
        error += best;
    }
    return error;
}

void PackAlphaBlock(const float (&in)[16][4], std::uint8_t* block)
{
    // Once with 8 steps between the least and the most, and once with 6 between those that are not 0 or 255, which then
    // have a place of their own.
    float low = 255, high = 0, innerLow = 255, innerHigh = 0;
    for (const auto& point : in)
    {
        const float a = point[3];
        low = std::min(low, a);
        high = std::max(high, a);
        if (a >= 0.5f && a < 254.5f)
        {
            innerLow = std::min(innerLow, a);
            innerHigh = std::max(innerHigh, a);
        }
    }
    int first = Whole(high, 255), second = Whole(low, 255);
    std::uint8_t picks[16] = {};
    if (first != second)
    {
        const float error = TryAlpha(in, first, second, picks);
        if (error > 0 && (low < 0.5f || high >= 254.5f))
        {
            const bool none = innerLow > innerHigh;
            const int a = none ? 0 : Whole(innerLow, 255), b = none ? 255 : Whole(innerHigh, 255);
            std::uint8_t others[16];
            if (TryAlpha(in, a, b, others) < error)
            {
                first = a;
                second = b;
                std::memcpy(picks, others, sizeof(picks));
            }
        }
    }
    block[0] = static_cast<std::uint8_t>(first);
    block[1] = static_cast<std::uint8_t>(second);
    std::uint64_t bits = 0;
    for (int i = 0; i < 16; ++i)
        bits |= std::uint64_t{picks[i]} << 3 * i;
    for (int i = 0; i < 6; ++i)
        block[2 + i] = static_cast<std::uint8_t>(bits >> 8 * i);
}
} // namespace

void UnpackBlock(Format format, const std::uint8_t* block, std::uint8_t (&points)[16][4]) noexcept
{
    const bool one = format == Format::Dxt1;
    const std::uint8_t* colours = one ? block : block + 8;
    Colour p[4];
    const bool hole = Palette(Word(colours), Word(colours + 2), one, p);
    const std::uint32_t picks = Word(colours + 4) | std::uint32_t{Word(colours + 6)} << 16;
    std::uint8_t four[4][4];
    for (int i = 0; i < 4; ++i)
    {
        four[i][0] = static_cast<std::uint8_t>(p[i].r);
        four[i][1] = static_cast<std::uint8_t>(p[i].g);
        four[i][2] = static_cast<std::uint8_t>(p[i].b);
        four[i][3] = hole && i == 3 ? 0 : 255;
    }
    for (int i = 0; i < 16; ++i)
        std::memcpy(points[i], four[picks >> 2 * i & 3], 4);
    if (format == Format::Dxt2 || format == Format::Dxt3)
        for (int i = 0; i < 16; ++i)
            points[i][3] = static_cast<std::uint8_t>((block[i / 2] >> 4 * (i % 2) & 15) * 17);
    else if (!one)
    {
        int alpha[8];
        AlphaPalette(block[0], block[1], alpha);
        std::uint64_t bits = 0;
        for (int i = 0; i < 6; ++i)
            bits |= std::uint64_t{block[2 + i]} << 8 * i;
        for (int i = 0; i < 16; ++i)
            points[i][3] = static_cast<std::uint8_t>(alpha[bits >> 3 * i & 7]);
    }
}

void HalveBlocks(Format format, const std::uint8_t* blocks, std::size_t count, std::uint16_t* to,
                 std::size_t stride) noexcept
{
    const bool one = format == Format::Dxt1, four = format == Format::Dxt2 || format == Format::Dxt3;
    for (std::size_t n = 0; n < count; ++n, blocks += one ? 8 : 16)
    {
        // Four sums in one number, 16 bits each: four times 255 is far below the next one.
        const std::uint8_t* colours = one ? blocks : blocks + 8;
        Colour p[4];
        const bool hole = Palette(Word(colours), Word(colours + 2), one, p);
        std::uint64_t wide[4];
        for (int i = 0; i < 4; ++i)
        {
            const std::uint16_t lanes[4] = {static_cast<std::uint16_t>(p[i].r), static_cast<std::uint16_t>(p[i].g),
                                            static_cast<std::uint16_t>(p[i].b),
                                            static_cast<std::uint16_t>(one && !(hole && i == 3) ? 255 : 0)};
            std::memcpy(&wide[i], lanes, 8);
        }
        std::uint16_t sums[4][4];
        for (int half = 0; half < 2; ++half)
        {
            const unsigned picks = Word(colours + 4 + 2 * half);
            const std::uint64_t left =
                wide[picks & 3] + wide[picks >> 2 & 3] + wide[picks >> 8 & 3] + wide[picks >> 10 & 3];
            const std::uint64_t right =
                wide[picks >> 4 & 3] + wide[picks >> 6 & 3] + wide[picks >> 12 & 3] + wide[picks >> 14];
            std::memcpy(sums[2 * half], &left, 8);
            std::memcpy(sums[2 * half + 1], &right, 8);
        }
        if (four)
            for (int half = 0; half < 2; ++half)
            {
                // Two points of one row in a byte, 4 bits each.
                const std::uint8_t* a = blocks + 4 * half;
                const auto both = [](unsigned v) { return (v & 15) + (v >> 4); };
                sums[2 * half][3] = static_cast<std::uint16_t>((both(a[0]) + both(a[2])) * 17);
                sums[2 * half + 1][3] = static_cast<std::uint16_t>((both(a[1]) + both(a[3])) * 17);
            }
        else if (!one)
        {
            int alpha[8];
            AlphaPalette(blocks[0], blocks[1], alpha);
            for (int half = 0; half < 2; ++half)
            {
                const std::uint8_t* a = blocks + 2 + 3 * half;
                const std::uint32_t bits = a[0] | std::uint32_t{a[1]} << 8 | std::uint32_t{a[2]} << 16;
                const auto two = [&](int at) { return alpha[bits >> at & 7] + alpha[bits >> (at + 3) & 7]; };
                sums[2 * half][3] = static_cast<std::uint16_t>(two(0) + two(12));
                sums[2 * half + 1][3] = static_cast<std::uint16_t>(two(6) + two(18));
            }
        }
        std::memcpy(to + 8 * n, sums[0], 16);
        std::memcpy(to + stride + 8 * n, sums[2], 16);
    }
    // From sums of four bytes to means with 16 bits, where a byte v stands for 257 v.
    for (std::size_t row = 0; row < 2; ++row, to += stride)
        for (std::size_t i = 0; i < 8 * count; ++i)
            to[i] = static_cast<std::uint16_t>((to[i] * 257u + 2) / 4);
}

void PackBlock(Format format, const float (&points)[16][4], std::uint8_t* block) noexcept
{
    if (format == Format::Dxt1)
        return PackColourBlock(points, true, block);
    PackColourBlock(points, false, block + 8);
    if (format == Format::Dxt4 || format == Format::Dxt5)
        return PackAlphaBlock(points, block);
    for (int i = 0; i < 8; ++i)
        block[i] =
            static_cast<std::uint8_t>(Whole(points[2 * i][3] / 17, 15) | Whole(points[2 * i + 1][3] / 17, 15) << 4);
}

bool HasHole(const std::uint8_t* block) noexcept
{
    if (Word(block) > Word(block + 2))
        return false;
    const std::uint32_t picks = Word(block + 4) | std::uint32_t{Word(block + 6)} << 16;
    return (picks & picks >> 1 & 0x55555555) != 0;
}
} // namespace septim::pictures::detail
