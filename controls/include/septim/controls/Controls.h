// Which action is on, was just pressed, was just let go.
//
// Once per picture, before anything of the game runs, the program says what keys, mouse and pad do now: Read. From then
// on all questions of that picture get the same answer. While the game loads or waits the same goes on, so that nothing
// pressed there comes out later.
//
//     Devices devices;                      // The program keeps it, and changes it as the system tells it.
//     Turned(devices, KEYS, 0x11, true);    // W goes down.
//     controls.Read(devices, layout, settings);
//     devices.NextPicture();                // Hits, counts and the wheel begin anew.
//     if (controls.Pressed(JUMP)) ...
#ifndef SEPTIM_CONTROLS_CONTROLS_H
#define SEPTIM_CONTROLS_CONTROLS_H

#include "septim/controls/Settings.h"

#include <array>
#include <bitset>
#include <cstdint>

namespace septim::controls
{
// The six axes of a pad, in the order of the numbers in the ini, which begin at 1. The first two are the left stick of
// a known pad, and 3 and 6 its right one. Each from -1 to 1; right and down (towards him) are more.
enum Axis : std::uint8_t
{
    AXIS_LEFT_RIGHT,
    AXIS_LEFT_DOWN,
    AXIS_RIGHT_RIGHT,
    AXIS_4,
    AXIS_5,
    AXIS_RIGHT_DOWN,
    AXES
};

// What the devices do now.
struct Devices
{
    using Set = std::bitset<256>;

    bool inFront = true; // Our window. While another one is, nothing is on.
    // What is down now, and what went down since the last picture, also when it is up again. A key that repeats by
    // itself did not go down.
    std::array<Set, 3> down, hit;           // By KEYS, MOUSE and PAD. Triggers and cross stand in their own places.
    float right = 0, below = 0;             // Counts of the mouse since the last picture; right and down are more.
    float wheel = 0;                        // Since the last picture; 120 is one notch, up (away from him) is more.
    Device pad = DEVICES;                   // PAD or PLAIN_PAD; DEVICES is none.
    std::array<std::uint8_t, 2> triggers{}; // Of a known pad.
    int cross = -1;                         // 0 is up, one more for each 45 degrees clockwise. -1: nothing.
    std::array<float, AXES> axes{};

    void NextPicture() noexcept
    {
        hit = {};
        right = below = wheel = 0;
    }
};
// A key, a mouse button or a pad button goes down or up.
void Turned(Devices& devices, Device device, std::uint8_t number, bool down) noexcept;

struct Answer
{
    bool down = false;    // On now.
    bool pressed = false; // On now, and off in the last picture, or let go and hit again in between.
    bool letGo = false;   // Off now, and on in the last picture, or let go and hit again in between.
    // Off now without being let go, so nothing comes of it: no arrow flies and no quick key is used. Another window
    // came in front, or the second stick made it the console.
    bool dropped = false;
    // By the second stick. What the press already did goes back, if it can: see SneakKey in Holds.h.
    bool takenBack = false;
    bool Changed() const noexcept { return pressed || letGo || dropped; }
};

class Controls
{
public:
    void Read(const Devices& devices, const Layout& layout, const Settings& settings) noexcept;

    // An action with several buttons gives yes when any of them does, so it can be pressed again while it is down.
    Answer Ask(Action action) const noexcept;
    bool Down(Action action) const noexcept { return Ask(action).down; }
    bool Pressed(Action action) const noexcept { return Ask(action).pressed; }
    bool LetGo(Action action) const noexcept { return Ask(action).letGo; }
    bool Changed(Action action) const noexcept { return Ask(action).Changed(); }
    // By keys, mouse or pad, not by the game itself.
    Answer AskPlayer(Action action) const noexcept;

    // One key or button, for menus. PLAIN_PAD gives nothing while a known pad is used, and the other way round.
    Answer Ask(Device device, std::uint8_t number) const noexcept;
    bool AnyPressed(Device device) const noexcept; // Any of its buttons.
    // Any of these, for lists of goods.
    bool Down(const Buttons& buttons) const noexcept;

    // The game presses an action for the rest of this picture. Do it right after Read and in each picture as long as it
    // lasts: the first one without it is the one in which it is let go.
    void Press(Action action) noexcept;

    // A menu used this button. It is off from now on until it is let go and pressed again, so that closing a menu with
    // B does not open it again, and does nothing else in the world.
    void Take(Device device, std::uint8_t number) noexcept;

private:
    using Set = Devices::Set;
    // Of one key, or of all actions together: on now, on in the last picture, hit since, and dropped if it went off.
    template <typename Bits> struct State
    {
        Bits now{}, last{}, hit{}, drop{};
    };
    template <typename Bits> Answer AnswerOf(const State<Bits>& state, std::size_t i) const noexcept;
    void Sum() noexcept;

    std::array<State<Set>, 3> buttons; // Without what is taken.
    std::array<Set, 3> raw, rawHit, taken;
    std::uint16_t wheel = 0;                       // Bits as those of the mouse.
    std::array<State<std::bitset<ACTIONS>>, 4> by; // By keys, mouse, pad and the game itself.
    std::bitset<ACTIONS> byWheel;
    std::array<Buttons, ACTIONS> layout{};
    Device pad = DEVICES;
    bool away = false; // Another window is in front.
    Set joined;        // Sticks that opened the console together: silent until they are let go.
};
} // namespace septim::controls

#endif
