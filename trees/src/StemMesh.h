// The points and triangles around a trunk or branch, and the bulges at the foot of a trunk.
#ifndef SEPTIM_TREES_STEM_MESH_H
#define SEPTIM_TREES_STEM_MESH_H

#include "Branches.h"
#include "septim/trees/Tree.h"

namespace septim::trees::detail
{
class StemMeshes
{
public:
    StemMeshes(const TreeFile& file, double size, const Wind& wind);

    std::uint64_t TrianglesOf(const Stem& stem) const;
    // Adds one trunk or branch in full light.
    void Add(const Stem& stem, Mesh& mesh) const;

private:
    const TreeFile& m_file;
    const double m_size;
    const Wind& m_wind;
};
} // namespace septim::trees::detail

#endif
