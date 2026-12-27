// The actions, and which key, mouse button and pad button each of them has.
//
// Key numbers are the scan codes of a PC keyboard, with 0x80 added for keys with the extra mark. They stand in the
// files of players and in mods, so they stay: turn the numbers of the system into these where keys are read.
#ifndef SEPTIM_CONTROLS_ACTIONS_H
#define SEPTIM_CONTROLS_ACTIONS_H

#include <array>
#include <cstddef>
#include <cstdint>

namespace septim::controls
{
// In the order of the game; mods ask by these numbers.
enum Action : std::uint8_t
{
    FORWARD,
    BACK,
    LEFT, // A step to the side; on a horse: turn.
    RIGHT,
    USE, // Strike, draw the bow. In a menu: the click.
    ACTIVATE,
    BLOCK,
    CAST,
    READY, // The weapon out or away.
    SNEAK,
    RUN,
    ALWAYS_RUN,
    AUTO_MOVE,
    JUMP,
    VIEW,
    MENUS,
    WAIT,
    QUICK_MENU, // Nothing asks for it.
    QUICK_1,    // And seven more behind it.
    QUICK_8 = QUICK_1 + 7,
    QUICK_SAVE,
    QUICK_LOAD,
    GRAB,
    ACTIONS_OF_FILE, // So many stand in the ini. The three behind them are fixed.
    PAUSE = ACTIONS_OF_FILE,
    CONSOLE,
    PICTURE,
    ACTIONS
};

enum Device : std::uint8_t
{
    KEYS,
    MOUSE,
    PAD,       // One that the system knows as a game controller.
    PLAIN_PAD, // Any other.
    DEVICES
};

constexpr std::uint8_t NONE = 0xFF; // No button.

enum Key : std::uint8_t
{
    KEY_ESCAPE = 0x01,
    KEY_1 = 0x02,
    KEY_8 = 0x09,
    KEY_BACKSPACE = 0x0E,
    KEY_ENTER = 0x1C,
    KEY_LEFT_OF_1 = 0x29,
    KEY_LEFT_SHIFT = 0x2A,
    KEY_RIGHT_SHIFT = 0x36,
    KEY_F1 = 0x3B,
    KEY_F4 = 0x3E,
    KEY_PRINT_SCREEN = 0xB7,
    KEY_UP = 0xC8,
    KEY_LEFT = 0xCB,
    KEY_RIGHT = 0xCD,
    KEY_DOWN = 0xD0,
    KEY_DELETE = 0xD3
};
enum MouseButton : std::uint8_t
{
    MOUSE_LEFT,
    MOUSE_RIGHT,
    MOUSE_MIDDLE,
    WHEEL_UP = 8,
    WHEEL_DOWN = 9
};
enum PadButton : std::uint8_t
{
    PAD_A,
    PAD_B,
    PAD_X,
    PAD_Y,
    PAD_LB,
    PAD_RB,
    PAD_BACK,
    PAD_START,
    PAD_LEFT_STICK,
    PAD_RIGHT_STICK,
    PAD_LT,
    PAD_RT,
    CROSS_UP = 0x20 // One more for each 45 degrees clockwise. The same with a plain pad.
};
// Any other pad has its buttons in this order.
enum PlainButton : std::uint8_t
{
    PLAIN_A,
    PLAIN_B,
    PLAIN_X,
    PLAIN_Y,
    PLAIN_LB,
    PLAIN_RB,
    PLAIN_LT,
    PLAIN_RT,
    PLAIN_BACK,
    PLAIN_START,
    PLAIN_LEFT_STICK,
    PLAIN_RIGHT_STICK
};

// The buttons of one action, by Device.
struct Buttons
{
    std::array<std::uint8_t, DEVICES> of{NONE, NONE, NONE, NONE};
    bool operator==(const Buttons& other) const noexcept { return of == other.of; }
    bool operator!=(const Buttons& other) const noexcept { return of != other.of; }
};
using Layout = std::array<Buttons, ACTIONS_OF_FILE>;

// What a new player has. Of plain pads there is nothing in it: see FillColumn.
Layout StartLayout() noexcept;

// A pad that is there, and for which no action has a button yet, gets the start layout. True when it did so.
bool FillColumn(Layout& layout, Device pad) noexcept;

// The name in the ini; empty for the fixed ones.
const char* NameOf(Action action) noexcept;

// As the ini keeps them: eight hexadecimal digits. Of a plain pad it is the button plus one, and 0 is none.
std::uint32_t ToNumber(const Buttons& buttons) noexcept;
Buttons ToButtons(std::uint32_t number) noexcept;
} // namespace septim::controls

#endif
