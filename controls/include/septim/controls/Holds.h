// Tapping, holding and letting go, as far as it is about time and buttons. What the body then does is not here.
//
// Each of these gets the Answer of its action from AskNow, so nothing while the action does not work.
#ifndef SEPTIM_CONTROLS_HOLDS_H
#define SEPTIM_CONTROLS_HOLDS_H

#include "septim/controls/When.h"

#include <cstdint>

namespace septim::controls
{
// ---- USE ----

enum class Weapon : std::uint8_t
{
    Away,
    ComesOut, // Or goes away: his arms are at it.
    Out
};
enum class WeaponKind : std::uint8_t
{
    Hand, // Also bare hands.
    Bow,
    Staff
};
struct Striker
{
    Weapon weapon = Weapon::Out;
    WeaponKind kind = WeaponKind::Hand;
    // From the picture after Strikes or StrikesHard on. An ordinary strike: until the next one may follow. A strong
    // one: until it is over. An arrow: from LetsGo until it leaves the bow.
    bool striking = false;
    bool pastHit = false; // The strike that goes on is past the moment in which it hits.
    bool arrows = true;   // He has one for this bow.
    bool sneaks = false;
    bool swims = false;
    bool inAir = false;
    bool tooHeavy = false; // Carries too much.
    float acrobatics = 0;
};
enum class Does : std::uint8_t
{
    Nothing,
    TakesOut,      // The weapon.
    Strikes,       // Also with a staff. A strike ends blocking.
    StrikesHard,   // A strong one begins, in the direction he walks. It takes the place of a strike that still goes on.
    Draws,         // The bow, as long as he holds.
    LetsGo,        // The arrow.
    TakesArrowOff, // The action stopped working, such as by a menu, or another window came in front.
    StopsStrike    // Another window came in front while the strike stood in its first picture: it is not made.
};
struct StrikeNow
{
    Does does = Does::Nothing;
    bool waits = false; // The ordinary strike stands in its first picture; when this ends it runs on.
};
// A tap is an ordinary strike. Held for more than 0.3 s, the ordinary strike hits first, and a strong one follows it
// and hits too. Who holds on gets the next strong one 0.3 s after the end of that.
struct StrikeKey
{
    // `mayStrike`: false drops everything, such as when he staggers. When it happens, or USE stops working, while the
    // bow is drawn, then nothing counts until he has let go of the button and his arms do nothing.
    StrikeNow Go(const Answer& use, const Striker& he, bool mayStrike, double seconds,
                 const Settings& settings) noexcept;

    enum class Next : std::uint8_t
    {
        None,
        Ordinary, // He pressed during a strike.
        Strong    // He held long enough during an ordinary one.
    };
    Next next = Next::None; // One is kept, never two.
    double held = 0;        // Seconds since the strike began, or since his arms were free.
    bool runs = false;      // That clock.
    bool waits = false;     // As in StrikeNow.
    bool holdsOn = false;  // He holds while the weapon comes out or a strong strike goes on: the clock runs after that.
    bool drawn = false;    // The bow.
    bool stopped = false;  // The game itself made him let go of the bow;
    bool released = false; // and since then he let go of the button.
};
bool StrongStrikeAllowed(const Striker& he, const Settings& settings) noexcept;

// ---- VIEW ----

struct ViewKey
{
    struct Outcome
    {
        bool otherView = false; // Now: he let go in time.
        bool around = false;    // The camera turns around him.
    };
    Outcome Go(const Answer& view, double seconds, const Settings& settings) noexcept;

    double held = 0;
    bool down = false;
};

// ---- CAST ----

// Casts, and again as soon as he can, as long as he holds.
struct CastKey
{
    bool Go(const Answer& cast, bool can) noexcept; // True: try it.
    void Failed() noexcept { waits = true; }        // Not enough magicka: not again until he let go.

    bool waits = false;
};

// ---- BLOCK with a bow ----

// Zooms from a new press with the arrow on the string until let go.
struct ZoomKey
{
    bool Go(const Answer& block, bool arrowOnString) noexcept;

    bool zooms = false;
};

// ---- SNEAK and the quick keys ----

struct SneakKey
{
    // Does he go down or stand up now? At once with the press, and back again when that becomes the console.
    bool Go(const Answer& sneak, bool horse, bool paralysed, bool heldByScript) noexcept;

    bool turned = false; // By the press that he still holds.
};

struct QuickNow
{
    int shows = -1; // Which of the eight is held: shows what is on it. In the list of goods or magic: puts it there.
    int uses = -1;  // Which one was let go.
};
QuickNow QuickKeys(const Controls& controls, const Now& now) noexcept;
} // namespace septim::controls

#endif
