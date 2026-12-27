#include "septim/controls/When.h"

namespace septim::controls
{
namespace
{
struct Row
{
    Works world, menu, off;
    bool sitting = true, helpless = true, holding = true; // Does it work while he is that?
};
constexpr Works NO = Works::No, YES = Works::Yes;
constexpr Row WALKS{YES, NO, NO}, STRIKES{YES, NO, NO, false, false, false}, QUICK{YES, NO, NO, true, false, true};

// The one table, by Action.
const Row ROWS[] = {
    WALKS,                       // FORWARD
    WALKS,                       // BACK
    WALKS,                       // LEFT
    WALKS,                       // RIGHT
    STRIKES,                     // USE
    {YES, NO, NO},               // ACTIVATE
    STRIKES,                     // BLOCK
    STRIKES,                     // CAST
    {YES, NO, NO, true, false},  // READY
    {YES, NO, YES},              // SNEAK
    {YES, NO, YES},              // RUN
    {YES, NO, YES},              // ALWAYS_RUN
    {YES, NO, YES},              // AUTO_MOVE
    {YES, NO, NO, false, false}, // JUMP
    {YES, NO, YES},              // VIEW
    {YES, Works::Closes, NO},    // MENUS
    {YES, NO, NO},               // WAIT
    {NO, NO, NO},                // QUICK_MENU
    QUICK,                       // QUICK_1 to QUICK_8
    QUICK,
    QUICK,
    QUICK,
    QUICK,
    QUICK,
    QUICK,
    QUICK,
    {YES, Works::Text, YES},   // QUICK_SAVE
    {YES, Works::Text, YES},   // QUICK_LOAD
    {YES, NO, YES},            // GRAB
    {YES, Works::Escape, YES}, // PAUSE
    {YES, YES, YES},           // CONSOLE
    {YES, YES, YES},           // PICTURE
};
static_assert(sizeof(ROWS) / sizeof(ROWS[0]) == ACTIONS, "one row for each action");
} // namespace

Works WorksNow(Action action, const Now& now) noexcept
{
    if (action >= ACTIONS)
        return Works::No;
    const Row& row = ROWS[action];
    if (now.mainMenu)
        return action == PAUSE ? Works::Escape : action == PICTURE ? Works::Yes : Works::No;
    if (now.menu)
        return row.menu;
    if (now.off && row.off == Works::No)
        return Works::No;
    // On a horse he can jump.
    const bool sits = now.seat == Seat::Chair || (now.seat == Seat::Horse && action != JUMP);
    if ((sits && !row.sitting) || (now.helpless && !row.helpless) || (now.holds && !row.holding))
        return Works::No;
    return row.world;
}
bool LooksNow(const Now& now) noexcept { return !now.menu && !now.mainMenu; }
bool WheelWorksNow(const Now& now) noexcept { return !now.menu && !now.mainMenu; }

Answer AskNow(const Controls& controls, Action action, const Now& now) noexcept
{
    return WorksNow(action, now) == Works::Yes ? controls.Ask(action) : Answer{};
}

EscapeIs EscapeDoes(bool mainMenu, bool listOfSaves, bool pause, bool forbidden) noexcept
{
    if (forbidden)
        return EscapeIs::Nothing;
    if (listOfSaves)
        return EscapeIs::ClosesSaves;
    if (mainMenu)
        return EscapeIs::Nothing;
    return pause ? EscapeIs::ClosesPause : EscapeIs::OpensPause;
}

Page PageKey(const Controls& controls) noexcept
{
    for (std::uint8_t key = KEY_F1; key <= KEY_F4; ++key)
        if (controls.Ask(KEYS, key).pressed)
            return static_cast<Page>(key - KEY_F1);
    return NO_PAGE;
}
Page PagesAfter(const Pages& pages, Page key) noexcept
{
    if (pages.open != NO_PAGE)
        return key == pages.open ? NO_PAGE : key;
    if (pages.otherMenu || pages.dead)
        return NO_PAGE;
    return key != NO_PAGE ? key : pages.last;
}
} // namespace septim::controls
