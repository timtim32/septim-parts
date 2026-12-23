#include "Exact.h"

#include <cmath>

namespace septim::particles::detail
{
SinCos SinCosOf(double angle)
{
    if (!(angle > -1e6 && angle < 1e6))
        return {0, 1};
    // Quarter turns are taken off in two pieces, the first with few enough digits to be exact when multiplied.
    constexpr double QUARTER = 1.57079632673412561417, QUARTER_REST = 6.07710050650619224932e-11;
    const double quarters = std::floor(angle * (2 / PI) + 0.5);
    const double x = (angle - quarters * QUARTER) - quarters * QUARTER_REST;
    // The series of Taylor, for at most an eighth of a turn: the first term left out is below 1e-16.
    const double q = x * x;
    double s = -1.0 / 1307674368000.0, c = 1.0 / 20922789888000.0;
    s = s * q + 1.0 / 6227020800.0;
    s = s * q - 1.0 / 39916800.0;
    s = s * q + 1.0 / 362880.0;
    s = s * q - 1.0 / 5040.0;
    s = s * q + 1.0 / 120.0;
    s = s * q - 1.0 / 6.0;
    s = s * q * x + x;
    c = c * q - 1.0 / 87178291200.0;
    c = c * q + 1.0 / 479001600.0;
    c = c * q - 1.0 / 3628800.0;
    c = c * q + 1.0 / 40320.0;
    c = c * q - 1.0 / 720.0;
    c = c * q + 1.0 / 24.0;
    c = c * q - 1.0 / 2.0;
    c = c * q + 1.0;
    switch (static_cast<int>(quarters - 4 * std::floor(quarters / 4)))
    {
    case 1:
        return {c, -s};
    case 2:
        return {-s, -c};
    case 3:
        return {-c, s};
    default:
        return {s, c};
    }
}

double Fading(double x)
{
    if (!(x < 700))
        return 0;
    if (!(x > 0))
        return 1;
    // e^-x = 2^-n * e^-r with r between 0 and half of ln 2, or a little below 0.
    constexpr double LN2 = 0.693147180559945309417;
    const double n = std::floor(x / LN2 + 0.5);
    const double r = -(x - n * LN2);
    double e = 1.0 / 3628800.0;
    e = e * r + 1.0 / 362880.0;
    e = e * r + 1.0 / 40320.0;
    e = e * r + 1.0 / 5040.0;
    e = e * r + 1.0 / 720.0;
    e = e * r + 1.0 / 120.0;
    e = e * r + 1.0 / 24.0;
    e = e * r + 1.0 / 6.0;
    e = e * r + 1.0 / 2.0;
    e = e * r + 1.0;
    e = e * r + 1.0;
    return std::ldexp(e, -static_cast<int>(n));
}
} // namespace septim::particles::detail
