// The value of one channel at a moment.
#ifndef SEPTIM_ANIMATION_CHANNELS_H
#define SEPTIM_ANIMATION_CHANNELS_H

#include "Numbers.h"
#include "Turns.h"
#include "septim/animation/Animation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace septim::animation::detail
{
// The numbers that the channels of one animation point into.
struct Memory
{
    const float* numbers = nullptr;
    const std::int16_t* packed = nullptr;
};

// Between which keys a moment lies. At the moment of a key the answer is that key, and of two keys at one moment the
// first; `next` is then the same as `key`. Before the first key and after the last one it is that key.
struct Place
{
    std::size_t key = 0, next = 0;
    double u = 0;
};

inline Place FindKey(const float* times, std::size_t count, double time)
{
    const std::size_t next = static_cast<std::size_t>(std::lower_bound(times, times + count, time) - times);
    if (next == count)
        return {count - 1, count - 1, 0};
    if (next == 0 || times[next] == time)
        return {next, next, 0};
    const double from = times[next - 1];
    return {next - 1, next, (time - from) / (times[next] - from)};
}

// The four points that count at a moment and how much each does. All splines of an animation usually have the same
// number of points, so the last answer is kept.
struct SplineWeights
{
    std::uint32_t count = 0;
    float begin = 0, end = 0;
    double time = 0;
    std::size_t first = 0;
    std::array<double, 4> weight{};

    void At(const ChannelPlace& channel, double at)
    {
        if (count == channel.count && begin == channel.begin && end == channel.end && time == at)
            return;
        count = channel.count;
        begin = channel.begin;
        end = channel.end;
        time = at;

        const double pieces = static_cast<double>(count - 3);
        const double length = static_cast<double>(end) - begin;
        double x = length > 0 ? (at - begin) / length * pieces : 0;
        x = x > 0 ? std::min(x, pieces) : 0; // Also for a moment that is no number.
        first = std::min(static_cast<std::size_t>(x), static_cast<std::size_t>(count - 4));

        // The method of Cox and de Boor. The first and the last knot count four times.
        const auto knot = [&](std::size_t i) { return i <= 3 ? 0.0 : std::min(static_cast<double>(i - 3), pieces); };
        const std::size_t span = first + 3;
        std::array<double, 4> left{}, right{};
        weight = {1, 0, 0, 0};
        for (std::size_t degree = 1; degree <= 3; ++degree)
        {
            left[degree] = x - knot(span + 1 - degree);
            right[degree] = knot(span + degree) - x;
            double carried = 0;
            for (std::size_t r = 0; r < degree; ++r)
            {
                const double part = weight[r] / (right[r + 1] + left[degree - r]);
                weight[r] = carried + right[r + 1] * part;
                carried = left[degree - r] * part;
            }
            weight[degree] = carried;
        }
    }
};

template <std::size_t N>
std::array<double, N> SplineAt(const ChannelPlace& channel, const Memory& memory, double time, SplineWeights& weights)
{
    weights.At(channel, time);
    std::array<double, N> sum{};
    for (std::size_t i = 0; i < 4; ++i)
    {
        const std::size_t at = channel.first + (weights.first + i) * N;
        for (std::size_t part = 0; part < N; ++part)
        {
            const double point = channel.form == Form::Spline ? memory.numbers[at + part] : memory.packed[at + part];
            sum[part] += weights.weight[i] * point;
        }
    }
    if (channel.form == Form::PackedSpline)
        for (double& v : sum)
            v = v / 32767 * channel.halfRange + channel.offset;
    return sum;
}

// Between two keys of a Curve; `slope` is how fast the value changes with u.
template <std::size_t N>
std::array<double, N> CurveAt(const float* key, const float* next, double u, std::array<double, N>* slope = nullptr)
{
    std::array<double, N> value{};
    for (std::size_t part = 0; part < N; ++part)
    {
        const double p = key[part], way = next[part] - p;
        const double a = key[2 * N + part], b = next[N + part]; // Leaves the one, arrives at the other.
        const double square = 3 * way - 2 * a - b, cube = a + b - 2 * way;
        value[part] = p + (a + (square + cube * u) * u) * u;
        if (slope)
            (*slope)[part] = a + (2 * square + 3 * cube * u) * u;
    }
    return value;
}

// On a piece of the curve of a path, whatever the moments of its keys are. The curve has two keys or more.
inline std::array<double, 3> PieceAt(const ChannelPlace& curve, const Memory& memory, std::size_t piece, double u,
                                     std::array<double, 3>& slope)
{
    const float* values = memory.numbers + curve.first + curve.count;
    if (curve.form == Form::Curve)
        return CurveAt<3>(values + piece * 3 * CURVE_WIDTH, values + (piece + 1) * 3 * CURVE_WIDTH, u, &slope);
    const float* key = values + piece * 3;
    std::array<double, 3> value{};
    for (std::size_t part = 0; part < 3; ++part)
    {
        slope[part] = static_cast<double>(key[3 + part]) - key[part]; // Steps too: a curve has none.
        value[part] = key[part] + slope[part] * u;
    }
    return value;
}

inline double Length(const std::array<double, 3>& v) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

// For numbers and places. The channel says something: its form is not Nothing.
template <std::size_t N>
std::array<double, N> ValueAt(const ChannelPlace& channel, const Memory& memory, double time, SplineWeights& weights)
{
    if (channel.form == Form::Spline || channel.form == Form::PackedSpline)
        return SplineAt<N>(channel, memory, time, weights);

    const float* times = memory.numbers + channel.first;
    const float* values = times + channel.count;
    std::array<double, N> value{};
    if (channel.form == Form::Fixed)
    {
        std::copy_n(times, N, value.begin());
        return value;
    }
    const Place place = FindKey(times, channel.count, time);
    if (channel.form == Form::Curve)
        return CurveAt<N>(values + place.key * N * CURVE_WIDTH, values + place.next * N * CURVE_WIDTH, place.u);

    const float* key = values + place.key * N;
    const float* next = values + place.next * N;
    const double u = channel.form == Form::Step ? 0 : place.u;
    for (std::size_t part = 0; part < N; ++part)
        value[part] = key[part] * (1 - u) + next[part] * u;
    return value;
}

inline Quat ToQuat(const float* v) { return {v[0], v[1], v[2], v[3]}; }

// Of length 1.
inline Quat TurnAt(const ChannelPlace& channel, const Memory& memory, double time, SplineWeights& weights)
{
    if (channel.form == Form::Spline || channel.form == Form::PackedSpline)
    {
        const std::array<double, 4> v = SplineAt<4>(channel, memory, time, weights);
        return Normalized({v[0], v[1], v[2], v[3]});
    }
    const float* times = memory.numbers + channel.first;
    if (channel.form == Form::Fixed)
        return Normalized(ToQuat(times));

    const float* values = times + channel.count;
    const Place place = FindKey(times, channel.count, time);
    const std::size_t width = channel.form == Form::Curve ? 4 * CURVE_WIDTH : 4;
    const float* key = values + place.key * width;
    const float* next = values + place.next * width;
    if (channel.form == Form::Step || place.key == place.next)
        return Normalized(ToQuat(key));
    const Quat straight = Way(ToQuat(key), ToQuat(next), place.u);
    if (channel.form == Form::Straight)
        return straight;
    // The way of Shoemake, "Quaternion Calculus and Fast Animation" (1987).
    const Quat helpers = Way(ToQuat(key + 8), ToQuat(next + 4), place.u);
    return Way(straight, helpers, 2 * place.u * (1 - place.u));
}
} // namespace septim::animation::detail

#endif
