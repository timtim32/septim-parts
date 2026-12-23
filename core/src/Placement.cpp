#include "septim/core/Placement.h"

namespace septim
{
namespace core
{
namespace
{
bool IsPlain(float v) { return std::fabs(v) <= LARGEST; } // Not endless, and a number.

Point3 Turned(const Turn& q, const Point3& p)
{
    const Point3 axis{q.x, q.y, q.z};
    const Point3 twice = Cross(axis, p) * 2;
    return p + twice * q.w + Cross(axis, twice);
}
} // namespace

void PartialPlacement::SetMove(const Point3& to) noexcept
{
    if (IsPlain(to.x) && IsPlain(to.y) && IsPlain(to.z))
        move = to;
}
void PartialPlacement::SetTurn(const Turn& to) noexcept
{
    if (IsPlain(to.w) && IsPlain(to.x) && IsPlain(to.y) && IsPlain(to.z))
        turn = to;
}
void PartialPlacement::SetSize(float to) noexcept
{
    if (IsPlain(to))
        size = to;
}

PartialPlacement JoinUnder(const PartialPlacement& a, const PartialPlacement& b) noexcept
{
    PartialPlacement r;
    if (a.HasSize() && b.HasSize())
        r.SetSize(a.size * b.size);
    if (a.HasTurn() && b.HasTurn())
        r.SetTurn(Normalized(a.turn * b.turn));
    if (a.HasMove() && b.HasMove())
    {
        const Point3 turned = r.HasTurn() ? Turned(a.turn, b.move) : b.move;
        r.SetMove(a.move + (r.HasSize() ? turned * r.size : turned));
    }
    return r;
}

PartialPlacement AddUp(const PartialPlacement& a, const PartialPlacement& b) noexcept
{
    PartialPlacement r;
    if (a.HasMove() && b.HasMove())
        r.SetMove(a.move + b.move);
    if (a.HasTurn() && b.HasTurn())
        r.SetTurn(Normalized(a.turn * b.turn));
    if (a.HasSize() && b.HasSize())
        r.SetSize(a.size * b.size);
    return r;
}

PartialPlacement InverseParts(const PartialPlacement& a) noexcept
{
    PartialPlacement r;
    if (a.HasMove())
        r.SetMove(-a.move);
    if (a.HasTurn())
        r.SetTurn(Inverse(a.turn));
    if (a.HasSize())
        r.SetSize(1 / a.size);
    return r;
}

PartialPlacement InverseUnder(const PartialPlacement& a) noexcept
{
    PartialPlacement r = InverseParts(a);
    if (r.HasMove())
    {
        const Point3 turned = r.HasTurn() ? Turned(r.turn, r.move) : r.move;
        r.SetMove(r.HasSize() ? turned * r.size : turned);
    }
    return r;
}
} // namespace core
} // namespace septim
