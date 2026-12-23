// Sine, cosine and e to a power that give the same bits on every computer. Those of the standard library may differ in
// the last digit from one system to another. These use only + - * /, which IEEE 754 rounds in one way; the library is
// built with -ffp-contract=off for the same reason.
#ifndef SEPTIM_PARTICLES_EXACT_H
#define SEPTIM_PARTICLES_EXACT_H

namespace septim::particles::detail
{
constexpr double PI = 3.14159265358979323846;

struct SinCos
{
    double sin, cos;
};

// For angles up to a million; larger ones and those that are no number give the angle 0.
SinCos SinCosOf(double angle);

// e to the power of -x, for an x of 0 or more. 0 for a very large x and for one that is no number.
double Fading(double x);
} // namespace septim::particles::detail

#endif
