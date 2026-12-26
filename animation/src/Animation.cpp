// The questions about one track at one moment.
#include "septim/animation/Animation.h"

#include "Channels.h"
#include "Numbers.h"
#include "Text.h"
#include "Turns.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace septim::animation
{
using namespace detail;

namespace
{
Vec3 ToVec3(const std::array<double, 3>& v) { return {ToFloat(v[0]), ToFloat(v[1]), ToFloat(v[2])}; }

// First about x, then y, then z.
Quat TurnByAngles(const ChannelPlace* angles, const Memory& memory, double time, SplineWeights& weights)
{
    std::array<Quat, 3> turns;
    for (std::size_t axis = 0; axis < 3; ++axis)
    {
        if (angles[axis].form == Form::Nothing)
            continue;
        const double half = ValueAt<1>(angles[axis], memory, time, weights)[0] / 2;
        const double sine = std::sin(half);
        turns[axis] = {std::cos(half), axis == 0 ? sine : 0, axis == 1 ? sine : 0, axis == 2 ? sine : 0};
    }
    return turns[2] * turns[1] * turns[0];
}

using Direction = std::array<double, 3>;
Direction Cross(const Direction& a, const Direction& b)
{
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
bool ToLengthOne(Direction& v)
{
    const double length = Length(v);
    if (!(length > 1e-12))
        return false;
    for (double& part : v)
        part /= length;
    return true;
}

// The turn whose matrix has these three columns, which stand square to each other.
Quat FromColumns(const Direction& x, const Direction& y, const Direction& z)
{
    // Each of the four numbers can be found from the diagonal. The largest one gives the others precisely.
    const std::array<double, 4> squares{1 + x[0] + y[1] + z[2], 1 + x[0] - y[1] - z[2], 1 - x[0] + y[1] - z[2],
                                        1 - x[0] - y[1] + z[2]};
    const std::size_t largest =
        static_cast<std::size_t>(std::max_element(squares.begin(), squares.end()) - squares.begin());
    switch (largest)
    {
    case 0:
        return Normalized({squares[0], y[2] - z[1], z[0] - x[2], x[1] - y[0]});
    case 1:
        return Normalized({y[2] - z[1], squares[1], x[1] + y[0], z[0] + x[2]});
    case 2:
        return Normalized({z[0] - x[2], x[1] + y[0], squares[2], y[2] + z[1]});
    default:
        return Normalized({x[1] - y[0], z[0] + x[2], y[2] + z[1], squares[3]});
    }
}

Quat AlongCurve(Direction ahead, int followAxis)
{
    if (!ToLengthOne(ahead))
        return {};
    Direction level = Cross({0, 0, 1}, ahead);
    if (!ToLengthOne(level))
        level = {0, 1, 0}; // Straight up or down every level direction is as good.
    const Direction third = Cross(ahead, level);
    const auto minus = [](const Direction& v) { return Direction{-v[0], -v[1], -v[2]}; };
    if (followAxis == 1)
        return FromColumns(minus(level), ahead, third);
    if (followAxis == 2)
        return FromColumns(minus(third), level, ahead);
    return FromColumns(ahead, level, third);
}

// `channels` are the curve, the share and the table of lengths.
Pose PathAt(const ChannelPlace* channels, int followAxis, const Memory& memory, double time, SplineWeights& weights)
{
    const ChannelPlace& curve = channels[0];
    const ChannelPlace& table = channels[2];
    Pose pose;
    if (curve.form == Form::Nothing)
        return pose;
    pose.hasPlace = true;
    if (table.count == 0)
    {
        pose.place = ToVec3(ValueAt<3>(curve, memory, time, weights));
        return pose;
    }
    double share = channels[1].form == Form::Nothing ? 0 : ValueAt<1>(channels[1], memory, time, weights)[0];
    if (share > 1)
        share -= std::ceil(share) - 1; // Exactly at the end it is the end, as for the clock of a loop.
    else if (share < 0)
        share -= std::floor(share);

    const Place place = FindKey(memory.numbers + table.first, table.count, share);
    const std::size_t pieces = curve.count - 1;
    const std::size_t piece = std::min(place.key / PATH_STEPS, pieces - 1);
    const double from = static_cast<double>(place.key - piece * PATH_STEPS) / PATH_STEPS;
    const double to = std::min(from + 1.0 / PATH_STEPS, 1.0);
    // Within a small step the speed goes in a straight line from what it is at one side to what it is at the other.
    Direction ahead{}, slopeTo{};
    PieceAt(curve, memory, piece, from, ahead);
    PieceAt(curve, memory, piece, to, slopeTo);
    const double v = Length(ahead), w = Length(slopeTo);
    const double below = v + std::sqrt(v * v * (1 - place.u) + w * w * place.u);
    const double u = from + (to - from) * (below > 0 ? std::min(place.u * (v + w) / below, 1.0) : place.u);
    const Direction here = PieceAt(curve, memory, piece, u, ahead);
    if (Direction test = ahead; !ToLengthOne(test))
    {
        // The curve stands still in this point: look where it goes just beside it.
        Direction unused{};
        const double beside = u < 0.5 ? u + 0.01 : u - 0.01;
        const Direction there = PieceAt(curve, memory, piece, beside, unused);
        for (std::size_t part = 0; part < 3; ++part)
            ahead[part] = (there[part] - here[part]) * (u < 0.5 ? 1 : -1);
    }
    pose.place = ToVec3(here);
    pose.turn = ToTurn(AlongCurve(ahead, followAxis));
    pose.hasTurn = true;
    return pose;
}
} // namespace

bool Animation::MovesBone(std::size_t track) const noexcept
{
    if (track >= m_tracks.size())
        return false;
    const Sort sort = m_tracks[track].sort;
    return sort == Sort::Pose || sort == Sort::PoseAngles || sort == Sort::Path;
}

bool Animation::Changes(std::size_t track) const noexcept
{
    if (track >= m_tracks.size())
        return false;
    const std::size_t first = m_tracks[track].firstChannel;
    const std::size_t end = track + 1 < m_tracks.size() ? m_tracks[track + 1].firstChannel : m_channels.size();
    for (std::size_t i = first; i < end; ++i)
        if (m_channels[i].form != Form::Nothing && m_channels[i].form != Form::Fixed && m_channels[i].count > 1)
            return true;
    return false;
}

std::optional<std::size_t> Animation::FindText(const char* text, std::size_t from) const noexcept
{
    for (std::size_t i = from; i < m_textKeys.size(); ++i)
        if (SameText(m_textKeys[i].text, text))
            return i;
    return std::nullopt;
}

Vec3 Animation::RootWay() const noexcept
{
    if (!m_rootTrack)
        return {};
    const Vec3 from = PoseAt(*m_rootTrack, m_begin).place, to = PoseAt(*m_rootTrack, m_end).place;
    return ToVec3({static_cast<double>(to.x) - from.x, static_cast<double>(to.y) - from.y,
                   static_cast<double>(to.z) - from.z});
}

Pose Animation::PoseAt(std::size_t track, double time) const noexcept
{
    SplineWeights weights;
    return PoseWith(track, time, weights);
}

Pose Animation::PoseWith(std::size_t track, double time, SplineWeights& weights) const noexcept
{
    Pose pose;
    if (track >= m_tracks.size())
        return pose;
    const TrackPlace& at = m_tracks[track];
    const ChannelPlace* channels = m_channels.data() + at.firstChannel;
    const Memory memory{m_numbers.data(), m_packed.data()};
    if (at.sort == Sort::Path)
        return PathAt(channels, at.followAxis, memory, time, weights);
    if (at.sort != Sort::Pose && at.sort != Sort::PoseAngles)
        return pose;

    pose.hasPlace = channels[0].form != Form::Nothing;
    if (pose.hasPlace)
        pose.place = ToVec3(ValueAt<3>(channels[0], memory, time, weights));
    pose.hasSize = channels[1].form != Form::Nothing;
    if (pose.hasSize)
        pose.size = ToFloat(ValueAt<1>(channels[1], memory, time, weights)[0]);
    if (at.sort == Sort::Pose)
    {
        pose.hasTurn = channels[2].form != Form::Nothing;
        if (pose.hasTurn)
            pose.turn = ToTurn(TurnAt(channels[2], memory, time, weights));
        return pose;
    }
    pose.hasTurn =
        std::any_of(channels + 2, channels + 5, [](const ChannelPlace& c) { return c.form != Form::Nothing; });
    if (pose.hasTurn)
        pose.turn = ToTurn(TurnByAngles(channels + 2, memory, time, weights));
    return pose;
}

std::optional<float> Animation::NumberAt(std::size_t track, double time) const noexcept
{
    if (track >= m_tracks.size() || m_tracks[track].sort != Sort::Number)
        return std::nullopt;
    const ChannelPlace& channel = m_channels[m_tracks[track].firstChannel];
    if (channel.form == Form::Nothing)
        return std::nullopt;
    SplineWeights weights;
    return ToFloat(ValueAt<1>(channel, {m_numbers.data(), m_packed.data()}, time, weights)[0]);
}

std::optional<Vec3> Animation::PointAt(std::size_t track, double time) const noexcept
{
    if (track >= m_tracks.size() || m_tracks[track].sort != Sort::Point)
        return std::nullopt;
    const ChannelPlace& channel = m_channels[m_tracks[track].firstChannel];
    if (channel.form == Form::Nothing)
        return std::nullopt;
    SplineWeights weights;
    return ToVec3(ValueAt<3>(channel, {m_numbers.data(), m_packed.data()}, time, weights));
}

std::optional<bool> Animation::YesNoAt(std::size_t track, double time) const noexcept
{
    if (track >= m_tracks.size() || m_tracks[track].sort != Sort::YesNo)
        return std::nullopt;
    const ChannelPlace& channel = m_channels[m_tracks[track].firstChannel];
    if (channel.form == Form::Nothing)
        return std::nullopt;
    SplineWeights weights;
    return ValueAt<1>(channel, {m_numbers.data(), m_packed.data()}, time, weights)[0] != 0;
}

std::optional<bool> Animation::YesNoSeen(std::size_t track, YesNoMemory& memory, double time,
                                         bool wholeRound) const noexcept
{
    const std::optional<bool> now = YesNoAt(track, time);
    if (!now)
        return now;
    bool answer = *now;
    const ChannelPlace& channel = m_channels[m_tracks[track].firstChannel];
    if (memory.asked && answer == memory.answer && channel.count > 0)
    {
        const float* times = m_numbers.data() + channel.first;
        const float* values = times + channel.count;
        // Whether the other answer holds anywhere between two moments. The first key to look at is the one that holds
        // right after the first moment.
        const auto occurs = [&](double after, double before)
        {
            if (!(after < before))
                return false;
            const float* end = times + channel.count;
            const float* key = std::upper_bound(times, end, after);
            if (key != times)
                --key;
            do
            {
                if ((values[key - times] != 0) != answer)
                    return true;
                ++key;
            } while (key != end && *key < before);
            return false;
        };
        constexpr double EVER = std::numeric_limits<double>::infinity();
        const bool other = wholeRound            ? occurs(-EVER, EVER)
                           : time < memory.time ? occurs(memory.time, EVER) || occurs(-EVER, time)
                                                : occurs(memory.time, time);
        if (other)
            answer = !answer;
    }
    memory = {time, answer, true};
    return answer;
}
} // namespace septim::animation
