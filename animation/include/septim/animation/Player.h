// Plays several animations at once on one character, door or creature. A Player belongs to one thread at a time; the
// animations are shared, so many Players can work at once.
//
// Each picture: change what plays, call Step once, take the root's way, and ask for the pose only when someone sees it.
#ifndef SEPTIM_ANIMATION_PLAYER_H
#define SEPTIM_ANIMATION_PLAYER_H

#include "septim/animation/Animation.h"
#include "septim/animation/Binding.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace septim::animation
{
namespace detail
{
// What is left of a change begins with a difference and a speed, and is gone after `length` seconds. Both are a place,
// a turn as its axis times its angle, and a size.
struct Remainder
{
    std::array<float, 7> apart{}, speed{}; // The speed is for the whole length.
    float length = 0;                      // 0 when nothing is left.
    float passed = 0;
};
} // namespace detail

enum class State : std::uint8_t
{
    Off,
    On,
    FadingIn,
    FadingOut,
    ChangingTo, // Its weight itself grows, while that of the one before shrinks.
    ChangingFrom,
};

using Id = std::uint32_t;
inline constexpr Id NOBODY = 0xffffffff;

struct StartSettings
{
    float weight = 1;
    std::uint8_t priority = 0; // For the tracks whose own priority is 255.
    double length = 0;         // Of the change, in seconds. 0 is at once.
    bool afresh = true;        // From its begin. Otherwise it goes on where it was when it was stopped.
};

// Everything there is to know about one animation of a Player, to read and to set: a save can keep it as it is.
struct Playing
{
    State state = State::Off;
    float weight = 1;
    std::uint8_t priority = 0;

    // Its own time is (clock + offset) * speed. Whoever adds a share of each step to the offset makes it go faster.
    // Taking whole rounds of a loop off it changes nothing: that is no way back.
    double offset = 0;
    // The own time at the last step, between begin and end. Not there before the first step.
    std::optional<double> time;
    bool afresh = false; // Its own time is set to its begin at the next step.
    // Its own time follows from the offset at the next step, also when it is the first one. Goes before `afresh`.
    bool fromOffset = false;

    // The change that goes on, for every state but On and Off.
    double length = 0, passed = 0; // In seconds.
    bool counting = false;         // It counts from the first step after the start or stop.
    float from = 0;                // How far it was in, from 0 to 1, when the change began.

    // A change from a frozen pose: it stands still here until the change is over. Stopped before that, it fades out
    // standing still.
    std::optional<double> standsAt;

    // A matched change: this one follows the foot marks of another, so many marks ahead of it.
    Id follows = NOBODY;
    double marksAhead = 0;
};

// How far the root went: a way, and a turn that the way after it goes along with.
struct RootMotion
{
    double x = 0, y = 0, z = 0;
    Turn turn;
};

struct Value
{
    enum class Sort : std::uint8_t
    {
        Nothing, // No animation says anything: leave it as it is.
        Number,
        Point,
        YesNo,
    };
    Sort sort = Sort::Nothing;
    float number = 0;
    Vec3 point;
    bool yes = false;
};

class Player
{
public:
    static constexpr std::size_t MOST = 32; // Animations in one Player. The game needs about 6.

    // An animation that was added does nothing until it is started. Gives NOBODY when there is no room or no binding.
    Id Add(std::shared_ptr<const Binding> binding) noexcept;
    void Remove(Id id) noexcept;
    // The same animation on other bones, for a character that puts something on. It plays on. False also without
    // memory.
    bool Rebind(Id id, std::shared_ptr<const Binding> binding) noexcept;

    // Each gives false, and does nothing, for an animation that is not there or a number that makes no sense. What was
    // started counts from the next step on. What was already half in or out goes on from there without a jump.
    bool Start(Id id, const StartSettings& settings = {}) noexcept;
    bool Stop(Id id, double length = 0) noexcept;
    // The one fades out while the other fades in.
    bool CrossFade(Id from, Id to, const StartSettings& settings) noexcept;
    // For walking and running: `to` begins at the same point between two steps where `from` is, and `from` follows it
    // until the change is over, so that the feet come down together. False when their marks do not match.
    bool MatchedChange(Id from, Id to, const StartSettings& settings) noexcept;
    bool CanMatch(Id from, Id to) const noexcept;
    // `now` is the pose of each bone as it is. It changes to the animation, which stands still at `standsAt`, or at its
    // begin, until the change is over. False also without memory.
    bool ChangeFromPose(Id to, const Pose* now, std::size_t bones, const StartSettings& settings,
                        std::optional<double> standsAt = std::nullopt) noexcept;

    // Once for each picture, with the game's clock in seconds.
    void Step(double clock) noexcept;
    // For when the game sets its clock back, with an amount below 0, or forward. Everything plays on as if nothing had
    // happened, also what is in the middle of a change. All offsets change by the same amount.
    void ShiftClock(double by) noexcept;

    // How far the root went since the last call of TakeRoot. The way of each step is the average of the animations that
    // count for the root.
    const RootMotion& Root() const noexcept { return m_root; }
    RootMotion TakeRoot() noexcept;

    // The pose at the last step. What is not said stays as it was on the bone. The root never has a place or turn here.
    // With softer changes this is where the animations want the bones, as if every change were over: work out with this
    // whether a blow hits.
    void Poses(Pose* bones, std::size_t count) const noexcept;
    // The same for a body that two Players move, each with a clock of its own, such as a rider and the horse. For each
    // bone the animations of both are put together, and then each gets its share. `inOther` gives for each bone of
    // this one its number in the other, or -1; nullptr when the numbers are the same.
    void PosesWith(const Player& other, const std::int32_t* inOther, Pose* bones, std::size_t count) const noexcept;

    // Softer changes between movements, off unless asked for. The new movement is in charge at once, and what is left
    // of the difference runs out on top of it. The factor says how much longer that takes than the change itself: 1 to
    // 3, or 0 for off. It may be set at any moment. False, and nothing changes, for any other number.
    static constexpr double SOFTER = 1.5;
    bool SetSoftChanges(double factor) noexcept;
    double SoftChanges() const noexcept { return m_soft; }
    // The pose to show, with what is left of the changes. Ask after each step in which someone sees it; twice after one
    // step gives the same. When nobody asked for over 0.1 seconds, the bones are at once where they should be. The same
    // as Poses when softer changes are off, and without memory.
    void ShownPoses(Pose* bones, std::size_t count) noexcept;

    // The other values. Ask once after each step: a track that misses nothing tells what came and went since the last
    // question.
    void Values(Value* values, std::size_t count) noexcept;
    // How much an animation counts for a bone, from 0 to 1. Not other with softer changes.
    double ShareOf(Id id, std::size_t bone) const noexcept;

    // The numbers of the text keys that were passed in the last step, in the order they were passed. `keys` has room
    // for `most`. Gives how many there were.
    std::size_t Passed(Id id, std::uint32_t* keys, std::size_t most) const noexcept;

    std::optional<Playing> Get(Id id) const noexcept;
    bool Set(Id id, const Playing& playing) noexcept;
    // Between Start and the first step this says where it begins: at (clock + offset) * speed. After MatchedChange and
    // ChangeFromPose it does not; there the marks or `standsAt` say it.
    bool SetOffset(Id id, double offset) noexcept;

private:
    struct Slot
    {
        std::shared_ptr<const Binding> binding;
        Playing playing;

        // The own time as it runs on over the rounds of a loop, now and at the step before.
        double time = 0, timeBefore = 0;
        bool waits = false;          // Started, but without a step since: it does not count yet.
        bool runs = false;           // The last step was a step of it, so there is a way from there to the next.
        bool moved = false;          // There is a way from timeBefore to time.
        bool began = false;          // The last step was the first after a fresh start.
        bool leaves = false;         // The last step was the one in which it went off.
        double beyond = 0;           // How long before that step's end that was.
        bool wasSet = false;         // The next step finds out in which round `time` was.
        double roundsOff = 0;        // So many whole rounds were taken off its own time since the step before.
        double weight = 0, ease = 0; // At the last step.
        double weightBefore = 0, easeBefore = 0; // At the step before.
        double pace = 1; // How far its own time goes in a second. Only kept up with softer changes.
        std::vector<Pose> frozen;
        std::vector<std::pair<std::uint32_t, YesNoMemory>> memories; // Of the tracks that miss nothing.
    };
    struct Part;
    struct Way;
    // What was last shown of a bone, and what is left of its change.
    struct Shown
    {
        Pose pose;
        std::uint32_t aims = 0; // The animations that counted, a bit for each.
        bool hasSpeed = false;  // A change comes, and this is how fast it went before that.
        std::array<float, 7> speed{};
        detail::Remainder remainder;
        Pose rest; // Where it comes to rest, when nothing says where it should be any more.
    };
    using Moments = std::array<double, MOST>;

    // Which animations count, and for how much: as the changes go now; for the way of the root; or as if every change
    // were over.
    enum class Asks : std::uint8_t
    {
        Now,
        Way,
        Aim,
    };

    Slot* Find(Id id) noexcept;
    const Slot* Find(Id id) const noexcept;
    static void Weigh(Slot& slot) noexcept;
    static void Advance(Slot& slot, double clock, double passed) noexcept;
    static void LookBack(Slot& slot, double passed) noexcept;
    void Follow(Slot& follower, double clock) noexcept;
    void MoveRoot() noexcept;
    static Way WayOf(const Slot& slot) noexcept;
    // The highest priority of those that count, and of those that wait for their first step.
    struct Heights
    {
        int counts = -1, waits = -1;
    };
    template <Asks ASKS, typename TrackOf>
    std::size_t Collect(Part* parts, TrackOf trackOf, std::size_t bone, Heights& heights) const noexcept;
    template <Asks ASKS, typename TrackOf>
    std::size_t Gather(Part* parts, TrackOf trackOf, std::size_t bone) const noexcept;
    // At the own times of the last step, or at `moments`.
    void Mix(Pose& to, const Part* parts, std::size_t count, std::size_t bone, detail::SplineWeights* weights,
             const Moments* moments = nullptr) const noexcept;
    template <typename PoseOf>
    static void MixAll(Pose& to, const Part* parts, std::size_t count, PoseOf poseOf) noexcept;

    void KeepPace(double passed) noexcept;
    void Around(bool ahead, Moments& early, Moments& late) const noexcept;
    double UntilHit(const Slot& slot) const noexcept;
    double StillFades(std::size_t bone, double since) const noexcept;
    bool IsFresh() const noexcept;
    void BeforeChange(Id id, double length) noexcept;
    void Renumber(const std::vector<std::int32_t>& before, const std::vector<std::int32_t>& now) noexcept;

    std::vector<Slot> m_slots;
    RootMotion m_root;
    double m_clock = 0;
    bool m_hasClock = false;

    double m_soft = 0;
    std::vector<Shown> m_shown, m_renumbered;
    std::optional<double> m_shownAt; // On the clock.
    // Since then: which animations were started, stopped or changed, a bit for each, over how long, and which of them
    // are to be at once where they should.
    std::uint32_t m_changed = 0, m_atOnce = 0;
    std::array<double, MOST> m_lengths{};
};

// The usual length of a change is 0.1 seconds. A text key `Blend: N` in one of the two asks for N pictures of 1/30 of a
// second instead, and the larger of the two counts.
double ChangeLength(const Animation& from, const Animation& to) noexcept;
} // namespace septim::animation

#endif
