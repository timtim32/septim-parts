// From counts of the mouse and the tilt of a stick to where the player looks, and the camera around him.
//
// Angles are in radian, as the game counts them: right and down are more. Degrees(x) gives degrees.
#ifndef SEPTIM_CONTROLS_LOOK_H
#define SEPTIM_CONTROLS_LOOK_H

#include "septim/controls/Controls.h"
#include "septim/controls/When.h"

namespace septim::controls
{
float Degrees(float radian) noexcept;

// ---- Sticks ----

// From -100 to 100. The first tenth of the way is dead.
struct Tilt
{
    float right = 0, down = 0;
    bool Rests() const noexcept { return right == 0 && down == 0; }
};
Tilt WalkTilt(const Devices& devices, const Settings& settings) noexcept;
Tilt LookTilt(const Devices& devices, const Settings& settings) noexcept;

// ---- Turning ----

struct Turn
{
    float right = 0, down = 0;
};
Turn MouseTurn(const Devices& devices, const Settings& settings) noexcept;

// The stick turns at a speed that grows in the first moments. The same way of the stick gives the same turn, however
// many pictures it lasts.
struct StickTurn
{
    double seconds = 0; // Since it left its rest.
    Turn Go(Tilt tilt, double seconds, const Settings& settings) noexcept;
};

struct View
{
    float heading = 0; // Of the body: 0 up to a whole round.
    float head = 0;    // To the side of that. Only who sits turns his head apart from his body.
    float down = 0;
};
// Stops hard at the border: what is too much is lost. `stiff`: he is dead, dying, knocked out, staggering, moved by the
// game itself, or on the way to or from a seat; then he only looks up and down.
void Look(View& view, const Turn& mouse, const Turn& stick, Seat seat, bool stiff, const Settings& settings) noexcept;

// How strongly the legs show that he turns, 0 to 1.5; and for a stick that walks sideways.
float LegsOfTurn(float right, double seconds, const Settings& settings) noexcept;
float LegsOfTilt(float right) noexcept;

// ---- The camera ----

struct Camera
{
    bool third = false; // Behind him; else in his eyes.
    float distance = 50;
    float right = 0, down = 0; // Around him, away from its place behind his back.
    bool byItself = false;     // It goes round him, as nobody touched anything for a while.
    double untouched = 0;      // Seconds.
};
// `wheel` as in Devices. A dead one is always seen from outside.
void Wheel(Camera& camera, float wheel, bool dead, const Settings& settings) noexcept;

// While the view key is held (ViewKey in Holds.h): the camera turns instead of the player. Else it goes back.
void Around(Camera& camera, bool held, const Devices& devices, const Turn& stick, const Settings& settings) noexcept;

// Did the player touch anything that counts? Running for ever, saving, loading and opening menus do not.
bool Touched(const Controls& controls, const Devices& devices, const Settings& settings) noexcept;
// Not in a menu that stops the world.
void ByItself(Camera& camera, bool touched, double seconds, const Settings& settings) noexcept;
} // namespace septim::controls

#endif
