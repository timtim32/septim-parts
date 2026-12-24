// What is left of a change between movements, and how it runs out. Chapter 11 of BEHAVIOUR.md.
#ifndef SEPTIM_ANIMATION_REMAINDER_H
#define SEPTIM_ANIMATION_REMAINDER_H

#include "Numbers.h"
#include "Turns.h"
#include "septim/animation/Player.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace septim::animation::detail
{
// How one pose lies from another, or how fast it goes: a place, a turn as its axis times its whole angle, and a size.
using Step7 = std::array<double, 7>;

// The three of those, and how much a remainder may grow in each before it shrinks: 5 units, 15 degrees, and for the
// size a tenth. The last is an own choice.
struct Stretch
{
    std::size_t first, end;
    double most;
};
inline constexpr std::array<Stretch, 3> STRETCHES{{{0, 3, 5.0}, {3, 6, 0.26179938779914944}, {6, 7, 0.1}}};

inline Step7 Times(Step7 step, double by)
{
    for (double& v : step)
        v *= by;
    return step;
}
inline double Dot(const Step7& a, const Step7& b, const Stretch& of)
{
    double sum = 0;
    for (std::size_t i = of.first; i < of.end; ++i)
        sum += a[i] * b[i];
    return sum;
}
inline double Length(const Step7& step, const Stretch& of) { return std::sqrt(Dot(step, step, of)); }

inline Quat ToQuat(const Turn& t) { return {t.w, t.x, t.y, t.z}; }

// The step from `from` to `to`. What one of the two does not say has none. The turn goes the short way round, or, when
// there is one, the way that is nearest to `near`.
inline Step7 StepTo(const Pose& from, const Pose& to, const Step7* near = nullptr)
{
    Step7 step{};
    if (from.hasPlace && to.hasPlace)
    {
        step[0] = static_cast<double>(to.place.x) - from.place.x;
        step[1] = static_cast<double>(to.place.y) - from.place.y;
        step[2] = static_cast<double>(to.place.z) - from.place.z;
    }
    if (from.hasTurn && to.hasTurn)
    {
        Quat turn = Normalized(ToQuat(to.turn) * Back(ToQuat(from.turn)));
        const Quat like = near ? Exp({(*near)[3] / 2, (*near)[4] / 2, (*near)[5] / 2}) : Quat();
        if (Dot(turn, like) < 0)
            turn = -turn;
        const HalfAngle half = Log(turn);
        step[3] = 2 * half.x;
        step[4] = 2 * half.y;
        step[5] = 2 * half.z;
    }
    if (from.hasSize && to.hasSize)
        step[6] = static_cast<double>(to.size) - from.size;
    return step;
}

inline Pose Moved(Pose pose, const Step7& step)
{
    if (pose.hasPlace)
        pose.place = {ToFloat(pose.place.x + step[0]), ToFloat(pose.place.y + step[1]),
                      ToFloat(pose.place.z + step[2])};
    if (pose.hasTurn)
        pose.turn = ToTurn(Normalized(Exp({step[3] / 2, step[4] / 2, step[5] / 2}) * ToQuat(pose.turn)));
    if (pose.hasSize)
        pose.size = ToFloat(pose.size + step[6]);
    return pose;
}

// Of the difference and of the speed, what is left at a share of the length: a curve of the fifth degree, that begins
// without acceleration and ends without speed or acceleration.
inline std::array<double, 2> LeftAt(double share)
{
    if (share <= 0) // Before its begin it came in a straight line.
        return {1, share};
    if (share >= 1)
        return {0, 0};
    const double rest = 1 - share, cube = rest * rest * rest;
    return {cube * (1 + share * (3 + 6 * share)), cube * share * (1 + 3 * share)};
}
inline Step7 StepAt(const Remainder& remainder, double passed)
{
    Step7 step{};
    if (!(remainder.length > 0))
        return step;
    const std::array<double, 2> left = LeftAt(passed / remainder.length);
    for (std::size_t i = 0; i < step.size(); ++i)
        step[i] = remainder.apart[i] * left[0] + remainder.speed[i] * left[1];
    return step;
}

// Speeds are taken over this time, in seconds.
inline constexpr double SPEED_OVER = 1.0 / 60;

// How much of `speed` can stay, so that the remainder nowhere gets more than `most` longer than it begins.
inline double SpeedKept(const Step7& apart, const Step7& speed, const Stretch& of, double most)
{
    // Of the speed there is never more left than this.
    constexpr double MOST_LEFT = 0.2;
    if (Length(speed, of) * MOST_LEFT <= most)
        return 1;
    constexpr int LOOKS = 48;
    const double longest = Length(apart, of) + most;
    double kept = 1;
    for (int i = 1; i < LOOKS; ++i)
    {
        const std::array<double, 2> left = LeftAt(static_cast<double>(i) / LOOKS);
        const double aa = left[0] * left[0] * Dot(apart, apart, of), ab = left[0] * left[1] * Dot(apart, speed, of),
                     bb = left[1] * left[1] * Dot(speed, speed, of);
        if (aa + 2 * ab + bb > longest * longest)
            kept = std::min(kept, (std::sqrt(ab * ab + bb * (longest * longest - aa)) - ab) / bb);
    }
    return kept;
}

// A bone was at `from` a time `since` ago and went at `speed`; now it aims at `aim`, that goes at `aimSpeed`. Both
// speeds are steps in SPEED_OVER.
inline Remainder BeginRemainder(const Pose& from, const Step7& speed, double since, const Pose& aim,
                                const Step7& aimSpeed, double length)
{
    Remainder remainder;
    // Until now it went on as it went.
    Step7 went = Times(speed, since / SPEED_OVER);
    const Step7 stood = StepTo(aim, from);
    Step7 apart = StepTo(aim, Moved(from, went));
    for (const Stretch& of : STRETCHES)
        if (const double by = Length(went, of); Length(apart, of) - Length(stood, of) > of.most)
            for (std::size_t i = of.first; i < of.end; ++i)
                went[i] *= of.most / by;
    const Pose now = Moved(from, went);
    apart = StepTo(aim, now);
    const Step7 before = StepTo(Moved(aim, Times(aimSpeed, -1)), Moved(now, Times(speed, -1)), &apart);
    Step7 runs;
    for (std::size_t i = 0; i < runs.size(); ++i)
        runs[i] = (apart[i] - before[i]) * (length / SPEED_OVER);
    for (const Stretch& of : STRETCHES)
    {
        const double grown = std::max(Length(apart, of) - Length(stood, of), 0.0);
        const double kept = SpeedKept(apart, runs, of, std::max(of.most - grown, 0.0));
        for (std::size_t i = of.first; i < of.end; ++i)
        {
            remainder.apart[i] = ToFloat(apart[i]);
            remainder.speed[i] = ToFloat(runs[i] * kept);
        }
    }
    remainder.length = ToFloat(length);
    return remainder;
}
} // namespace septim::animation::detail

#endif
