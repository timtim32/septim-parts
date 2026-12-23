// Checks the data of an animation and brings it into the form that is quick to ask: all numbers in one row, the slopes
// and helpers of the keys worked out.
#include "Channels.h"
#include "Numbers.h"
#include "Text.h"
#include "Turns.h"
#include "septim/animation/Animation.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <limits>
#include <type_traits>
#include <utility>

namespace septim::animation
{
using namespace detail;

namespace
{
// The files write this where there is no value.
constexpr double NO_VALUE = std::numeric_limits<float>::lowest();

template <typename V> bool Finite(const V& v)
{
    for (const double part : Split(v))
        if (!std::isfinite(part))
            return false;
    return true;
}

// The lengths of the pieces before and after a key, as shares of both together.
struct Lengths
{
    double before = 0, after = 0;
};
template <typename V> Lengths SharesAround(const std::vector<Key<V>>& keys, std::size_t i)
{
    const double at = keys[i].time;
    const double before = i > 0 ? at - keys[i - 1].time : 0;
    const double after = i + 1 < keys.size() ? keys[i + 1].time - at : 0;
    const double both = before + after;
    if (!(both > 0))
        return {};
    return {before / both, after / both};
}

// The slopes of Kochanek and Bartels, "Interpolating Splines with Local Tension, Continuity, and Bias Control"
// (SIGGRAPH 1984), with their correction for keys that are not evenly spaced.
template <typename V> void SlopesOfTcb(const std::vector<Key<V>>& keys, std::size_t i, Parts<V>& arriving,
                                       Parts<V>& leaving)
{
    const bool isFirst = i == 0, isLast = i + 1 == keys.size();
    const Parts<V> here = Split(keys[i].value);
    const Parts<V> last = Split(keys[isFirst ? i : i - 1].value);
    const Parts<V> next = Split(keys[isLast ? i : i + 1].value);
    const Lengths lengths = isFirst || isLast ? Lengths{0.5, 0.5} : SharesAround(keys, i);
    const double t = keys[i].tension, c = keys[i].continuity, b = keys[i].bias;
    for (std::size_t part = 0; part < here.size(); ++part)
    {
        double before = here[part] - last[part], after = next[part] - here[part];
        if (isFirst)
            before = after;
        else if (isLast)
            after = before;
        arriving[part] = (1 - t) * ((1 - c) * (1 + b) * before + (1 + c) * (1 - b) * after) * lengths.before;
        leaving[part] = (1 - t) * ((1 + c) * (1 + b) * before + (1 - c) * (1 - b) * after) * lengths.after;
    }
}

Quat Beside(const Quat& q, const HalfAngle& before, double shareBefore, const HalfAngle& after, double shareAfter)
{
    return q * Exp({before.x * shareBefore + after.x * shareAfter, before.y * shareBefore + after.y * shareAfter,
                    before.z * shareBefore + after.z * shareAfter});
}
} // namespace

class Builder
{
public:
    explicit Builder(Animation& animation) : m_to(animation) {}

    const std::string& Error() const { return m_error; }

    bool Add(const PoseTrack& track)
    {
        const bool angles = std::holds_alternative<Angles>(track.turn);
        Start(angles ? Sort::PoseAngles : Sort::Pose);
        if (!Add(track.place) || !Add(track.size))
            return false;
        if (!angles)
            return Add(std::get<Channel<Turn>>(track.turn));
        for (const Channel<float>& angle : std::get<Angles>(track.turn))
            if (!Add(angle))
                return false;
        return true;
    }

    bool Add(const Channel<float>& track, Sort sort)
    {
        Start(sort);
        return Add(track);
    }
    bool Add(const Channel<Vec3>& track, Sort sort)
    {
        Start(sort);
        return Add(track);
    }

    bool Add(const YesNoTrack& track)
    {
        Channel<float> steps;
        steps.kind = KeyKind::Step;
        if (track.fixed)
            steps.fixed = *track.fixed ? 1.0f : 0.0f;
        steps.keys.resize(track.keys.size());
        for (std::size_t i = 0; i < track.keys.size(); ++i)
        {
            steps.keys[i].time = track.keys[i].time;
            steps.keys[i].value = track.keys[i].value ? 1.0f : 0.0f;
        }
        if (!Add(steps, Sort::YesNo))
            return false;
        m_to.m_tracks.back().missesNothing = track.missesNothing;
        return true;
    }

    bool Add(const PathTrack& track)
    {
        if (track.followAxis < 0 || track.followAxis > 2)
            return Fail("an unknown axis to follow a curve");
        if (!track.curve.points.empty() || !track.curve.packedPoints.empty())
            return Fail("a curve to follow must be made of keys");
        Start(Sort::Path);
        m_to.m_tracks.back().followAxis = static_cast<std::uint8_t>(track.followAxis);
        return Add(track.curve) && Add(track.share) && AddLengths();
    }

    // Everything but the tracks.
    bool AddFrame(const AnimationData& data)
    {
        if (!std::isfinite(data.begin) || !std::isfinite(data.end) || data.end < data.begin)
            return Fail("no good begin and end");
        if (!std::isfinite(data.speed) || !(data.speed > 0))
            return Fail("a speed that does not go forward");
        m_to.m_name = data.name;
        m_to.m_begin = data.begin;
        m_to.m_end = data.end;
        m_to.m_speed = data.speed;
        m_to.m_loops = data.loops;
        for (const TextKey& key : data.textKeys)
        {
            if (!std::isfinite(key.time))
                return Fail("a text key at a moment that is not a finite number");
            // Outside the animation it would never be told.
            const float time = std::min(std::max(key.time, data.begin), data.end);
            for (std::size_t from = 0; from < key.text.size();)
            {
                const std::size_t to = std::min(key.text.find_first_of("\r\n", from), key.text.size());
                if (to > from)
                    m_to.m_textKeys.push_back({time, key.text.substr(from, to - from)});
                from = to + 1;
            }
        }
        std::stable_sort(m_to.m_textKeys.begin(), m_to.m_textKeys.end(),
                         [](const TextKey& a, const TextKey& b) { return a.time < b.time; });
        for (std::size_t i = 0; i < m_to.m_textKeys.size(); ++i)
            if (BeginsWith(m_to.m_textKeys[i].text, "m:"))
                m_to.m_marks.push_back(static_cast<std::uint32_t>(i));
        return true;
    }

    // Whose track is the root, and the rule that its child, which has the up and down of walking, goes along with it.
    void AddTargets(const AnimationData& data)
    {
        for (const TrackData& track : data.tracks)
        {
            m_to.m_targets.push_back(track.target);
            m_to.m_priorities.push_back(track.priority);
        }
        if (data.root.empty())
            return;
        for (std::size_t i = 0; i < data.tracks.size() && !m_to.m_rootTrack; ++i)
            if (m_to.MovesBone(i) && SameText(data.tracks[i].target.node, data.root))
                m_to.m_rootTrack = i;
        for (std::size_t i = 0; i < data.tracks.size() && m_to.m_rootTrack; ++i)
            if (m_to.MovesBone(i) && SameText(data.tracks[i].target.node, data.root + " NonAccum"))
                m_to.m_priorities[i] = m_to.m_priorities[*m_to.m_rootTrack];
    }

private:
    bool Fail(const char* why)
    {
        m_error = why;
        return false;
    }

    void Start(Sort sort)
    {
        TrackPlace place;
        place.sort = sort;
        place.firstChannel = static_cast<std::uint32_t>(m_to.m_channels.size());
        m_to.m_tracks.push_back(place);
    }

    template <std::size_t N> void Write(const std::array<double, N>& parts)
    {
        for (const double part : parts)
            m_to.m_numbers.push_back(ToFloat(part));
    }
    void Write(const Quat& q) { Write(std::array<double, 4>{q.w, q.x, q.y, q.z}); }

    template <typename V> bool Add(const Channel<V>& from)
    {
        constexpr std::size_t MOST = std::numeric_limits<std::uint32_t>::max() / 64;
        if (from.keys.size() > MOST || from.points.size() > MOST || from.packedPoints.size() > MOST ||
            m_to.m_numbers.size() > MOST || m_to.m_packed.size() > MOST || m_to.m_channels.size() > MOST)
            return Fail("too many keys");

        const bool hasKeys = !from.keys.empty(), hasPoints = !from.points.empty();
        const bool isPacked = !from.packedPoints.empty();
        if ((hasKeys && (hasPoints || isPacked)) || (hasPoints && isPacked))
            return Fail("keys and points in one channel");
        ChannelPlace to;
        to.first = static_cast<std::uint32_t>(m_to.m_numbers.size());
        const bool good = hasKeys                 ? AddKeys(from, to)
                          : hasPoints || isPacked ? AddSpline(from, to)
                                                  : AddFixed(from, to);
        m_to.m_channels.push_back(to);
        return good;
    }

    template <typename V> bool AddFixed(const Channel<V>& from, ChannelPlace& to)
    {
        if (!from.fixed)
            return true;
        const Parts<V> parts = Split(*from.fixed);
        for (const double part : parts)
            if (part == NO_VALUE)
                return true;
        if (!Finite(*from.fixed))
            return Fail("a value that is not a finite number");
        to.form = Form::Fixed;
        Write(parts);
        return true;
    }

    template <typename V> bool AddSpline(const Channel<V>& from, ChannelPlace& to)
    {
        constexpr std::size_t N = WIDTH<V>;
        const bool isPacked = from.points.empty();
        const std::size_t count = isPacked ? from.packedPoints.size() / N : from.points.size();
        if (isPacked && from.packedPoints.size() % N != 0)
            return Fail("a spline whose last point is not complete");
        if (count < 4)
            return Fail("a spline of fewer than 4 points");
        if (!std::isfinite(from.begin) || !std::isfinite(from.end) || from.end < from.begin)
            return Fail("a spline without a good begin and end");
        to.form = isPacked ? Form::PackedSpline : Form::Spline;
        to.count = static_cast<std::uint32_t>(count);
        to.begin = from.begin;
        to.end = from.end;
        if (isPacked)
        {
            if (!std::isfinite(from.offset) || !std::isfinite(from.halfRange))
                return Fail("a packed spline without a good offset and range");
            to.offset = from.offset;
            to.halfRange = from.halfRange;
            to.first = static_cast<std::uint32_t>(m_to.m_packed.size());
            m_to.m_packed.insert(m_to.m_packed.end(), from.packedPoints.begin(), from.packedPoints.end());
            return true;
        }
        for (const V& point : from.points)
        {
            if (!Finite(point))
                return Fail("a point that is not a finite number");
            Write(Split(point));
        }
        return true;
    }

    template <typename V> bool AddKeys(const Channel<V>& from, ChannelPlace& to)
    {
        const std::vector<Key<V>>& keys = from.keys;
        switch (from.kind)
        {
        case KeyKind::Straight:
            to.form = Form::Straight;
            break;
        case KeyKind::Step:
            to.form = Form::Step;
            break;
        case KeyKind::Slopes:
        case KeyKind::Tcb:
            to.form = Form::Curve;
            break;
        default:
            return Fail("an unknown kind of key");
        }
        for (std::size_t i = 0; i < keys.size(); ++i)
        {
            const Key<V>& key = keys[i];
            if (!std::isfinite(key.time) || !Finite(key.value))
                return Fail("a key that is not a finite number");
            if (i > 0 && key.time < keys[i - 1].time)
                return Fail("keys that are not in order of time");
            if (from.kind == KeyKind::Slopes && (!Finite(key.arriving) || !Finite(key.leaving)))
                return Fail("a slope that is not a finite number");
            if (from.kind == KeyKind::Tcb &&
                (!std::isfinite(key.tension) || !std::isfinite(key.continuity) || !std::isfinite(key.bias)))
                return Fail("a tension, continuity or bias that is not a finite number");
        }

        to.count = static_cast<std::uint32_t>(keys.size());
        for (const Key<V>& key : keys)
            m_to.m_numbers.push_back(key.time);
        if constexpr (std::is_same_v<V, Turn>)
            WriteTurns(from, to.form);
        else
            WriteValues(from, to.form);
        return true;
    }

    template <typename V> void WriteValues(const Channel<V>& from, Form form)
    {
        for (std::size_t i = 0; i < from.keys.size(); ++i)
        {
            const Key<V>& key = from.keys[i];
            Write(Split(key.value));
            if (form != Form::Curve)
                continue;
            Parts<V> arriving = Split(key.arriving), leaving = Split(key.leaving);
            if (from.kind == KeyKind::Tcb)
                SlopesOfTcb(from.keys, i, arriving, leaving);
            Write(arriving);
            Write(leaving);
        }
    }

    void WriteTurns(const Channel<Turn>& from, Form form)
    {
        // Signs first, so that the way between two keys is the short one.
        std::vector<Quat> turns(from.keys.size());
        for (std::size_t i = 0; i < turns.size(); ++i)
        {
            const Turn& v = from.keys[i].value;
            Quat q{v.w, v.x, v.y, v.z};
            // The present program mixes the keys at the length they have. Far from 1 that is a damaged file, and could
            // not be calculated with.
            const double length = std::sqrt(Dot(q, q));
            if (form == Form::Curve || !(length > 0.5 && length < 2))
                q = Normalized(q);
            turns[i] = i > 0 && Dot(turns[i - 1], q) < 0 ? -q : q;
        }
        for (std::size_t i = 0; i < turns.size(); ++i)
        {
            const Quat& q = turns[i];
            Write(q);
            if (form != Form::Curve)
                continue;
            const HalfAngle before = i > 0 ? Log(Back(turns[i - 1]) * q) : HalfAngle{};
            const HalfAngle after = i + 1 < turns.size() ? Log(Back(q) * turns[i + 1]) : HalfAngle{};
            if (from.kind == KeyKind::Slopes)
            {
                const Quat helper = Beside(q, before, 0.25, after, -0.25);
                Write(helper);
                Write(helper);
                continue;
            }
            const Key<Turn>& key = from.keys[i];
            const Lengths lengths = SharesAround(from.keys, i);
            const double t = key.tension, c = key.continuity, b = key.bias;
            const double arrive = lengths.after * (1 - t), leave = lengths.before * (1 - t);
            Write(Beside(q, before, 0.5 * (1 - arrive * (1 - c) * (1 + b)), after, -0.5 * arrive * (1 + c) * (1 - b)));
            Write(Beside(q, before, 0.5 * leave * (1 + c) * (1 + b), after, 0.5 * (leave * (1 - c) * (1 - b) - 1)));
        }
    }

    // For the curve of a path: which share of its whole length has been covered after each small step.
    bool AddLengths()
    {
        const ChannelPlace curve = m_to.m_channels[m_to.m_tracks.back().firstChannel];
        ChannelPlace to;
        to.first = static_cast<std::uint32_t>(m_to.m_numbers.size());
        if (curve.count > 1)
        {
            std::vector<double> covered{0.0};
            covered.reserve((curve.count - 1) * PATH_STEPS + 1);
            const Memory memory{m_to.m_numbers.data(), nullptr};
            for (std::size_t piece = 0; piece + 1 < curve.count; ++piece)
                for (std::size_t step = 0; step < PATH_STEPS; ++step)
                {
                    const auto speed = [&](double part)
                    {
                        std::array<double, 3> slope{};
                        PieceAt(curve, memory, piece, (static_cast<double>(step) + part) / PATH_STEPS, slope);
                        return Length(slope);
                    };
                    covered.push_back(covered.back() + (speed(0) + 4 * speed(0.5) + speed(1)) / 6);
                }
            const double all = covered.back();
            to.form = Form::Straight;
            to.count = static_cast<std::uint32_t>(covered.size());
            for (const double length : covered)
                m_to.m_numbers.push_back(all > 0 ? ToFloat(length / all) : 0.0f);
        }
        m_to.m_channels.push_back(to);
        return true;
    }

    Animation& m_to;
    std::string m_error;
};

std::optional<Animation> Animation::Make(const AnimationData& data, std::string& error) noexcept
{
    error.clear();
    try
    {
        Animation made;
        made.m_tracks.reserve(data.tracks.size());
        Builder builder(made);
        if (!builder.AddFrame(data))
        {
            error = builder.Error();
            return std::nullopt;
        }
        for (std::size_t i = 0; i < data.tracks.size(); ++i)
        {
            const bool good = std::visit(
                [&](const auto& track)
                {
                    using T = std::decay_t<decltype(track)>;
                    if constexpr (std::is_same_v<T, Channel<float>>)
                        return builder.Add(track, Sort::Number);
                    else if constexpr (std::is_same_v<T, Channel<Vec3>>)
                        return builder.Add(track, Sort::Point);
                    else
                        return builder.Add(track);
                },
                data.tracks[i].values);
            if (!good)
            {
                error = "track " + std::to_string(i) + ": " + builder.Error();
                return std::nullopt;
            }
        }
        builder.AddTargets(data);
        made.m_channels.shrink_to_fit();
        made.m_numbers.shrink_to_fit();
        made.m_packed.shrink_to_fit();
        return made;
    }
    catch (const std::exception&)
    {
        error.clear();
        error.append("no memory"); // Short enough to need none itself.
        return std::nullopt;
    }
}
} // namespace septim::animation
