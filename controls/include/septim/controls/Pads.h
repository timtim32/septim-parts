// Which pad is used, and whether the player holds the pad or keys and mouse now.
#ifndef SEPTIM_CONTROLS_PADS_H
#define SEPTIM_CONTROLS_PADS_H

#include "septim/controls/Look.h"

#include <cstddef>

namespace septim::controls
{
// Of the pads that are there now, by PAD and PLAIN_PAD: which one to read, or -1. A known one goes before any other. Of
// several known ones the one that was used stays; `used` is its place in the list, or -1. Of the others only the first
// counts. Pads may come and go: ask again when the list changes, and give the layout its column with FillColumn.
int WhichPad(const Device* pads, std::size_t count, int used) noexcept;

// Which hints a menu shows, and whether it shows the arrow or the lit row.
struct Leads
{
    bool pad = false;
    void Go(const Controls& controls, const Devices& devices, const Settings& settings) noexcept;
};
} // namespace septim::controls

#endif
