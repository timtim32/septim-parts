// Keys for menus and for typing. These do not ask actions: they get each stroke by itself, in order.
#ifndef SEPTIM_CONTROLS_STROKES_H
#define SEPTIM_CONTROLS_STROKES_H

#include "septim/controls/Settings.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace septim::controls
{
struct Stroke
{
    std::uint8_t key = 0;
    bool down = false;
};

// Add what the system tells, call Go once per picture, and use one stroke per picture. Empty it when a menu took a
// stroke as a button, and when the console opens or closes.
class Strokes
{
public:
    static constexpr std::size_t MOST = 32; // More are lost.

    // A key that the system repeats by itself is not to be added again.
    void Add(Stroke stroke) noexcept;
    // Backspace, Delete, left and right repeat while they are held. They do not pile up: a repeat only comes when the
    // list is empty.
    void Go(double seconds, const Settings& settings) noexcept;
    bool Next(Stroke& stroke) noexcept; // False: there is none.
    void Empty() noexcept { count = 0; }
    void StopRepeating() noexcept { repeats = 0; } // Another window is in front.
    std::size_t Count() const noexcept { return count; }

private:
    std::array<Stroke, MOST> list{};
    std::size_t first = 0, count = 0;
    std::uint8_t repeats = 0; // The one that went down last.
    double wait = 0;          // Seconds until it comes again.
    bool begins = false;
};

// What a stroke is to a menu that is not typed in.
enum class MenuKey : std::uint8_t
{
    None,
    Yes, // The button "yes".
    Up,
    Down,
    Left,
    Right,
    PageLeft,
    PageRight
};
MenuKey MenuKeyOf(Stroke stroke, bool shift, bool mouseMoves) noexcept;

// May this letter be typed? The letter itself comes from the system.
bool MayType(std::uint8_t key, char32_t letter, const Settings& settings) noexcept;

// The arrow of the mouse in a menu, in points of the screen.
struct Arrow
{
    double x = 0, y = 0;
    void Go(float right, float down, double width, double height) noexcept;
};
} // namespace septim::controls

#endif
