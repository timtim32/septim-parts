#include "septim/animation/Shapes.h"

#include "Numbers.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>

namespace septim::animation
{
namespace
{
// A share so near to 0 is 0.
constexpr float NOTHING = 0.001f;

using Direction = std::array<double, 3>;

// Of length 1, or all 0 for what has no direction.
Direction ToLengthOne(const Direction& v)
{
    const double length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    return length > 0 && std::isfinite(length) ? Direction{v[0] / length, v[1] / length, v[2] / length} : Direction{};
}

Direction DirectionOf(const Vec3& a, const Vec3& b, const Vec3& c)
{
    const Direction u{static_cast<double>(b.x) - a.x, static_cast<double>(b.y) - a.y, static_cast<double>(b.z) - a.z};
    const Direction v{static_cast<double>(c.x) - a.x, static_cast<double>(c.y) - a.y, static_cast<double>(c.z) - a.z};
    return ToLengthOne({u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]});
}
} // namespace

std::shared_ptr<const Shapes> Shapes::Make(const std::vector<std::vector<Vec3>>& lists,
                                           std::vector<Triangle> triangles) noexcept
{
    if (lists.empty())
        return nullptr;
    const std::size_t points = lists[0].size();
    if (std::any_of(lists.begin(), lists.end(), [&](const std::vector<Vec3>& list) { return list.size() != points; }))
        return nullptr;
    for (const Triangle& triangle : triangles)
        if (std::any_of(triangle.begin(), triangle.end(), [&](std::uint32_t point) { return point >= points; }))
            return nullptr;
    try
    {
        auto made = std::make_shared<Shapes>();
        made->m_points.reserve(points * lists.size());
        for (const std::vector<Vec3>& list : lists)
            made->m_points.insert(made->m_points.end(), list.begin(), list.end());
        made->m_triangles = std::move(triangles);
        made->m_count = lists.size();
        return made;
    }
    catch (const std::exception&)
    {
        return nullptr;
    }
}

ShapedSurface::ShapedSurface(std::shared_ptr<const Shapes> shapes) noexcept
{
    if (!shapes)
        return;
    try
    {
        m_shares.resize(shapes->Count());
        m_shares[0] = 1;
        m_added = m_shares;
        m_shapes = std::move(shapes);
    }
    catch (const std::exception&)
    {
        m_shares.clear();
    }
}

void ShapedSurface::SetShare(std::size_t shape, std::optional<float> share) noexcept
{
    if (shape == 0 || shape >= m_shares.size() || !share || !std::isfinite(*share))
        return;
    m_shares[shape] = std::fabs(*share) < NOTHING ? 0 : *share;
}

bool ShapedSurface::HasChanged() const noexcept { return m_shapes && (!m_isAdded || m_shares != m_added); }

bool ShapedSurface::AddUp(Vec3* points, Vec3* directions) noexcept
{
    if (!HasChanged())
        return false;
    const std::size_t count = m_shapes->Points();
    const Vec3* first = m_shapes->m_points.data();
    std::copy(first, first + count, points);
    // List after list, because most have a share of 0.
    for (std::size_t shape = 1; shape < m_shares.size(); ++shape)
    {
        const float share = m_shares[shape];
        if (share == 0)
            continue;
        const Vec3* apart = first + shape * count;
        for (std::size_t i = 0; i < count; ++i)
        {
            points[i].x += share * apart[i].x;
            points[i].y += share * apart[i].y;
            points[i].z += share * apart[i].z;
        }
    }
    if (directions && !m_shapes->m_triangles.empty())
    {
        std::fill(directions, directions + count, Vec3{});
        for (const Shapes::Triangle& t : m_shapes->m_triangles)
        {
            const Direction way = DirectionOf(points[t[0]], points[t[1]], points[t[2]]);
            for (const std::uint32_t point : t)
            {
                directions[point].x += detail::ToFloat(way[0]);
                directions[point].y += detail::ToFloat(way[1]);
                directions[point].z += detail::ToFloat(way[2]);
            }
        }
        for (std::size_t i = 0; i < count; ++i)
        {
            const Direction way = ToLengthOne({directions[i].x, directions[i].y, directions[i].z});
            directions[i] = {detail::ToFloat(way[0]), detail::ToFloat(way[1]), detail::ToFloat(way[2])};
        }
    }
    std::copy(m_shares.begin(), m_shares.end(), m_added.begin());
    m_isAdded = true;
    return true;
}
} // namespace septim::animation
