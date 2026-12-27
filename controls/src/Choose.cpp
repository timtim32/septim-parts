#include "septim/controls/Choose.h"

namespace septim::controls
{
namespace
{
bool IsQuick(std::size_t action) { return action >= QUICK_MENU && action <= QUICK_8; }
} // namespace

bool MayChoose(Action action, Device device) noexcept
{
    if (action >= ACTIONS_OF_FILE || device >= DEVICES || IsQuick(action))
        return false;
    return action > RIGHT || device == KEYS || device == MOUSE; // A stick walks.
}

bool IsRefused(const Layout& layout, Device device, std::uint8_t number, const Settings& settings) noexcept
{
    switch (device)
    {
    case KEYS:
        if (number == 0 || number == KEY_ESCAPE || number == KEY_PRINT_SCREEN || number == ConsoleKey(settings) ||
            (number >= KEY_1 && number <= KEY_8) || (number >= KEY_F1 && number <= KEY_F4))
            return true;
        break;
    case MOUSE:
        if (number > WHEEL_DOWN)
            return true;
        break;
    case PAD:
        if (number == PAD_START || (number > PAD_RT && number < CROSS_UP) || number >= CROSS_UP + 8)
            return true;
        break;
    case PLAIN_PAD:
        if (number == PLAIN_START || number >= CROSS_UP + 8)
            return true;
        break;
    default:
        return true;
    }
    // One of a quick key: it would go to an action for which the player can choose nothing.
    for (std::size_t i = 0; i < layout.size(); ++i)
        if (IsQuick(i) && layout[i].of[device] == number)
            return true;
    return false;
}

bool Choose(Layout& layout, Action action, Device device, std::uint8_t number, const Settings& settings) noexcept
{
    if (!MayChoose(action, device) || IsRefused(layout, device, number, settings))
        return false;
    std::uint8_t& mine = layout[action].of[device];
    if (mine == number)
        return true;
    // A file can give one button to several actions. Only the first of them gets the old one.
    std::uint8_t old = mine;
    for (Buttons& other : layout)
        if (other.of[device] == number)
        {
            other.of[device] = old;
            old = NONE;
        }
    mine = number;
    return true;
}

Chosen Wait(Controls& controls, Layout& layout, Action action, Device device, const Settings& settings) noexcept
{
    if (!MayChoose(action, device) || controls.Ask(KEYS, KEY_ESCAPE).pressed)
    {
        controls.Take(KEYS, KEY_ESCAPE);
        if (MayChoose(action, device) && device != KEYS)
            layout[action].of[device] = NONE;
        return Chosen::GivenUp;
    }
    Chosen chosen = Chosen::StillWaits;
    for (int i = 0; i < NONE; ++i)
    {
        const auto number = static_cast<std::uint8_t>(i);
        if (!controls.Ask(device, number).pressed)
            continue;
        controls.Take(device, number);
        if (Choose(layout, action, device, number, settings))
            return Chosen::Done;
        chosen = Chosen::Refused;
    }
    return chosen;
}
} // namespace septim::controls
