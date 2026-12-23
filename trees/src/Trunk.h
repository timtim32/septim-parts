// Grows the trunk of a tree: the line of rings it follows.
#ifndef SEPTIM_TREES_TRUNK_H
#define SEPTIM_TREES_TRUNK_H

#include "Rings.h"
#include "septim/trees/TreeFile.h"

#include <optional>
#include <string>

namespace septim::trees::detail
{
struct Trunk
{
    double size = 0;   // Of the whole tree. Lengths and radii in a file are parts of it.
    double width = 0;  // Of the first ring, without bulges.
    double height = 0; // Up to where the first branch can start.
    Stem stem;
};

// Gives nothing and fills `error` when the file asks for a trunk that cannot be made.
std::optional<Trunk> GrowTrunk(const TreeFile& file, std::uint32_t seed, std::string& error);
} // namespace septim::trees::detail

#endif
