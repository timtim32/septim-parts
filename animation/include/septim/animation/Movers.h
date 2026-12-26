// What moves by itself: a flame, a waterfall, a beam of light, blood that sprays. Values that change with the clock,
// without a named animation. One such value is a mover. A Movers holds all of one thing, and what they play is shared.
// It belongs to one thread at a time.
//
// Each picture: call Step for every thing, and put the values that it tells where they belong. A mover that has done
// its work costs nothing.
#ifndef SEPTIM_ANIMATION_MOVERS_H
#define SEPTIM_ANIMATION_MOVERS_H

#include "septim/animation/Animation.h"
#include "septim/animation/Clock.h"
#include "septim/animation/Row.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace septim::animation
{
// One mover as the file has it.
struct Mover
{
    std::shared_ptr<const Animation> values; // One track of this says the value at each moment.
    std::uint32_t track = 0;
    Controller controller;
    bool sinceStart = false; // Off until it is started, and its own time counts from there. Otherwise by the clock.
};

// All movers of one model. Made once, and shared by all things with that model.
class MoverList
{
public:
    // Gives nothing without memory, or when a mover has no values, no such track, or numbers that are not finite.
    static std::shared_ptr<const MoverList> Make(std::vector<Mover> movers) noexcept;

    std::size_t Count() const noexcept { return m_movers.size(); }
    const Mover& At(std::size_t mover) const noexcept { return m_movers[mover]; }
    // How long an effect lasts: the longest from begin to end. Nothing without movers.
    std::optional<double> Longest() const noexcept;

private:
    friend class Movers;
    std::vector<Mover> m_movers;
    std::vector<bool> m_changes; // Whether the value is ever another one.
};

struct MoverValue
{
    enum class Sort : std::uint8_t
    {
        Nothing,
        Number,
        Point, // Also a colour.
        YesNo,
        Bone,
    };
    Sort sort = Sort::Nothing;
    bool yes = false;
    float number = 0;
    Vec3 point;
    Pose bone; // Only what it says of place, turn and size.
};

class Movers
{
public:
    // Those by the clock are on. False from IsGood without memory; then it does nothing.
    explicit Movers(std::shared_ptr<const MoverList> list) noexcept;
    bool IsGood() const noexcept { return m_list != nullptr; }
    std::size_t Count() const noexcept { return m_states.size(); }

    // One that counts from its start is at its begin at the next step, or it counts from `at` on the clock. One by the
    // clock goes on where the clock says. A number that is not there or not finite does nothing.
    void Start(std::size_t mover, std::optional<double> at = std::nullopt) noexcept;
    // The value stays as it is.
    void Stop(std::size_t mover) noexcept;
    void StartAll(std::optional<double> at = std::nullopt) noexcept;
    void StopAll() noexcept;
    // On again without a start: it has run on in between. One that waits for its first start stays off.
    void GoOn(std::size_t mover) noexcept;
    bool IsOn(std::size_t mover) const noexcept;

    // Instead of the phase of its file. The caller draws one number for each flame.
    void SetPhase(std::size_t mover, double phase) noexcept;

    // Once for each picture, with the clock in seconds. Gives the numbers of the movers that have another value than at
    // the step before, in order; ValueOf has the values. Good until the next step.
    Row<std::uint32_t> Step(double clock) noexcept
    {
        // The clock only goes back without ShiftClock after a mistake, but then a mover may have to go back as well.
        if (m_awake.empty() && clock >= m_clock)
        {
            m_clock = clock;
            return {};
        }
        return StepNow(clock);
    }
    // For when the game sets its clock back, with an amount below 0: all of them stay where they are. One that is made
    // later runs together with the older ones after the same call with the sum of all amounts.
    void ShiftClock(double by) noexcept;

    // As the last step told it. Nothing before that.
    const MoverValue& ValueOf(std::size_t mover) const noexcept { return m_states[mover].value; }
    // Its own time at the last step, or at the last one before it was stopped. For the particles, which ask for the
    // time itself. Nothing before its first step.
    std::optional<double> TimeOf(std::size_t mover) const noexcept;

private:
    struct State
    {
        double phase = 0;
        double since = 0; // When it was started, on the clock without the amounts it was set back by.
        double time = 0;
        MoverValue value;
        bool on = false;
        bool starts = false;  // The next step is its moment 0.
        bool started = false; // Since it has a moment to count from.
        bool told = false;    // `time` and `value` are there.
    };

    Row<std::uint32_t> StepNow(double clock) noexcept;
    void Wake(std::size_t mover) noexcept;
    // How far the clock is for a mover, and which own time belongs to that.
    double CountOf(std::size_t mover) const noexcept;
    Controller ControllerOf(std::size_t mover) const noexcept;

    std::shared_ptr<const MoverList> m_list;
    std::vector<State> m_states;
    std::vector<std::uint32_t> m_awake; // Those that may have another value at the next step, in order.
    std::vector<std::uint32_t> m_told;
    double m_clock;     // Of the last step.
    double m_ahead = 0; // By how much the clock was set back since this was made.
};

// What a value means, so that everybody gets the same.

// Which picture of a row is shown. A number below 0, and one past the end, gives the last one.
std::uint32_t PictureOf(float value, std::uint32_t pictures) noexcept;

// Each of the three between 0 and 1.
Vec3 ColourOf(const Vec3& value) noexcept;

// Where a picture lies on a surface: five separate numbers, of which a mover changes one.
struct PicturePlace
{
    enum Part : std::uint8_t
    {
        ShiftToSide,
        ShiftUp,
        Turned, // In radians.
        SizeToSide,
        SizeUp,
    };
    std::array<float, 5> parts{0, 0, 0, 1, 1};

    void Set(Part part, float value) noexcept { parts[part] = value; }
};
} // namespace septim::animation

#endif
