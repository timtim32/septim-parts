// Adding up the shapes of a surface: a bow that is drawn, an ear that moves, a ghost. There is one shape in rest and a
// number of differences from it, and each counts by its share.
#ifndef SEPTIM_ANIMATION_SHAPES_H
#define SEPTIM_ANIMATION_SHAPES_H

#include "septim/animation/AnimationData.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace septim::animation
{
// The shapes of one surface of a model. Made once, and shared by everything with that model.
class Shapes
{
public:
    using Triangle = std::array<std::uint32_t, 3>;

    // The first list is the shape in rest, the others are differences from it, all of as many points. The triangles are
    // only for a surface that asks for new directions. Gives nothing without memory, without a list, or when the lists
    // or triangles do not fit together.
    static std::shared_ptr<const Shapes> Make(const std::vector<std::vector<Vec3>>& lists,
                                              std::vector<Triangle> triangles = {}) noexcept;

    std::size_t Count() const noexcept { return m_count; } // With the one in rest.
    std::size_t Points() const noexcept { return m_count > 0 ? m_points.size() / m_count : 0; }

private:
    friend class ShapedSurface;
    std::vector<Vec3> m_points; // List after list.
    std::vector<Triangle> m_triangles;
    std::size_t m_count = 0;
};

// The shares of one surface. It belongs to one thread at a time.
class ShapedSurface
{
public:
    explicit ShapedSurface(std::shared_ptr<const Shapes> shapes) noexcept;
    bool IsGood() const noexcept { return m_shapes != nullptr; } // False without memory.

    // From a mover or a named animation. The first one always counts fully, whatever is set. A share that is not said,
    // or is not finite, keeps its last value, and that is 0 before it was ever set.
    void SetShare(std::size_t shape, std::optional<float> share) noexcept;

    // Whether the points are others than at the last call of AddUp.
    bool HasChanged() const noexcept;
    // Writes down all points, and their directions when `directions` is there and the shapes have triangles. When no
    // share has changed since the last time it writes nothing and gives false. Call it when the surface is drawn.
    bool AddUp(Vec3* points, Vec3* directions = nullptr) noexcept;

private:
    std::shared_ptr<const Shapes> m_shapes;
    std::vector<float> m_shares, m_added; // As they are now, and as they were at the last AddUp.
    bool m_isAdded = false;
};
} // namespace septim::animation

#endif
