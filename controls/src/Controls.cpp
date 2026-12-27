#include "septim/controls/Controls.h"

#include <cmath>

namespace septim::controls
{
namespace
{
constexpr std::uint8_t TRIGGER_FROM = 30; // Of 255.
constexpr std::size_t GAME = 3;           // In `by`: the game itself.

std::size_t Place(Device device) { return device == PLAIN_PAD ? PAD : device; }

void Add(Answer& all, const Answer& one)
{
    all.down |= one.down;
    all.pressed |= one.pressed;
    all.letGo |= one.letGo;
    all.dropped |= one.dropped;
    all.takenBack |= one.takenBack;
}
} // namespace

template <typename Bits> Answer Controls::AnswerOf(const State<Bits>& state, std::size_t i) const noexcept
{
    const bool now = state.now[i], last = state.last[i], again = now && last && state.hit[i];
    const bool dropped = last && !now && state.drop[i];
    return {now, now && (!last || again), last && (!now || again) && !dropped, dropped, dropped && !away};
}

void Turned(Devices& devices, Device device, std::uint8_t number, bool down) noexcept
{
    if (device >= DEVICES)
        return;
    const std::size_t place = Place(device);
    if (down && !devices.down[place][number])
        devices.hit[place].set(number);
    devices.down[place].set(number, down);
}

void Controls::Read(const Devices& devices, const Layout& of, const Settings& settings) noexcept
{
    for (std::size_t i = 0; i < of.size(); ++i)
        layout[i] = of[i];
    layout[PAUSE].of = {KEY_ESCAPE, NONE, PAD_START, PLAIN_START};
    layout[CONSOLE].of = {ConsoleKey(settings), NONE, NONE, NONE};
    layout[PICTURE].of = {KEY_PRINT_SCREEN, NONE, NONE, NONE};

    // Of another pad the old buttons are up.
    const Device usedPad =
        settings.usePad != 0 && (devices.pad == PAD || devices.pad == PLAIN_PAD) ? devices.pad : DEVICES;
    const bool samePad = usedPad == pad;
    pad = usedPad;
    away = !devices.inFront;

    for (std::size_t d = 0; d < raw.size(); ++d)
    {
        Set down, hit;
        if (devices.inFront && (d != PAD || pad != DEVICES))
        {
            down = devices.down[d];
            hit = devices.hit[d];
        }
        if (d == MOUSE)
            for (const std::uint8_t one : {WHEEL_UP, WHEEL_DOWN})
                down.reset(one), hit.reset(one);
        if (d == PAD && pad != DEVICES && devices.inFront)
        {
            for (std::size_t i = CROSS_UP; i < CROSS_UP + 8u; ++i)
                down.set(i, devices.cross == static_cast<int>(i - CROSS_UP)), hit.reset(i);
            if (pad == PAD)
                for (std::size_t i = 0; i < 2; ++i)
                    down.set(PAD_LT + i, devices.triggers[i] >= TRIGGER_FROM), hit.reset(PAD_LT + i);
        }
        down.reset(NONE), hit.reset(NONE);
        // What is taken is so until it is let go.
        taken[d] &= down & ~hit;
        if (d == PAD && !samePad)
            taken[d].reset();
        if (d == PAD)
            joined &= samePad ? down & ~hit : Set();
        raw[d] = down | hit;
        rawHit[d] = hit;
        buttons[d].last = d == PAD && !samePad ? Set() : buttons[d].now;
    }
    wheel = 0;
    if (devices.inFront && devices.wheel > 0)
        wheel = 1u << WHEEL_UP;
    else if (devices.inFront && devices.wheel < 0)
        wheel = 1u << WHEEL_DOWN;

    for (auto& one : by)
        one.last = one.now;
    by[GAME].now.reset();
    Sum();
}

void Controls::Sum() noexcept
{
    bool both = false, bothAgain = false;
    for (std::size_t d = 0; d < raw.size(); ++d)
    {
        Set silent = taken[d];
        buttons[d].drop.reset();
        if (d == PAD && pad != DEVICES)
        {
            // Both sticks: only the console. Their own actions are off, also when one of them is let go first.
            const std::size_t left = pad == PAD ? int(PAD_LEFT_STICK) : int(PLAIN_LEFT_STICK);
            const std::size_t right = pad == PAD ? int(PAD_RIGHT_STICK) : int(PLAIN_RIGHT_STICK);
            const Set on = raw[d] & ~taken[d];
            both = on[left] && on[right];
            bothAgain = both && (rawHit[d][left] || rawHit[d][right]);
            if (both)
                joined.set(left), joined.set(right);
            silent |= joined;
            buttons[d].drop = joined & ~taken[d];
        }
        buttons[d].now = raw[d] & ~silent;
        buttons[d].hit = rawHit[d] & ~silent;
        by[d].now.reset();
        by[d].hit.reset();
        by[d].drop.reset();
        if (away)
        {
            buttons[d].drop.set();
            by[d].drop.set();
        }
        if (d == PAD && pad == DEVICES)
            continue;
        for (std::size_t i = 0; i < layout.size(); ++i)
        {
            const std::uint8_t button = layout[i].of[d == PAD ? pad : static_cast<Device>(d)];
            by[d].now.set(i, button != NONE && buttons[d].now[button]);
            by[d].hit.set(i, button != NONE && buttons[d].hit[button]);
            by[d].drop.set(i, away || (button != NONE && buttons[d].drop[button]));
        }
    }
    byWheel.reset();
    for (std::size_t i = 0; i < layout.size(); ++i)
    {
        const std::uint8_t button = layout[i].of[MOUSE];
        byWheel.set(i, button < 16 && (wheel >> button & 1) != 0);
    }
    by[PAD].now.set(CONSOLE, both);
    by[PAD].hit.set(CONSOLE, bothAgain);
    if (away)
        by[GAME].drop.set();
    else
        by[GAME].drop.reset();
}

Answer Controls::AskPlayer(Action action) const noexcept
{
    Answer all;
    if (action >= ACTIONS)
        return all;
    for (std::size_t d = 0; d < GAME; ++d)
        Add(all, AnswerOf(by[d], action));
    if (byWheel[action])
        all.down = all.pressed = true;
    return all;
}
Answer Controls::Ask(Action action) const noexcept
{
    Answer all = AskPlayer(action);
    if (action < ACTIONS)
        Add(all, AnswerOf(by[GAME], action));
    return all;
}
Answer Controls::Ask(Device device, std::uint8_t number) const noexcept
{
    if (device >= DEVICES || number == NONE || ((device == PAD || device == PLAIN_PAD) && device != pad))
        return {};
    if (device == MOUSE && (number == WHEEL_UP || number == WHEEL_DOWN))
    {
        const bool on = (wheel >> number & 1) != 0;
        return {on, on, false};
    }
    return AnswerOf(buttons[Place(device)], number);
}
bool Controls::AnyPressed(Device device) const noexcept
{
    if (device >= DEVICES || ((device == PAD || device == PLAIN_PAD) && device != pad))
        return false;
    const State<Set>& state = buttons[Place(device)];
    if (device == MOUSE && wheel != 0)
        return true;
    // Both sticks at once are only the console.
    return (state.now & (~state.last | state.hit)).any() || (device == pad && AnswerOf(by[PAD], CONSOLE).pressed);
}
bool Controls::Down(const Buttons& one) const noexcept
{
    for (std::size_t d = 0; d < DEVICES; ++d)
        if (Ask(static_cast<Device>(d), one.of[d]).down)
            return true;
    return false;
}

void Controls::Press(Action action) noexcept
{
    if (action < ACTIONS)
        by[GAME].now.set(action);
}

void Controls::Take(Device device, std::uint8_t number) noexcept
{
    if (device >= DEVICES || number == NONE)
        return;
    if (device == MOUSE && (number == WHEEL_UP || number == WHEEL_DOWN))
        wheel = static_cast<std::uint16_t>(wheel & ~(1u << number));
    else
        taken[Place(device)].set(number);
    Sum();
}
} // namespace septim::controls
