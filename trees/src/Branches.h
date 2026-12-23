// Grows the branches of a tree, on the trunk and on each other, and finds the places of its leaves.
#ifndef SEPTIM_TREES_BRANCHES_H
#define SEPTIM_TREES_BRANCHES_H

#include "CurveTable.h"
#include "Trunk.h"

namespace septim::trees::detail
{
struct LeafPlace
{
    Place centre;
    std::uint32_t branch = 0;
    double onBranch = 0;          // Where its twig starts, from 0 to 1.
    std::uint32_t card = 0;       // Twice the kind, and one more when it is mirrored.
    double inside = 0;            // How deep in the crown its twig starts, as for a stem.
    double first = 0, second = 0; // Two random numbers from 0 to 1 that go with it.
};

struct Growth
{
    std::vector<Stem> branches; // In the order in which they are grown: after each one come those that grow on it.
    std::vector<LeafPlace> leaves;
};

// How strongly the places on a trunk or branch follow the wind. Weights run on from a parent to what grows on it.
class Wind
{
public:
    explicit Wind(const TreeFile& file);
    double At(const Stem& stem, double along) const;

private:
    const TreeFile& m_file;
    std::vector<CurveTable> m_along; // For each branch level.
};

// Gives nothing and fills `error` when the file asks for more than can be made.
std::optional<Growth> GrowBranches(const TreeFile& file, const Trunk& trunk, const Wind& wind, std::string& error);
} // namespace septim::trees::detail

#endif
