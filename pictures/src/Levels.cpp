#include "Levels.h"

#include "Rows.h"

#include <algorithm>
#include <functional>
#include <type_traits>
#include <utility>

namespace septim::pictures::detail
{
namespace
{
// Which points of a side lie under one point of the next level, and how much of it each covers. With an even side these
// are two halves. With an odd one a point is a little larger than two, so that nothing at the edge is lost.
struct Under
{
    std::uint32_t first = 0, count = 1;
    std::uint32_t weights[3] = {1, 0, 0};
};
Under UnderOf(std::uint32_t side, std::uint32_t point)
{
    const std::uint32_t half = side / 2;
    if (side == 1)
        return {};
    if (side % 2 == 0)
        return {2 * point, 2, {1, 1, 0}};
    return {2 * point, 3, {half - point, half, point + 1}};
}

// Whole numbers stay whole: the largest sum is that of a picture of MOST_SIDE by MOST_SIDE, below 2^61 with holes.
template <class T> using Sum = std::conditional_t<std::is_same_v<T, float>, double, std::uint64_t>;

std::uint16_t Mean(std::uint64_t sum, std::uint64_t whole)
{
    return static_cast<std::uint16_t>((sum + whole / 2) / whole);
}
float Mean(double sum, double whole) { return static_cast<float>(sum / whole); }

// The next level, as the mean of what lies under each point. With `holes` the alpha says how much of a point is there,
// and the colour is that of this part alone.
template <class T, class RowOf>
std::vector<T> Next(std::uint32_t width, std::uint32_t height, RowOf&& rowOf, bool holes)
{
    const std::uint32_t newWidth = Smaller(width, 1), newHeight = Smaller(height, 1);
    std::vector<T> made(std::size_t{newWidth} * newHeight * 4);
    if constexpr (std::is_same_v<T, std::uint16_t>)
        if (width % 2 == 0 && height % 2 == 0 && !holes)
        {
            // Both rows are of the same four, so they are there together. First these two are added up and then the
            // points beside each other, in plain loops that a compiler can make wide.
            std::vector<std::uint32_t> both(std::size_t{width} * 4);
            for (std::uint32_t y = 0; y < newHeight; ++y)
            {
                const T *a = rowOf(2 * y), *b = rowOf(2 * y + 1);
                T* to = &made[std::size_t{y} * newWidth * 4];
                std::uint32_t* sums = both.data();
                for (std::size_t i = 0; i < both.size(); ++i)
                    sums[i] = std::uint32_t{a[i]} + b[i];
                for (std::size_t x = 0; x < newWidth; ++x, sums += 8, to += 4)
                    for (std::size_t c = 0; c < 4; ++c)
                        to[c] = static_cast<T>((sums[c] + sums[4 + c] + 2) / 4);
            }
            return made;
        }

    std::vector<Under> across(newWidth);
    for (std::uint32_t x = 0; x < newWidth; ++x)
        across[x] = UnderOf(width, x);
    const auto wholeOf = [](std::uint32_t side) { return side % 2 == 0 ? 2 : side; };
    const Sum<T> whole = static_cast<Sum<T>>(std::uint64_t{wholeOf(width)} * wholeOf(height));
    std::vector<Sum<T>> sums(std::size_t{newWidth} * 4);
    for (std::uint32_t y = 0; y < newHeight; ++y)
    {
        std::fill(sums.begin(), sums.end(), Sum<T>{});
        const Under down = UnderOf(height, y);
        for (std::uint32_t j = 0; j < down.count; ++j)
        {
            const T* row = rowOf(down.first + j);
            for (std::uint32_t x = 0; x < newWidth; ++x)
                for (std::uint32_t i = 0; i < across[x].count; ++i)
                {
                    const T* point = row + std::size_t{across[x].first + i} * 4;
                    Sum<T> weight = static_cast<Sum<T>>(std::uint64_t{down.weights[j]} * across[x].weights[i]);
                    Sum<T>* sum = &sums[std::size_t{x} * 4];
                    sum[3] += weight * point[3];
                    if (holes)
                        weight *= point[3];
                    for (int c = 0; c < 3; ++c)
                        sum[c] += weight * point[c];
                }
        }
        T* to = &made[std::size_t{y} * newWidth * 4];
        for (std::size_t x = 0; x < newWidth; ++x)
        {
            const Sum<T>* sum = &sums[x * 4];
            const Sum<T> there = holes ? sum[3] : whole;
            for (std::size_t c = 0; c < 3; ++c)
                to[4 * x + c] = there > 0 ? Mean(sum[c], there) : T{};
            to[4 * x + 3] = Mean(sum[3], whole);
        }
    }
    return made;
}

// From which alpha on a point is solid, so that as large a part of the level is as in the first one. Then the holes of
// leaves neither close nor grow from level to level.
template <class T> float SolidFrom(const std::vector<T>& points, double part)
{
    constexpr float NONE = 1e9f;
    std::vector<T> alphas(points.size() / 4);
    for (std::size_t i = 0; i < alphas.size(); ++i)
        alphas[i] = points[4 * i + 3];
    const double wanted = part * static_cast<double>(alphas.size());
    const auto solid = static_cast<std::size_t>(wanted + 0.5);
    if (solid == 0)
        return NONE;
    std::nth_element(alphas.begin(), alphas.begin() + static_cast<std::ptrdiff_t>(solid - 1), alphas.end(),
                     std::greater<>());
    const T last = alphas[solid - 1];
    // Many points can have the same alpha. All of them or none, whichever comes nearest. Where nothing is, nothing can
    // be solid.
    double with = 0, without = 0;
    float above = NONE;
    for (const T a : alphas)
    {
        with += a >= last;
        without += a > last;
        if (a > last)
            above = std::min(above, static_cast<float>(a));
    }
    return last > 0 && with - wanted <= wanted - without ? static_cast<float>(last) : above;
}

template <class T>
void Make(Format from, const std::uint8_t* bytes, std::uint32_t width, std::uint32_t height, Format format,
          std::uint8_t* to)
{
    RowReader<T> reader(from, bytes, width, height);

    // How large a part of the first level is solid. Only DXT1 has holes; elsewhere alpha is a number like the others.
    bool holes = false;
    double part = 1;
    if (format == Format::Dxt1)
    {
        holes = from != Format::Dxt1;
        if (!holes)
            for (std::uint64_t i = 0, size = LevelBytes(from, width, height); i < size && !holes; i += 8)
                holes = HasHole(bytes + i);
        if (holes)
        {
            const T half = std::is_same_v<T, float> ? T(0.5) : T(FULL / 2 + 1);
            std::uint64_t solid = 0;
            for (std::uint32_t y = 0; y < height; ++y)
            {
                const T* row = reader.Row(y);
                for (std::size_t x = 0; x < width; ++x)
                    solid += row[4 * x + 3] >= half;
            }
            part = static_cast<double>(solid) / (static_cast<double>(width) * height);
            holes = part < 1;
        }
    }

    std::vector<T> level;
    if constexpr (std::is_same_v<T, std::uint16_t>)
        if (IsDxt(from) && width % 4 == 0 && height % 4 == 0 && !holes)
        {
            // Straight from the blocks: most pictures of the game go this way.
            const std::size_t across = width / 4, stride = across * 8;
            level.resize(stride * (height / 2));
            for (std::uint32_t y = 0; y < height / 4; ++y)
                HalveBlocks(from, bytes + y * (across * UnitBytes(from)), across, &level[2 * y * stride], stride);
        }
    if (level.empty())
        level = Next<T>(width, height, [&](std::uint32_t y) { return reader.Row(y); }, holes);
    for (;;)
    {
        width = Smaller(width, 1);
        height = Smaller(height, 1);
        const auto rowOf = [&](std::uint32_t y) { return &level[std::size_t{y} * width * 4]; };
        PackLevel<T>(format, width, height, rowOf, holes ? SolidFrom(level, part) : 0.0f, to);
        to += LevelBytes(format, width, height);
        if (width == 1 && height == 1)
            return;
        level = Next<T>(width, height, rowOf, holes);
    }
}
} // namespace

std::uint64_t BytesOfMade(Format format, std::uint32_t width, std::uint32_t height)
{
    std::uint64_t bytes = 0;
    for (std::uint32_t l = 1; l < LevelsOf(std::max(width, height)); ++l)
        bytes += LevelBytes(format, Smaller(width, l), Smaller(height, l));
    return bytes;
}

void MakeLevels(Format from, const std::uint8_t* bytes, std::uint32_t width, std::uint32_t height, Format format,
                std::uint8_t* to)
{
    if (NeedsFloat(from) || NeedsFloat(format))
        Make<float>(from, bytes, width, height, format, to);
    else
        Make<std::uint16_t>(from, bytes, width, height, format, to);
}

void AddLevels(Picture& p)
{
    const std::uint32_t levels = LevelsOf(std::max(p.width, p.height));
    const std::uint64_t bytes = BytesOfMade(p.format, p.width, p.height);
    auto own = std::make_shared<std::vector<std::uint8_t>>(static_cast<std::size_t>(bytes * p.faces));
    std::vector<Level> all;
    all.reserve(std::size_t{p.faces} * levels);
    std::uint8_t* to = own->data();
    for (std::uint32_t f = 0; f < p.faces; ++f)
    {
        all.push_back(p.all[f]);
        MakeLevels(p.format, p.all[f].bytes, p.width, p.height, p.format, to);
        for (std::uint32_t l = 1; l < levels; ++l)
        {
            const std::uint32_t width = Smaller(p.width, l), height = Smaller(p.height, l);
            const auto size = static_cast<std::size_t>(LevelBytes(p.format, width, height));
            all.push_back({to, size, width, height, 1});
            to += size;
        }
    }
    p.all = std::move(all);
    p.levels = levels;
    p.made = levels - 1;
    p.own.push_back(std::move(own));
}
} // namespace septim::pictures::detail
