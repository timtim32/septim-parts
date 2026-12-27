#include "septim/controls/Look.h"

#include "Sums.h"

namespace septim::controls
{
namespace
{
constexpr double DEAD_PART = 0.1;    // Of the way of a stick.
constexpr double STRAIGHT = 0.15;    // An axis with less than this part of the other one does nothing.
constexpr double PICTURES = 60;      // In a second, for numbers of the game that are meant for one picture.
constexpr float LEAST_TIMES = 0.05f; // A smaller one in the ini is not meant for us: the shipped file has 0.002.
constexpr double TIMES_RIGHT = 0.25, TIMES_DOWN = 0.15;
constexpr double LEGS_OF_COUNTS = 24, LEGS_OF_TILT = 0.02, MOST_LEGS = 1.5;

// `number` is that of the ini, which begins at 1.
double AxisOf(const Devices& devices, float number)
{
    if (!(number >= 1 && number < AXES + 1))
        return 0;
    const double way = Held(devices.axes[static_cast<std::size_t>(number) - 1], -1, 1);
    if (std::isnan(devices.axes[static_cast<std::size_t>(number) - 1]))
        return 0;
    const double beyond = std::fabs(way) - DEAD_PART;
    return beyond > 0 ? std::copysign(100 * beyond / (1 - DEAD_PART), way) : 0;
}
bool Read(const Devices& devices, const Settings& settings)
{
    return devices.inFront && settings.usePad != 0 && (devices.pad == PAD || devices.pad == PLAIN_PAD);
}
double Border(float degrees) { return Held(degrees, 0, 90) * DEGREE; }
} // namespace

float Degrees(float radian) noexcept { return Short(radian / DEGREE); }

Tilt WalkTilt(const Devices& devices, const Settings& settings) noexcept
{
    if (!Read(devices, settings))
        return {};
    return {Short(Held(AxisOf(devices, settings.walkAxisRight) * settings.walkTimesRight, -100, 100)),
            Short(Held(AxisOf(devices, settings.walkAxisBack) * settings.walkTimesBack, -100, 100))};
}
Tilt LookTilt(const Devices& devices, const Settings& settings) noexcept
{
    if (!Read(devices, settings))
        return {};
    const Tilt tilt{Short(AxisOf(devices, settings.lookAxisRight)), Short(AxisOf(devices, settings.lookAxisDown))};
    return settings.swapLookAxes != 0 ? Tilt{tilt.down, tilt.right} : tilt;
}

Turn MouseTurn(const Devices& devices, const Settings& settings) noexcept
{
    if (!devices.inFront)
        return {};
    const float down = Short(devices.below * settings.mouse);
    return {Short(devices.right * settings.mouse), settings.invert != 0 ? -down : down};
}

Turn StickTurn::Go(Tilt tilt, double passed, const Settings& settings) noexcept
{
    if (tilt.Rests())
    {
        seconds = 0;
        return {};
    }
    double right = Held(tilt.right, -100, 100), down = Held(tilt.down, -100, 100);
    if (std::fabs(right) < STRAIGHT * std::fabs(down))
        right = 0;
    else if (std::fabs(down) < STRAIGHT * std::fabs(right))
        down = 0;
    right *= settings.lookTimesRight >= LEAST_TIMES ? settings.lookTimesRight : TIMES_RIGHT;
    down *= settings.lookTimesDown >= LEAST_TIMES ? settings.lookTimesDown : TIMES_DOWN;

    // The share goes evenly from its start to 1. Here it is summed over the time of the picture, not taken at one
    // moment of it, so the number of pictures does not matter.
    const double from = Held(settings.stickStartsAt, 0, 1), length = Held(settings.stickStartTime, 0, 3600);
    const auto until = [&](double t)
    {
        const double grows = std::min(t, length);
        return length > 0 ? from * grows + (1 - from) * grows * grows / (2 * length) + (t - grows) : t;
    };
    const double before = seconds;
    seconds += Seconds(passed);
    const double times = (until(seconds) - until(before)) * PICTURES * settings.stick;
    seconds = std::min(seconds, length + 1); // From there on it all goes evenly.
    return {Short(right * times), Short(settings.invert != 0 ? -down * times : down * times)};
}

void Look(View& view, const Turn& mouse, const Turn& stick, Seat seat, bool stiff, const Settings& settings) noexcept
{
    const double lowest = Border(seat == Seat::Horse   ? settings.horseDown
                                 : seat == Seat::Chair ? settings.chairDown
                                                       : settings.down);
    const double down = static_cast<double>(view.down) + mouse.down + stick.down;
    view.down = Short(std::isnan(down) ? 0 : Held(down, -Border(settings.up), lowest));

    const double right = stiff ? 0 : static_cast<double>(mouse.right) + stick.right;
    if (seat == Seat::Feet)
    {
        // What the head was turned to the side the body takes over, so that nothing jumps when he gets up.
        view.heading = Short(Round(view.heading + (static_cast<double>(view.head) + right), 360 * DEGREE));
        if (!(view.heading < Short(360 * DEGREE)))
            view.heading = 0;
        view.head = 0;
        return;
    }
    const double most = Held(settings.headAside, 0, 180) * DEGREE, head = view.head + right;
    view.head = Short(std::isnan(head) ? 0 : Held(head, -most, most));
}

float LegsOfTurn(float right, double seconds, const Settings& settings) noexcept
{
    const double whole = LEGS_OF_COUNTS * std::fabs(static_cast<double>(settings.mouse)) * PICTURES * Seconds(seconds);
    const double legs = std::fabs(static_cast<double>(right)) / whole;
    return right == 0 ? 0 : Short(Held(legs, 0, MOST_LEGS));
}
float LegsOfTilt(float right) noexcept
{
    return Short(Held(std::fabs(static_cast<double>(right)) * LEGS_OF_TILT, 0, MOST_LEGS));
}

void Wheel(Camera& camera, float wheel, bool dead, const Settings& settings) noexcept
{
    const double farther = -static_cast<double>(wheel) * settings.wheel;
    if (std::isnan(farther) || farther == 0)
        return;
    const double most = Held(settings.farthest, 0, 1e6), least = std::min(Held(settings.nearest, 0, 1e6), most);
    if (dead)
    {
        const double leastDead = std::min(Held(settings.nearestDead, 0, 1e6), most);
        camera.third = true;
        camera.distance = Short(Held(camera.distance + farther, leastDead, most));
    }
    else if (camera.third)
    {
        const double distance = Held(camera.distance + farther, -1, most);
        if (distance < least)
            camera.third = false;
        camera.distance = Short(std::max(distance, least));
    }
    else if (farther > 0)
    {
        camera.third = true;
        camera.distance = Short(Held(least + farther, std::min(Held(settings.thirdFrom, 0, 1e6), most), most));
    }
}

void Around(Camera& camera, bool held, const Devices& devices, const Turn& stick, const Settings& settings) noexcept
{
    if (!held)
    {
        if (!camera.byItself)
            camera.right = camera.down = 0;
        return;
    }
    // The game gives degrees in a second and then multiplies counts by the time of a picture, though they have the time
    // in them. Repaired: as at 60 pictures a second, always.
    const double inFront = devices.inFront ? DEGREE / PICTURES : 0, sign = settings.invert != 0 ? -1 : 1;
    camera.byItself = false;
    camera.untouched = 0;
    const double right = camera.right + devices.right * inFront * settings.aroundRight + stick.right;
    const double down = camera.down + devices.below * inFront * settings.aroundDown * sign + stick.down;
    camera.right = Short(Round(right, 360 * DEGREE));
    camera.down = Short(std::isnan(down) ? 0 : Held(down, -Border(settings.up), Border(settings.down)));
}

bool Touched(const Controls& controls, const Devices& devices, const Settings& settings) noexcept
{
    if (devices.inFront && (devices.right != 0 || devices.below != 0 || devices.wheel != 0))
        return true;
    if (!LookTilt(devices, settings).Rests())
        return true;
    for (std::size_t i = 0; i < ACTIONS; ++i)
        switch (const auto action = static_cast<Action>(i))
        {
        case ALWAYS_RUN:
        case MENUS:
        case WAIT:
        case QUICK_MENU:
        case QUICK_SAVE:
        case QUICK_LOAD:
        case PAUSE:
        case CONSOLE:
        case PICTURE:
            break;
        case RUN: // The game presses it itself when he always runs.
            if (controls.AskPlayer(action).down)
                return true;
            break;
        default:
            if (controls.Down(action))
                return true;
        }
    return false;
}
void ByItself(Camera& camera, bool touched, double seconds, const Settings& settings) noexcept
{
    if (touched)
    {
        if (camera.byItself)
            camera.right = camera.down = 0;
        camera.byItself = false;
        camera.untouched = 0;
        return;
    }
    const double passed = Seconds(seconds), after = Held(settings.byItselfAfter, 0, 1e9), before = camera.untouched;
    camera.untouched = std::min(before + passed, 2e9);
    if (!(camera.untouched >= after))
        return;
    if (!camera.byItself)
        camera.right = camera.down = 0;
    camera.byItself = true;
    // Only the time behind the border turns it. Up and down goes once in each round. [own]
    const double right = camera.right + (camera.untouched - std::max(before, after)) * settings.byItselfTurns * DEGREE;
    camera.right = Short(Round(right, 360 * DEGREE));
    camera.down = Short(-std::sin(static_cast<double>(camera.right)) * Border(settings.byItselfHeight));
}
} // namespace septim::controls
