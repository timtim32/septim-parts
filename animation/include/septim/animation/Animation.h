// An animation as it is used: made once from AnimationData, never changed, and shared by everyone who plays it. All
// questions may be asked from several threads at once.
#ifndef SEPTIM_ANIMATION_ANIMATION_H
#define SEPTIM_ANIMATION_ANIMATION_H

#include "septim/animation/AnimationData.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace septim::animation
{
// What a track says about a bone. What it does not say stays as it was on the bone.
struct Pose
{
    Vec3 place;
    Turn turn; // Always of length 1.
    float size = 1;
    bool hasPlace = false, hasTurn = false, hasSize = false;
};

// What YesNoSeen remembers between two questions. Start with a fresh one.
struct YesNoMemory
{
    double time = 0;
    bool answer = false;
    bool asked = false;
};

namespace detail
{
struct SplineWeights;

enum class Form : std::uint8_t
{
    Nothing,
    Fixed,
    Step,
    Straight,
    Curve, // A cubic between keys; for turns a bent path.
    Spline,
    PackedSpline,
};

// Where the numbers of a channel are. For keys: first all moments, then all values.
struct ChannelPlace
{
    Form form = Form::Nothing;
    std::uint32_t count = 0;        // Keys or points.
    std::uint32_t first = 0;        // In the numbers, or in the packed numbers.
    float begin = 0, end = 0;       // Only for splines.
    float offset = 0, halfRange = 0; // Only for packed ones.
};

enum class Sort : std::uint8_t
{
    Pose,       // Place, size, turn.
    PoseAngles, // Place, size, and the angles about x, y and z.
    Number,
    Point,
    YesNo,
    Path, // The curve, the share, and the table of lengths.
};

struct TrackPlace
{
    Sort sort = Sort::Number;
    std::uint8_t followAxis = 0;
    bool missesNothing = false;
    std::uint32_t firstChannel = 0;
};
} // namespace detail

class Animation
{
public:
    // Gives nothing and fills `error` for data that is damaged: an unknown kind, keys not in order of time, a number
    // that is not finite, or a spline of fewer than 4 points.
    static std::optional<Animation> Make(const AnimationData& data, std::string& error) noexcept;

    std::size_t TrackCount() const noexcept { return m_tracks.size(); }
    const Target& TargetOf(std::size_t track) const noexcept { return m_targets[track]; }
    std::uint8_t PriorityOf(std::size_t track) const noexcept { return m_priorities[track]; }
    bool MovesBone(std::size_t track) const noexcept; // Whether PoseAt answers for it.
    bool Changes(std::size_t track) const noexcept;   // False when it says the same at every moment, or nothing.

    const std::string& Name() const noexcept { return m_name; }
    double Begin() const noexcept { return m_begin; }
    double End() const noexcept { return m_end; }
    double Speed() const noexcept { return m_speed; }
    bool Loops() const noexcept { return m_loops; }

    // In order of time. A key of several lines is as many keys here, and each lies between begin and end.
    const std::vector<TextKey>& TextKeys() const noexcept { return m_textKeys; }
    // The first key with this text, without regard to capitals; `from` is where to start looking.
    std::optional<std::size_t> FindText(const char* text, std::size_t from = 0) const noexcept;
    // The keys that begin with `m:`, the moments a foot comes down.
    const std::vector<std::uint32_t>& Marks() const noexcept { return m_marks; }

    std::optional<std::size_t> RootTrack() const noexcept { return m_rootTrack; }
    // How far the root goes from begin to end. Divided by the length that is how fast someone walks.
    Vec3 RootWay() const noexcept;

    // The value of a track at a moment, in seconds. Before its first key a track holds the first value and after its
    // last the last one. Nothing comes back when the track says nothing, is of another sort, or does not exist.
    Pose PoseAt(std::size_t track, double time) const noexcept; // Also for a way along a curve.
    std::optional<float> NumberAt(std::size_t track, double time) const noexcept;
    std::optional<Vec3> PointAt(std::size_t track, double time) const noexcept;
    std::optional<bool> YesNoAt(std::size_t track, double time) const noexcept;

    // As YesNoAt, but misses nothing: when the other answer occurred since the last question and is gone again, it
    // comes back once, and the true one at the next question. A moment before the last one means that the animation
    // started again at its end. Set `wholeRound` when a step was longer than the animation.
    std::optional<bool> YesNoSeen(std::size_t track, YesNoMemory& memory, double time,
                                  bool wholeRound = false) const noexcept;

private:
    friend class Builder;
    friend class Player;

    // PoseAt for who asks many tracks at one moment, and keeps the weights in between.
    Pose PoseWith(std::size_t track, double time, detail::SplineWeights& weights) const noexcept;

    std::vector<detail::TrackPlace> m_tracks;
    std::vector<detail::ChannelPlace> m_channels;
    std::vector<float> m_numbers;
    std::vector<std::int16_t> m_packed;

    std::vector<Target> m_targets;
    std::vector<std::uint8_t> m_priorities;
    std::string m_name;
    double m_begin = 0, m_end = 0, m_speed = 1;
    bool m_loops = false;
    std::vector<TextKey> m_textKeys;
    std::vector<std::uint32_t> m_marks;
    std::optional<std::size_t> m_rootTrack;
};
} // namespace septim::animation

#endif
