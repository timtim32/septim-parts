// Which way he asks to go, how fast, and whether he runs: from keys, from a stick, or walking on by itself.
#ifndef SEPTIM_CONTROLS_WALK_H
#define SEPTIM_CONTROLS_WALK_H

#include "septim/controls/Look.h"

namespace septim::controls
{
// What two keys turned on. `alwaysRun` is kept in the save.
struct Feet
{
    bool alwaysRun = false;
    bool autoMove = false;
};

struct Walk
{
    // The four actions. Forward and back can both be on: who walks him says what wins.
    bool forward = false, back = false, left = false, right = false;
    // The direction, of length 1; 0 and 0 when they cancel out.
    float toRight = 0, ahead = 0;
    float speed = 0; // The share of his speed, 0 to 1.
    bool runs = false;
    bool byStick = false;
    bool sideByStick = false; // Left and right come from the stick, whatever the rest comes from.
    bool Any() const noexcept { return forward || back || left || right; }
};

// Once per picture, right after Controls::Read. It presses the walking actions and RUN for the stick, for running for
// ever and for walking on by itself, so that whoever asks later in the picture sees them. In a menu, and with the
// controls switched off, he stands.
//
// Keys go before the stick. Always running is for the keys; a stick runs when it is pushed far enough. Walking on by
// itself ends, and does not begin, while a key for walking is down. A stick does not end it: it adds its direction.
Walk GoWalk(Feet& feet, Controls& controls, Tilt stick, const Now& now, const Settings& settings) noexcept;

// Turning a horse with the side steps. Each side has a speed of its own, which grows while its action is down.
struct HorseTurn
{
    double left = 0, right = 0; // Degrees in a second, before the times of keys or stick.
    // The turn of this picture, in radian, right is more.
    float Go(const Walk& walk, Tilt stick, double seconds, const Settings& settings) noexcept;
};
} // namespace septim::controls

#endif
