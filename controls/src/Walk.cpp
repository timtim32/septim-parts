#include "septim/controls/Walk.h"

#include "Sums.h"

#include <utility>

namespace septim::controls
{
namespace
{
constexpr double SPEED_OF_TILT = 0.02; // So from half way on it is his whole speed.
constexpr double RUNS_FROM = 90;       // The tilt of both axes together.
constexpr double MOST_OF_HORSE = 1.5;  // Of the tilt; and always with keys.
} // namespace

Walk GoWalk(Feet& feet, Controls& controls, Tilt stick, const Now& now, const Settings& settings) noexcept
{
    const auto works = [&](Action action) { return WorksNow(action, now) == Works::Yes; };
    const bool horse = now.seat == Seat::Horse;
    const double tilt = std::hypot(static_cast<double>(stick.right), static_cast<double>(stick.down));
    const bool rests = !(tilt > 0) || !std::isfinite(tilt);

    if (works(AUTO_MOVE) && controls.Pressed(AUTO_MOVE))
        feet.autoMove = !feet.autoMove;
    // It asks what is down, so with a key held it goes on and off again in this one picture. On a horse the side steps
    // steer.
    const bool side = !horse && (controls.Down(LEFT) || controls.Down(RIGHT));
    if (works(FORWARD) && (controls.Down(FORWARD) || controls.Down(BACK) || side))
        feet.autoMove = false;
    if (works(ALWAYS_RUN) && controls.Pressed(ALWAYS_RUN))
        feet.alwaysRun = !feet.alwaysRun;

    Walk walk;
    if (!works(FORWARD))
        return walk;
    walk.forward = controls.Down(FORWARD);
    walk.back = controls.Down(BACK);
    walk.left = controls.Down(LEFT);
    walk.right = controls.Down(RIGHT);
    const bool keys = walk.Any();
    if (!keys && !rests)
    {
        walk.byStick = walk.sideByStick = true;
        // The nearest of 8 directions, 0 is ahead, clockwise.
        const double angle = std::atan2(static_cast<double>(stick.right), -static_cast<double>(stick.down));
        const int way = (static_cast<int>(std::lround(angle / (45 * DEGREE))) + 8) % 8;
        walk.forward = way == 7 || way == 0 || way == 1;
        walk.right = way >= 1 && way <= 3;
        walk.back = way >= 3 && way <= 5;
        walk.left = way >= 5 && way <= 7;
        const double goes = settings.anyDirection != 0 && !horse ? angle : way * 45 * DEGREE;
        walk.toRight = Short(std::sin(goes));
        walk.ahead = Short(std::cos(goes));
        const double most = std::max(std::fabs(stick.right), std::fabs(stick.down));
        walk.speed = Short(Held(most * SPEED_OF_TILT, 0, 1));
        walk.runs = tilt >= RUNS_FROM;
    }
    if (feet.autoMove) // A stick, or on a horse a key to the side, adds its direction.
    {
        walk.forward = true;
        walk.byStick = false;
    }
    if (!walk.Any())
        return walk;
    if (!walk.byStick)
    {
        const int right = walk.right - walk.left, ahead = walk.forward - walk.back;
        const double length = right != 0 && ahead != 0 ? std::sqrt(2.0) : 1;
        walk.toRight = Short(right / length);
        walk.ahead = Short(ahead / length);
        walk.speed = 1;
        walk.runs = controls.Down(RUN) != feet.alwaysRun; // Held while he always runs, it makes him walk.
    }

    for (const auto& [on, action] :
         {std::pair{walk.forward, FORWARD}, std::pair{walk.back, BACK}, std::pair{walk.left, LEFT},
          std::pair{walk.right, RIGHT}, std::pair{walk.runs, RUN}})
        if (on && !controls.AskPlayer(action).down)
            controls.Press(action);
    return walk;
}

float HorseTurn::Go(const Walk& walk, Tilt stick, double passed, const Settings& settings) noexcept
{
    const double most = Held(settings.horseTurns, 0, 1e6), grows = Held(settings.horseTurnGrows, 0, 1e9);
    const double seconds = Seconds(passed);
    // The degrees of one side. Summed over the picture, so that the number of pictures does not matter.
    const auto side = [&](bool down, double& speed)
    {
        const double begins = down ? std::min(speed, most) : 0;
        speed = begins;
        if (!down)
            return 0.0;
        const double growing = grows > 0 ? std::min(seconds, (most - begins) / grows) : 0;
        speed = grows > 0 ? std::min(begins + grows * growing, most) : begins;
        return (begins + speed) / 2 * growing + speed * (seconds - growing);
    };
    const double toLeft = side(walk.left, left), toRight = side(walk.right, right);
    const double times = walk.sideByStick
                             ? Held(std::fabs(static_cast<double>(stick.right)) * SPEED_OF_TILT, 0, MOST_OF_HORSE)
                             : MOST_OF_HORSE;
    return Short((toRight - toLeft) * times * DEGREE);
}
} // namespace septim::controls
