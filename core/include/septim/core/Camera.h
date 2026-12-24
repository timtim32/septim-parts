// The camera, and the way from the world to the screen and back. It stands at a placement and looks along column 0 of
// its matrix; up is column 1 and right is column 2. The size of the placement does not count.
#ifndef SEPTIM_CORE_CAMERA_H
#define SEPTIM_CORE_CAMERA_H

#include "septim/core/Rays.h"

namespace septim
{
namespace core
{
// How near a camera may see. When it sees too near, things that are far away flicker through each other.
struct NearLimits
{
    float least = 0.1f;
    float largestRatio = 10000; // Of farthest to nearest.
};
// Only `nearest` can change, and only upwards.
inline View LimitNear(const View& view, const NearLimits& limits = NearLimits())
{
    View r = view;
    r.nearest = Max(Max(view.nearest, view.farthest / limits.largestRatio), limits.least);
    return r;
}

// Closes nearest and farthest in on a ball. False when it is wholly behind the camera; then the view stays as it was.
bool FitToBall(View& view, const Placement& camera, const Ball& ball, const NearLimits& limits = NearLimits()) noexcept;

// The matrix of a camera at `place` that looks at `point`, with its up as near to `up` as it can be. False when the
// point is nearer than 0.00001, or when `up` has no length or lies along the look direction; then `turn` stays as it
// was. For a camera that hangs on something else, take TurnedBack(turn of that, turn).
bool LookAt(const Point3& place, const Point3& point, const Point3& up, Matrix& turn) noexcept;

// A row times (x, y, z, 1) of a point in the world gives x, y, z and w; its place on the screen is x/w, y/w and z/w.
// From left to right and from bottom to top that goes from -1 to 1, and from nearest to farthest from 0 to 1. w is the
// distance ahead of the camera, and 1 in a flat view.
struct ToScreen
{
    float m[4][4];
};
ToScreen ToScreenOf(const View& view, const Placement& camera) noexcept;

// A rectangle on the screen, in the same numbers, that holds everything of the ball that is on the screen. When any
// part of the ball is at or behind the camera it is the whole screen. When nothing of the ball is on the screen, the
// lowest and the highest can be equal.
Corners OnScreen(const View& view, const Placement& camera, const Ball& ball) noexcept;

// From the camera through a place in the view, x to the right and y up in the units of the view. The direction has
// length 1.
Ray RayThrough(const View& view, const Placement& camera, const Point2& place) noexcept;
// The place in the view of a pixel, counted from the left and from the top of the picture that the camera makes.
inline Point2 FromPixel(const View& view, const Point2& pixel, const Point2& size)
{
    return {view.left + (view.right - view.left) * (pixel.x / size.x),
            view.bottom + (view.top - view.bottom) * (1 - pixel.y / size.y)};
}

// Whether two views with perspective share any space, each taken from the camera itself up to farthest. When it is a
// matter of rounding the answer is yes.
bool Overlap(const View& a, const Placement& cameraA, const View& b, const Placement& cameraB) noexcept;
} // namespace core
} // namespace septim

#endif
