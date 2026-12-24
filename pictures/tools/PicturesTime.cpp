// pictures_time [FILE.dds...]: how long it takes to make the smaller levels of DXT pictures, and how far those are from
// the exact mean. Of each file only the first level counts. Without files it makes up pictures of its own.
#include "septim/pictures/Points.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace septim::pictures;

namespace
{
using Bytes = std::vector<std::uint8_t>;

void Put(Bytes& to, std::size_t at, std::uint32_t v)
{
    for (std::size_t i = 0; i < 4; ++i)
        to[at + i] = static_cast<std::uint8_t>(v >> 8 * i);
}

// A file with only this level.
Bytes FileOf(Format format, const std::uint8_t* bytes, std::size_t size, std::uint32_t width, std::uint32_t height)
{
    Bytes file(128 + size);
    const char* const names[] = {"DXT1", "DXT2", "DXT3", "DXT4", "DXT5"};
    std::copy_n("DDS ", 4, file.begin());
    Put(file, 4, 124);
    Put(file, 8, 0x1007);
    Put(file, 12, height);
    Put(file, 16, width);
    Put(file, 76, 32);
    Put(file, 80, 4);
    std::copy_n(names[static_cast<int>(format)], 4, file.begin() + 84);
    Put(file, 108, 0x1000);
    std::copy_n(bytes, size, file.begin() + 128);
    return file;
}

// Soft hills with some grain, and an alpha of its own.
Bytes MadeUp(Format format, std::uint32_t side, float grain)
{
    Bytes points(std::size_t{side} * side * 4);
    std::uint32_t chance = 1;
    for (std::uint32_t y = 0; y < side; ++y)
        for (std::uint32_t x = 0; x < side; ++x)
        {
            const float u = static_cast<float>(x), v = static_cast<float>(y);
            const float hill = std::sin(u * 0.05f) * std::cos(v * 0.031f);
            chance = chance * 1664525 + 1013904223;
            const float loose = (static_cast<float>(chance >> 24) - 128) * grain;
            const float four[4] = {130 + 70 * hill + loose, 110 + 50 * hill + loose,
                                   90 + 60 * std::sin(v * 0.07f) + loose,
                                   format == Format::Dxt1 ? 255 : 128 + 160 * std::cos(u * 0.02f + v * 0.04f)};
            for (std::size_t c = 0; c < 4; ++c)
                points[(std::size_t{y} * side + x) * 4 + c] =
                    static_cast<std::uint8_t>(std::clamp(four[c], 0.0f, 255.0f));
        }
    std::string error;
    const auto p = FromPoints({Format::Rgba8, points.data(), points.size(), side, side}, format, false, error);
    return p ? FileOf(format, p->At(0).bytes, p->At(0).size, side, side) : Bytes();
}

struct Kind
{
    std::size_t pictures = 0;
    double points = 0, milliseconds = 0;
    double colour = 0, alpha = 0, colours = 0, alphas = 0; // Sums of squares, and of how many.
};

std::vector<float> Plain(const Picture& p, std::uint32_t level)
{
    const Level& l = p.At(level);
    Bytes bytes(std::size_t{l.width} * l.height * 4);
    ToPoints(p.format, l, Order::RedFirst, bytes.data(), bytes.size());
    return {bytes.begin(), bytes.end()};
}

// How far the levels are from the mean of what lies under each point. Only for sides that are powers of two.
void Compare(const Picture& p, Kind& kind)
{
    std::vector<float> exact = Plain(p, 0);
    for (std::uint32_t l = 1; l < p.levels; ++l)
    {
        const std::uint32_t w = p.At(l - 1).width, h = p.At(l - 1).height, nw = p.At(l).width, nh = p.At(l).height;
        std::vector<float> next(std::size_t{nw} * nh * 4);
        for (std::uint32_t y = 0; y < nh; ++y)
            for (std::uint32_t x = 0; x < nw; ++x)
                for (std::size_t c = 0; c < 4; ++c)
                {
                    const auto at = [&](std::uint32_t i, std::uint32_t j) {
                        return exact[(std::size_t{std::min(2 * y + j, h - 1)} * w + std::min(2 * x + i, w - 1)) * 4 +
                                     c];
                    };
                    next[(std::size_t{y} * nw + x) * 4 + c] = (at(0, 0) + at(1, 0) + at(0, 1) + at(1, 1)) / 4;
                }
        exact = std::move(next);
        const std::vector<float> made = Plain(p, l);
        for (std::size_t i = 0; i < made.size(); ++i)
        {
            const double d = made[i] - exact[i];
            (i % 4 == 3 ? kind.alpha : kind.colour) += d * d;
            (i % 4 == 3 ? kind.alphas : kind.colours) += 1;
        }
    }
}
} // namespace

int main(int count, char** words)
{
    std::vector<Bytes> files;
    for (int i = 1; i < count; ++i)
    {
        std::ifstream in(words[i], std::ios::binary);
        const Bytes whole((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        std::string error;
        const auto p = Read(whole.data(), whole.size(), words[i], {0, 1, false}, error);
        if (p && p->format <= Format::Dxt5 && p->faces == 1 && std::max(p->width, p->height) > 1)
            files.push_back(FileOf(p->format, p->At(0).bytes, p->At(0).size, p->width, p->height));
    }
    if (count == 1)
        for (const Format format : {Format::Dxt1, Format::Dxt3, Format::Dxt5})
            for (const float grain : {0.0f, 0.1f, 0.4f})
                files.push_back(MadeUp(format, 512, grain));

    std::array<Kind, 5> kinds;
    for (const Bytes& file : files)
    {
        std::string error;
        double best = 1e9;
        std::optional<Picture> p;
        for (int round = 0; round < 15; ++round) // The best: other programs run on this computer too.
        {
            const auto begin = std::chrono::steady_clock::now();
            p = Read(file.data(), file.size(), "made.dds", {}, error);
            best = std::min(
                best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count());
        }
        if (!p)
            continue;
        Kind& kind = kinds[static_cast<std::size_t>(p->format)];
        ++kind.pictures;
        kind.points += static_cast<double>(p->width) * p->height;
        kind.milliseconds += best;
        Compare(*p, kind);
    }
    Kind all;
    for (std::size_t f = 0; f < kinds.size(); ++f)
    {
        const Kind& k = kinds[f];
        if (k.pictures == 0)
            continue;
        std::printf(
            "DXT%zu: %4zu pictures, %5.1f million points, %6.2f ms, %5.2f ns a point; off by %.3f, alpha %.3f\n", f + 1,
            k.pictures, k.points / 1e6, k.milliseconds, k.milliseconds * 1e6 / k.points,
            std::sqrt(k.colour / k.colours), std::sqrt(k.alpha / k.alphas));
        all.pictures += k.pictures;
        all.points += k.points;
        all.milliseconds += k.milliseconds;
    }
    std::printf("all:  %4zu pictures, %5.1f million points, %6.2f ms\n", all.pictures, all.points / 1e6,
                all.milliseconds);
    return all.pictures ? 0 : 1;
}
