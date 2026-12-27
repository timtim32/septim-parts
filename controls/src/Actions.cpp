#include "septim/controls/Actions.h"

namespace septim::controls
{
namespace
{
struct Row
{
    const char* name;
    std::uint8_t key, mouse, pad;
};
const Row START[ACTIONS_OF_FILE] = {
    {"Forward", 0x11, NONE, NONE},
    {"Back", 0x1F, NONE, NONE},
    {"SlideLeft", 0x1E, NONE, NONE},
    {"SlideRight", 0x20, NONE, NONE},
    {"Use", NONE, MOUSE_LEFT, PAD_RT},
    {"Activate", 0x39, NONE, PAD_A},
    {"Block", 0x38, MOUSE_RIGHT, PAD_LT},
    {"Cast", 0x2E, NONE, PAD_RB},
    {"Ready Item", 0x21, NONE, PAD_X},
    {"Crouch/Sneak", 0x1D, NONE, PAD_LEFT_STICK},
    {"Run", 0x2A, NONE, NONE},
    {"Always Run", 0x3A, NONE, NONE},
    {"Auto Move", 0x10, NONE, NONE},
    {"Jump", 0x12, NONE, PAD_Y},
    {"Toggle POV", 0x13, MOUSE_MIDDLE, PAD_RIGHT_STICK},
    {"Menu Mode", 0x0F, NONE, PAD_B},
    {"Rest", 0x14, NONE, PAD_BACK},
    {"Quick Menu", KEY_F1, NONE, NONE},
    {"Quick1", 0x02, NONE, CROSS_UP},
    {"Quick2", 0x03, NONE, CROSS_UP + 1},
    {"Quick3", 0x04, NONE, CROSS_UP + 2},
    {"Quick4", 0x05, NONE, CROSS_UP + 3},
    {"Quick5", 0x06, NONE, CROSS_UP + 4},
    {"Quick6", 0x07, NONE, CROSS_UP + 5},
    {"Quick7", 0x08, NONE, CROSS_UP + 6},
    {"Quick8", 0x09, NONE, CROSS_UP + 7},
    {"QuickSave", 0x3F, NONE, NONE},
    {"QuickLoad", 0x43, NONE, NONE},
    {"Grab", 0x2C, NONE, PAD_LB},
};

// By PadButton.
const std::uint8_t ON_PLAIN_PAD[] = {PLAIN_A,    PLAIN_B,     PLAIN_X,          PLAIN_Y,           PLAIN_LB, PLAIN_RB,
                                     PLAIN_BACK, PLAIN_START, PLAIN_LEFT_STICK, PLAIN_RIGHT_STICK, PLAIN_LT, PLAIN_RT};
} // namespace

Layout StartLayout() noexcept
{
    Layout layout;
    for (std::size_t i = 0; i < layout.size(); ++i)
        layout[i].of = {START[i].key, START[i].mouse, START[i].pad, NONE};
    return layout;
}

bool FillColumn(Layout& layout, Device pad) noexcept
{
    if (pad != PAD && pad != PLAIN_PAD)
        return false;
    for (const Buttons& one : layout)
        if (one.of[pad] != NONE)
            return false;
    for (std::size_t i = 0; i < layout.size(); ++i)
    {
        const std::uint8_t button = START[i].pad;
        layout[i].of[pad] = pad == PLAIN_PAD && button < sizeof(ON_PLAIN_PAD) ? ON_PLAIN_PAD[button] : button;
    }
    return true;
}

const char* NameOf(Action action) noexcept { return action < ACTIONS_OF_FILE ? START[action].name : ""; }

std::uint32_t ToNumber(const Buttons& buttons) noexcept
{
    const auto plain = static_cast<std::uint8_t>(buttons.of[PLAIN_PAD] + 1); // NONE becomes 0.
    return static_cast<std::uint32_t>(plain) << 24 | static_cast<std::uint32_t>(buttons.of[KEYS]) << 16 |
           static_cast<std::uint32_t>(buttons.of[MOUSE]) << 8 | buttons.of[PAD];
}
Buttons ToButtons(std::uint32_t number) noexcept
{
    const auto byte = [&](int shift) { return static_cast<std::uint8_t>(number >> shift & 0xFF); };
    Buttons buttons;
    buttons.of = {byte(16), byte(8), byte(0), static_cast<std::uint8_t>(byte(24) - 1)};
    return buttons;
}
} // namespace septim::controls
