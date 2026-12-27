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
    // To the side of that. Only who sits turns his head apart from his body. Getting up throws it away, he then stands
    // as the seat stood: put it to 0 at the key for a chair, and when he is off for a horse. Look does it at the latest
    // when he is on his feet.
    float head = 0;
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
    bool third = false;        // Behind him; else in his eyes.
    float distance = 150;      // fVanityModeWheelDefault. It stays while he looks through his own eyes.
    float right = 0, down = 0; // Around him, away from its place behind his back.
    // It goes round him, as nobody touched anything for a while; it is seen from outside then. `down` is the whole
    // angle now, and what he looks up or down himself does not count.
    bool byItself = false;
    double untouched = 0; // Seconds.
    double wentRound = 0; // Seconds that it went round since the game was started. Up and down goes by this.
};
// `wheel` as in Devices. A dead one is always seen from outside.
void Wheel(Camera& camera, float wheel, bool dead, const Settings& settings) noexcept;
// He sits down, gets up, gets on a horse or off it: the camera then stands at 300 at least, and stays so.
void SeatChanges(Camera& camera, const Settings& settings) noexcept;

// While the view key is held (ViewKey in Holds.h): the camera turns instead of the player. Else it goes back.
void Around(Camera& camera, bool held, const Devices& devices, const Turn& stick, const Settings& settings) noexcept;

// What the game knows of him.
struct Able
{
    bool weaponOut = true;
    bool casts = true; // He chose a spell, and his arms are free. Whether it then fails does not matter.
    bool jumps = true; // He does not carry too much, and makes no strong strike.
};
// Did the player touch something that counts? Only a few actions do. Ask after GoWalk, which presses actions, and
// before Wheel. The press that ends the going round strikes in the same picture, but draws no bow yet.
bool Touched(const Controls& controls, const Devices& devices, const Camera& camera, const Now& now, const Able& able,
             const Settings& settings) noexcept;
// Only while he plays: not in a menu that stops the world, not when the game moves him, not when he is dead.
void ByItself(Camera& camera, bool touched, double seconds, const Settings& settings) noexcept;
} // namespace septim::controls

#endif
