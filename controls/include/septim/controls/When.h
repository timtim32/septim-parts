// Which action works when. Controls answers always, also in a menu, because menus ask too: the click is USE. What the
// player does with an answer goes by this table.
#ifndef SEPTIM_CONTROLS_WHEN_H
#define SEPTIM_CONTROLS_WHEN_H

#include "septim/controls/Controls.h"

#include <cstdint>

namespace septim::controls
{
enum class Seat : std::uint8_t
{
    Feet,
    Chair,
    Horse
};

// What surrounds the player now.
struct Now
{
    bool menu = false;     // One that stops the world: goods, map, talking, a message, pause.
    bool mainMenu = false; // Before a game is loaded.
    bool off = false;      // A script switched the controls off. It is kept in the save.
    Seat seat = Seat::Feet;
    bool helpless = false; // Knocked out, paralysed, dead or staggering.
    bool holds = false;    // A thing with a spell, or one that he drags out of his goods.
};

enum class Works : std::uint8_t
{
    No,
    Yes,
    Closes, // Closes the menus instead of opening them.
    Escape, // See EscapeDoes.
    Text    // Only a line of text that it cannot now.
};
Works WorksNow(Action action, const Now& now) noexcept;
// Looking about is no action. It goes on with the controls off: scenes count on it.
bool LooksNow(const Now& now) noexcept;
// The wheel for the camera.
bool WheelWorksNow(const Now& now) noexcept;
// The answer, when the action does its usual work now; else nothing.
Answer AskNow(const Controls& controls, Action action, const Now& now) noexcept;

// Escape in or out of menus. `forbidden`: a message that does not allow it.
enum class EscapeIs : std::uint8_t
{
    Nothing,
    ClosesSaves,
    ClosesPause,
    OpensPause
};
EscapeIs EscapeDoes(bool mainMenu, bool listOfSaves, bool pause, bool forbidden) noexcept;

// The pages of the player. F1 to F4 go to them; these keys are fixed and are no actions.
enum Page : std::int8_t
{
    NO_PAGE = -1,
    HIMSELF,
    GOODS,
    MAGIC,
    MAP
};
// The page of the key that was just pressed.
Page PageKey(const Controls& controls) noexcept;

// What MENUS or a page key does with the pages.
struct Pages
{
    Page open = NO_PAGE;    // The one that is seen now.
    Page last = HIMSELF;    // The one of last time.
    bool otherMenu = false; // Any other menu is open.
    bool dead = false;
};
// The page that is open afterwards: NO_PAGE closes them. `key` is that of a page, or NO_PAGE for MENUS. For who asks
// only when WorksNow does not say No.
Page PagesAfter(const Pages& pages, Page key) noexcept;
} // namespace septim::controls

#endif
