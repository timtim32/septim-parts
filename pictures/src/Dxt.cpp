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

// How often the ends of a block are worked out again with the steps that the points took.
constexpr int AGAIN = 3;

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

// One number for each point of a block. The loops over these are plain, and sums go in four parts, so that a compiler
// can do four points at once.
using Sixteen = float[16];

float Sum(const Sixteen& v)
{
    float part[4] = {};
    for (int i = 0; i < 16; i += 4)
        for (int l = 0; l < 4; ++l)
            part[l] += v[i + l];
    return part[0] + part[1] + (part[2] + part[3]);
}
// Of the products of two.
float Sum(const Sixteen& v, const Sixteen& w)
{
    float part[4] = {};
    for (int i = 0; i < 16; i += 4)
        for (int l = 0; l < 4; ++l)
            part[l] += v[i + l] * w[i + l];
    return part[0] + part[1] + (part[2] + part[3]);
}

struct Colours
{
    Sixteen r, g, b;
    Sixteen there; // 0 for a hole, 1 for all others.
    float count;
};

struct Fit
{
    unsigned first = 0, second = 0;
    Sixteen steps; // Of each point, from the second end to the first.
    float error = 1e30f;
};

// Between the ends lie two colours, or one in a block with holes. So the first end lies three or two steps away.
float StepsOf(bool holes) { return holes ? 2.0f : 3.0f; }

// Gives every point the nearest colour: all of them lie on one line, so its place along that line says which.
void Try(const Colours& points, unsigned first, unsigned second, bool holes, Fit& fit)
{
    // The order of the two says whether there can be a hole.
    if (holes ? first > second : first < second)
        std::swap(first, second);
    fit.first = first;
    fit.second = second;
    const Colour one = Wide(first), other = Wide(second);
    const float r = static_cast<float>(other.r), g = static_cast<float>(other.g), b = static_cast<float>(other.b);
    const float dr = static_cast<float>(one.r) - r, dg = static_cast<float>(one.g) - g,
                db = static_cast<float>(one.b) - b;
    const float all = StepsOf(holes), length = dr * dr + dg * dg + db * db;
    const float scale = length > 0 ? all / length : 0, share = 1 / all;
    // With two equal ends every point gets the first.
    const float half = length > 0 ? 0.5f : all;
    Sixteen off;
    for (int i = 0; i < 16; ++i)
    {
        const float x = points.r[i] - r, y = points.g[i] - g, z = points.b[i] - b;
        float at = (x * dr + y * dg + z * db) * scale;
        at = at > 0 ? at : 0;
        at = (at < all ? at : all) + half;
        const float step = static_cast<float>(static_cast<int>(at)), part = step * share;
        const float ex = x - part * dr, ey = y - part * dg, ez = z - part * db;
        fit.steps[i] = step;
        off[i] = (ex * ex + ey * ey + ez * ez) * points.there[i];
    }
    fit.error = Sum(off);
}

// The two ends that fit best when every point keeps its step. The points are given from their mean, so that their sum
// is 0: then it is the straight line through them, with the steps as the places along it.
bool Better(const Colours& points, const Vec& mean, const Sixteen& steps, bool holes, Vec& first, Vec& second)
{
    Sixteen s;
    for (int i = 0; i < 16; ++i)
        s[i] = steps[i] * points.there[i];
    const float sum = Sum(s), whole = points.count * Sum(s, s) - sum * sum;
    if (!(whole > 0.5f)) // It is a whole number.
        return false;    // All points have one colour.
    const float up = (StepsOf(holes) * points.count - sum) / whole, down = sum / whole;
    const float r = Sum(s, points.r), g = Sum(s, points.g), b = Sum(s, points.b);
    first = {mean.r + r * up, mean.g + g * up, mean.b + b * up};
    second = {mean.r - r * down, mean.g - g * down, mean.b - b * down};
    return true;
}

void PackColours(const Colours& points, bool holes, Fit& fit)
{
    const float share = 1 / points.count;
    const Vec mean{Sum(points.r, points.there) * share, Sum(points.g, points.there) * share,
                   Sum(points.b, points.there) * share};
    Colours from = points; // The mean.
    Sixteen &r = from.r, &g = from.g, &b = from.b;
    for (int i = 0; i < 16; ++i)
    {
        r[i] = (points.r[i] - mean.r) * points.there[i];
        g[i] = (points.g[i] - mean.g) * points.there[i];
        b[i] = (points.b[i] - mean.b) * points.there[i];
    }
    const float rr = Sum(r, r), gg = Sum(g, g), bb = Sum(b, b);
    if (rr + gg + bb < 4 && !holes) // Half a step from the mean, or less.
    {
        static const FlatTable TABLE; // Never changes.
        const Ends one = TABLE.five[Whole(mean.r, 255)], two = TABLE.six[Whole(mean.g, 255)],
                   three = TABLE.five[Whole(mean.b, 255)];
        return Try(points, static_cast<unsigned>(one.near << 11 | two.near << 5 | three.near),
                   static_cast<unsigned>(one.far << 11 | two.far << 5 | three.far), false, fit);
    }

    // The direction in which the colours differ most: the matrix pulls any other toward it.
    const float rg = Sum(r, g), rb = Sum(r, b), gb = Sum(g, b);
    Vec line = rr >= gg && rr >= bb ? Vec{rr, rg, rb} : gg >= bb ? Vec{rg, gg, gb} : Vec{rb, gb, bb};
    const float small = 1 / (rr + gg + bb + 1e-6f); // Keeps the numbers near 1.
    for (int i = 0; i < 4; ++i)
        line = {(rr * line.r + rg * line.g + rb * line.b) * small, (rg * line.r + gg * line.g + gb * line.b) * small,
                (rb * line.r + gb * line.g + bb * line.b) * small};
    Sixteen at;
    float low[4] = {}, high[4] = {}; // The mean lies at 0, and a hole too.
    for (int i = 0; i < 16; i += 4)
        for (int l = 0; l < 4; ++l)
        {
            const float v = r[i + l] * line.r + g[i + l] * line.g + b[i + l] * line.b;
            at[i + l] = v;
            low[l] = v < low[l] ? v : low[l];
            high[l] = v > high[l] ? v : high[l];
        }
    const float least = std::min(std::min(low[0], low[1]), std::min(low[2], low[3]));
    const float most = std::max(std::max(high[0], high[1]), std::max(high[2], high[3]));

    // Every point takes a step as if the ends were the outermost points. The best ends for those steps are the first
    // try.
    Vec first = mean, second = mean;
    if (most > least)
    {
        const float scale = StepsOf(holes) / (most - least);
        for (int i = 0; i < 16; ++i)
            fit.steps[i] = static_cast<float>(static_cast<int>((at[i] - least) * scale + 0.5f));
        Better(from, mean, fit.steps, holes, first, second);
    }
    Try(points, Narrow(first), Narrow(second), holes, fit);
    for (int i = 0; i < AGAIN && fit.error > 0; ++i)
    {
        if (!Better(from, mean, fit.steps, holes, first, second))
            break;
        const unsigned one = Narrow(first), other = Narrow(second);
        if ((one == fit.first && other == fit.second) || (one == fit.second && other == fit.first))
            break;
        Fit next;
        Try(points, one, other, holes, next);
        if (!(next.error < fit.error))
            break;
        fit = next;
    }
}

void PackColourBlock(const float (&in)[4][16], bool mayHaveHoles, std::uint8_t* block)
{
    Colours points;
    for (int i = 0; i < 16; ++i)
    {
        points.r[i] = in[0][i];
        points.g[i] = in[1][i];
        points.b[i] = in[2][i];
        points.there[i] = !mayHaveHoles || in[3][i] >= 128 ? 1.0f : 0.0f;
    }
    points.count = Sum(points.there);
    const bool holes = points.count < 16;
    std::uint32_t picks = 0;
    Fit fit;
    if (points.count > 0)
        PackColours(points, holes, fit);
    // Which number stands for a step. Two ends that are equal make a block with holes, and there every point has the
    // first.
    static constexpr std::uint32_t FOUR[4] = {1, 3, 2, 0}, THREE[4] = {1, 2, 0, 0};
    const std::uint32_t(&numbers)[4] = holes ? THREE : FOUR;
    for (int i = 0; i < 16; ++i)
        picks |= (points.there[i] > 0 ? numbers[static_cast<int>(fit.steps[i])] : 3u) << 2 * i;
    PutWord(block, fit.first);
    PutWord(block + 2, fit.second);
    PutWord(block + 4, picks & 0xFFFF);
    PutWord(block + 6, picks >> 16);
}

void PackAlphaBlock(const float (&in)[4][16], std::uint8_t* block)
{
    const Sixteen& alpha = in[3];
    // Once with 8 values from the least to the most, and once with 6 between those that are not 0 or 255, which then
    // have a place of their own.
    float lows[4] = {255, 255, 255, 255}, highs[4] = {}, innerLows[4] = {255, 255, 255, 255}, innerHighs[4] = {};
    for (int i = 0; i < 16; i += 4)
        for (int l = 0; l < 4; ++l)
        {
            const float a = alpha[i + l];
            const float up = a < 0.5f ? 255 : a, down = a >= 254.5f ? 0 : a;
            lows[l] = a < lows[l] ? a : lows[l];
            highs[l] = a > highs[l] ? a : highs[l];
            innerLows[l] = up < innerLows[l] ? up : innerLows[l];
            innerHighs[l] = down > innerHighs[l] ? down : innerHighs[l];
        }
    const auto least = [](const float(&v)[4]) { return std::min(std::min(v[0], v[1]), std::min(v[2], v[3])); };
    const auto most = [](const float(&v)[4]) { return std::max(std::max(v[0], v[1]), std::max(v[2], v[3])); };
    const float low = least(lows), high = most(highs);
    int first = Whole(high, 255), second = Whole(low, 255);
    std::uint64_t bits = 0;
    if (first != second)
    {
        const float from = static_cast<float>(second), scale = 7 / static_cast<float>(first - second),
                    back = static_cast<float>(first - second) / 7;
        std::int32_t steps[16];
        Sixteen off;
        for (int i = 0; i < 16; ++i)
        {
            float at = (alpha[i] - from) * scale;
            at = at > 0 ? at : 0;
            steps[i] = static_cast<std::int32_t>((at < 7 ? at : 7) + 0.5f);
            off[i] = alpha[i] - from - static_cast<float>(steps[i]) * back;
        }
        const float error = Sum(off, off);
        static constexpr std::uint8_t EIGHT[8] = {1, 7, 6, 5, 4, 3, 2, 0};
        const std::uint8_t* numbers = EIGHT;
        if (error > 1 && (low < 0.5f || high >= 254.5f))
        {
            const float innerLow = least(innerLows), innerHigh = most(innerHighs);
            const bool none = innerLow > innerHigh; // Only 0 and 255.
            const int one = none ? 0 : Whole(innerLow, 255), other = none ? 255 : Whole(innerHigh, 255);
            const float start = static_cast<float>(one), width = static_cast<float>(other - one);
            const float closer = width > 0 ? 5 / width : 0, wider = width / 5;
            std::int32_t others[16];
            for (int i = 0; i < 16; ++i)
            {
                const float a = alpha[i];
                float at = (a - start) * closer;
                at = at > 0 ? at : 0;
                const std::int32_t step = static_cast<std::int32_t>((at < 5 ? at : 5) + 0.5f);
                const float d = a - start - static_cast<float>(step) * wider, full = 255 - a;
                const float inside = d * d, black = a * a, white = full * full;
                const float ends = black < white ? black : white;
                const std::int32_t end = black < white ? 6 : 7;
                others[i] = ends < inside ? end : step;
                off[i] = ends < inside ? ends : inside;
            }
            if (Sum(off) < error)
            {
                static constexpr std::uint8_t SIX[8] = {0, 2, 3, 4, 5, 1, 6, 7};
                numbers = SIX;
                first = one;
                second = other;
                std::memcpy(steps, others, sizeof(steps));
            }
        }
        for (int i = 0; i < 16; ++i)
            bits |= std::uint64_t{numbers[steps[i]]} << 3 * i;
    }
    block[0] = static_cast<std::uint8_t>(first);
    block[1] = static_cast<std::uint8_t>(second);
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

void PackBlock(Format format, const float (&points)[4][16], std::uint8_t* block) noexcept
{
    if (format == Format::Dxt1)
        return PackColourBlock(points, true, block);
    PackColourBlock(points, false, block + 8);
    if (format == Format::Dxt4 || format == Format::Dxt5)
        return PackAlphaBlock(points, block);
    for (int i = 0; i < 8; ++i)
        block[i] =
            static_cast<std::uint8_t>(Whole(points[3][2 * i] / 17, 15) | Whole(points[3][2 * i + 1] / 17, 15) << 4);
}

bool HasHole(const std::uint8_t* block) noexcept
{
    if (Word(block) > Word(block + 2))
        return false;
    const std::uint32_t picks = Word(block + 4) | std::uint32_t{Word(block + 6)} << 16;
    return (picks & picks >> 1 & 0x55555555) != 0;
}
} // namespace septim::pictures::detail
