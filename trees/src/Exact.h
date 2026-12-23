// Sine, cosine and arc tangent that give the same bits on every computer. The ones of the standard library may differ
// in the last digit from one system to another, and a tree that is grown from them would too. These use only + - * /
// and the square root, which IEEE 754 rounds in one way. The library is built with -ffp-contract=off for the same
// reason.
#ifndef SEPTIM_TREES_EXACT_H
#define SEPTIM_TREES_EXACT_H

namespace septim::trees::detail
{
constexpr double PI = 3.14159265358979323846;

struct SinCos
{
    double sin, cos;
};

// For angles in radians up to a million turns; larger ones and those that are no number give the angle 0.
SinCos SinCosOf(double angle);

// x to the power y, for an x from 0 to 1 and a y from 0 to 100.
double Power(double x, double y);

// The angle of the point (x, y), from -PI to PI; 0 for the point (0, 0).
double AngleOf(double y, double x);
} // namespace septim::trees::detail

#endif
