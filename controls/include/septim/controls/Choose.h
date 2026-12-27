// Choosing another button for an action, in the menu of the controls.
#ifndef SEPTIM_CONTROLS_CHOOSE_H
#define SEPTIM_CONTROLS_CHOOSE_H

#include "septim/controls/Controls.h"

#include <cstdint>

namespace septim::controls
{
// Can the player choose a button of this device for it?
bool MayChoose(Action action, Device device) noexcept;
// Is this button refused for every action?
bool IsRefused(const Layout& layout, Device device, std::uint8_t number, const Settings& settings) noexcept;

// Gives the button to the action. Another action that had it gets the one that this action had. False when it is
// refused, and nothing changes.
bool Choose(Layout& layout, Action action, Device device, std::uint8_t number, const Settings& settings) noexcept;

// He was asked for a button. Once per picture, after Controls::Read, until it is no longer StillWaits or Refused.
enum class Chosen : std::uint8_t
{
    StillWaits,
    Refused, // A sound says so, and it goes on waiting.
    Done,
    GivenUp // Escape: a key stays as it was; of a mouse or a pad the action now has no button.
};
// The button is taken (Controls::Take), so the press that chooses it does nothing else.
Chosen Wait(Controls& controls, Layout& layout, Action action, Device device, const Settings& settings) noexcept;
} // namespace septim::controls

#endif
