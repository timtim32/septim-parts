#include "septim/animation/Clock.h"

#include <algorithm>
#include <cmath>

namespace septim::animation
{
double Within(double begin, double end, AtEnd atEnd, double time) noexcept
{
    const double length = end - begin;
    if (!(length > 0) || std::isnan(time))
        return begin;
    if (time >= begin && time <= end)
        return time;
    if (atEnd == AtEnd::Stay || !std::isfinite(time))
        return time < begin ? begin : end;

    const double round = atEnd == AtEnd::ThereAndBack ? 2 * length : length;
    double past = std::fmod(time - begin, round); // Exact, and with the sign of the time.
    if (past < 0)
        past += round;
    else if (past == 0 && time > end && atEnd == AtEnd::StartAgain)
        past = length; // The end of a later round.
    if (past > length)
        past = round - past;
    return std::min(begin + past, end);
}

double TimeOf(const Controller& controller, double clock) noexcept
{
    double time = Within(controller.begin, controller.end, controller.atEnd, clock * controller.speed + controller.phase);
    // Not as for an animation: here the end is the begin already. [measured]
    if (controller.atEnd == AtEnd::StartAgain && time == controller.end)
        time = controller.begin;
    return controller.backwards ? controller.end - (time - controller.begin) : time;
}
} // namespace septim::animation
