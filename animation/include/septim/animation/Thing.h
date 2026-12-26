// The named animations of a thing: a door, a lever, a chest, a spell effect. One plays at a time, it is started by its
// name, and one that plays once ends by itself. A Thing belongs to one thread at a time; what it plays is shared.
//
// Each picture: call Step for every thing, and look at Passed and Ended when it gives true. Ask for the pose only of
// what someone sees. A thing of which nothing plays costs nothing.
#ifndef SEPTIM_ANIMATION_THING_H
#define SEPTIM_ANIMATION_THING_H

#include "septim/animation/Animation.h"
#include "septim/animation/Binding.h"
#include "septim/animation/Player.h"
#include "septim/animation/Row.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace septim::animation
{
// All animations of one model on its bones. Made once, and shared by all things with that model.
class NamedAnimations
{
public:
    // Gives nothing without memory, or when one of them is missing.
    static std::shared_ptr<const NamedAnimations> Make(const std::vector<std::shared_ptr<const Animation>>& animations,
                                                       const Layout& layout) noexcept;

    std::size_t Count() const noexcept { return m_bindings.size(); }
    const Animation& At(std::size_t number) const noexcept { return *m_bindings[number]->animation; }
    // Without regard to capitals. Of two with one name the first counts.
    std::optional<std::uint32_t> Find(std::string_view name) const noexcept;

private:
    friend class Thing;
    std::vector<std::shared_ptr<const Binding>> m_bindings;
    std::size_t m_bones = 0, m_values = 0;
};

struct PlaySettings
{
    // Over how many seconds it changes from the pose that the thing has now. It stands at its begin until then. 0 is at
    // once.
    double length = 0;
    // The pose that the thing has now, for such a change. Without it, or for what it does not say, it is the pose where
    // the animations of this thing left it.
    const Pose* now = nullptr;
    std::size_t bones = 0;
    // This one goes on if it plays, next to the new one: `Idle` when a script plays something. All others stop.
    std::string_view stays;
};

// What a save holds of a thing.
struct SavedThing
{
    struct One
    {
        std::string name;
        // Here the offset counts from the clock of the save: it is the own time as it runs on over the rounds of a
        // loop, divided by the speed.
        Playing playing;
    };
    std::string last; // The last one to finish, or nothing.
    std::vector<One> playing;
};

class Thing
{
public:
    explicit Thing(std::shared_ptr<const NamedAnimations> animations) noexcept;
    ~Thing();
    Thing(Thing&& other) noexcept;
    Thing& operator=(Thing&& other) noexcept;

    // Each gives false, and changes nothing, for a name that the model does not have and for a number that makes no
    // sense; also without memory.

    // Everything else stops where it is, and this one starts from its begin, also when it was playing. What only the
    // others moved stays where it is. At the next step it is at its begin.
    bool Play(std::string_view name, const PlaySettings& settings = {}) noexcept;
    // From where it was when it was stopped. One that plays goes on.
    bool GoOn(std::string_view name, std::string_view stays = {}) noexcept;
    // The pose is there at once, and nothing plays any more. No text key is told. At its end it is the last to finish.
    bool StandAtBegin(std::string_view name) noexcept { return Stand(name, false); }
    bool StandAtEnd(std::string_view name) noexcept { return Stand(name, true); }
    // The pose stays.
    void Stop() noexcept;

    // Once for each picture, with the clock of this thing in seconds. Gives false when nothing has changed since the
    // step before and there is nothing to tell.
    bool Step(double clock) noexcept { return m_isActive && StepNow(clock); }
    // For when the game sets its clock back, with an amount below 0.
    void ShiftClock(double by) noexcept;

    struct PassedKey
    {
        std::uint32_t animation = 0; // Its number in NamedAnimations.
        std::uint32_t key = 0;       // The number of the text key.
    };
    // What the last step passed, and which animations ended in it by themselves, by their numbers. Good until the next
    // step.
    Row<PassedKey> Passed() const noexcept;
    Row<std::uint32_t> Ended() const noexcept;

    bool IsPlaying() const noexcept;
    bool IsPlaying(std::string_view name) const noexcept;
    // Everything about one of them, also about one that was stopped. Nothing when it has never been used.
    std::optional<Playing> Get(std::string_view name) const noexcept;

    // The last one that finished, or that the thing was put at the end of.
    std::optional<std::uint32_t> Last() const noexcept;
    bool SetLast(std::string_view name) noexcept;

    // The pose now. It says all that the animations have said about a bone since the thing was made, also when nothing
    // plays any more. What is not said stays as it was on the bone.
    void Poses(Pose* bones, std::size_t count) const noexcept;
    // The other values in the same way. As with a Player a track that misses nothing tells what came and went.
    void Values(Value* values, std::size_t count) noexcept;

    // For a save, and for loading it. After Load, step once to the same clock: the pose is that of the save again, and
    // no text key is told. A name that the model does not have is left out.
    bool Save(SavedThing& to, double clock) const noexcept;
    // The thing is as if it were new, and then at the end of the last to finish, with on top of that what played. `now`
    // is the pose that the model has by itself, for a change that was not over.
    bool Load(const SavedThing& saved, double clock, const Pose* now = nullptr, std::size_t bones = 0) noexcept;

    // Particles need a past: the moments to step at after a Load, so that what an animation switched on and off before
    // the save is there. Step to each and ask Values; the text keys do not count then. After that Load once more, and
    // step to the clock. Gives how many there are, at most MOST_PAST; `moments` has room for `most`.
    static constexpr std::size_t MOST_PAST = 20;
    std::size_t Past(double clock, double* moments, std::size_t most) const noexcept;

private:
    struct Working; // Only there once something was used, so that thousands at rest take no room.

    bool StepNow(double clock) noexcept;
    bool Stand(std::string_view name, bool atEnd) noexcept;
    bool Prepare() noexcept;
    Id Ready(std::uint32_t number) noexcept;
    void Keep() noexcept;
    void StopOthers(std::uint32_t one, std::uint32_t other) noexcept;
    std::uint32_t NumberOf(std::string_view name) const noexcept;

    std::shared_ptr<const NamedAnimations> m_animations;
    std::unique_ptr<Working> m_working;
    std::uint32_t m_last = NOBODY;
    bool m_isActive = false; // Something plays, or the last step has something to tell.
};
} // namespace septim::animation

#endif
