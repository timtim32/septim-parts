// Grows the first level of branches on a trunk: for each one the line of rings it follows. trees/GROWING.md says how
// this was found and how close it comes.
#ifndef SEPTIM_TREES_BRANCHES_H
#define SEPTIM_TREES_BRANCHES_H

#include "septim/trees/Trunk.h"

namespace septim::trees
{
struct Branch
{
    std::uint32_t seed = 0;
    double onParent = 0; // Where it starts, from 0 at the foot of its parent to 1 at the end.
    double length = 0;
    double wind = 0; // How strongly it follows the wind.
    std::vector<Ring> rings;
};

// The branches that grow on the trunk, in the order in which they are grown. Gives nothing and fills `error` when the
// file asks for more than can be made. The same input gives the same bits on every computer. Keeps no state and may run
// on several threads at once.
std::optional<std::vector<Branch>> GrowBranches(const TreeFile& file, const Trunk& trunk, std::string& error) noexcept;
} // namespace septim::trees

#endif
