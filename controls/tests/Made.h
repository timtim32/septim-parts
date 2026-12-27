// Made-up keys, pads and pictures for the tests.
#ifndef SEPTIM_CONTROLS_TESTS_MADE_H
#define SEPTIM_CONTROLS_TESTS_MADE_H

#include "Check.h"
#include "septim/controls/Choose.h"
#include "septim/controls/Holds.h"
#include "septim/controls/Pads.h"
#include "septim/controls/Strokes.h"
#include "septim/controls/Walk.h"

#include <algorithm>
#include <cmath>
#include <iterator>

using namespace septim::controls;

// Works out the value once.
inline bool Near(double value, double page, double off, const char* text, const char* file, int line)
{
    return check::Report(std::fabs(value - page) <= off, text, file, line, check::Values(value, page));
}
#define CHECK_NEAR(value, page, off) Near(value, page, off, #value, __FILE__, __LINE__)
#define CHECK_LIKE(value, page) CHECK_NEAR(value, page, 0.00051)

inline const Settings GAME;

// A computer with a player.
struct Player
{
    Devices devices;
    Controls controls;
    Layout layout = StartLayout();
    Settings settings;

    void Picture()
    {
        controls.Read(devices, layout, settings);
        devices.NextPicture();
    }
    void Key(std::uint8_t key, bool down) { Turned(devices, KEYS, key, down); }
    void Mouse(std::uint8_t button, bool down) { Turned(devices, MOUSE, button, down); }
    void Pad(std::uint8_t button, bool down) { Turned(devices, PAD, button, down); }
    // "d": down, "p": just pressed, "l": just let go, "x": dropped, "b": taken back.
    std::string Says(Action action) const
    {
        const Answer one = controls.Ask(action);
        return std::string(one.down ? "d" : "") + (one.pressed ? "p" : "") + (one.letGo ? "l" : "") +
               (one.dropped ? "x" : "") + (one.takenBack ? "b" : "");
    }
};
// What makes a stick give this tilt.
inline float Way(double tilt)
{
    return tilt == 0 ? 0 : static_cast<float>(std::copysign(0.1 + std::fabs(tilt) / 100 * 0.9, tilt));
}

#endif
