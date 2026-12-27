#include "septim/controls/Pads.h"

#include "Sums.h"

namespace septim::controls
{
namespace
{
constexpr double COUNTS = 3; // Up to here the mouse only trembles.
}

int WhichPad(const Device* pads, std::size_t count, int used) noexcept
{
    if (used >= 0 && static_cast<std::size_t>(used) < count && pads[used] == PAD)
        return used;
    for (const Device wanted : {PAD, PLAIN_PAD})
        for (std::size_t i = 0; i < count; ++i)
            if (pads[i] == wanted)
                return static_cast<int>(i);
    return -1;
}

void Leads::Go(const Controls& controls, const Devices& devices, const Settings& settings) noexcept
{
    if (!devices.inFront)
        return;
    const bool byPad = controls.AnyPressed(PAD) || controls.AnyPressed(PLAIN_PAD) ||
                       !WalkTilt(devices, settings).Rests() || !LookTilt(devices, settings).Rests();
    const bool byKeys = std::hypot(static_cast<double>(devices.right), static_cast<double>(devices.below)) > COUNTS ||
                        controls.AnyPressed(KEYS) || controls.AnyPressed(MOUSE);
    if (byPad != byKeys) // Both at once: it stays as it is, or it would go to and fro.
        pad = byPad;
}
} // namespace septim::controls
