#include "Exact.h"

#include <cmath>

namespace septim::trees::detail
{
SinCos SinCosOf(double angle)
{
    if (!(std::fabs(angle) < 2e6 * PI))
        return {0, 1};
    // Turn back to -45 to 45 degrees. PI / 2 in two parts, the first with zeros at the end, keeps the rest precise.
    const double quarters = std::floor(angle / (PI / 2) + 0.5);
    const double r = (angle - quarters * 1.57079632673412561417) - quarters * 6.07710050650619224932e-11;
    const double q = r * r;
    // The series of Taylor, as far as a double can see.
    double sine = 1, cosine = 1;
    for (int n = 17; n > 1; n -= 2)
        sine = 1 - q / (n * (n - 1)) * sine;
    for (int n = 18; n > 1; n -= 2)
        cosine = 1 - q / (n * (n - 1)) * cosine;
    sine *= r;
    switch (static_cast<long long>(quarters) & 3)
    {
    case 0:
        return {sine, cosine};
    case 1:
        return {cosine, -sine};
    case 2:
        return {-sine, -cosine};
    default:
        return {-cosine, sine};
    }
}

double Power(double x, double y)
{
    if (!(y > 0))
        return 1;
    if (!(x > 0))
        return 0;
    if (x >= 1 || y == 1)
        return x >= 1 ? 1 : x;
    // x = m * 2^e with m from 0.7 to 1.4, so the series for its logarithm is short.
    int e = 0;
    double m = std::frexp(x, &e);
    if (m < 0.70710678118654752440)
    {
        m *= 2;
        --e;
    }
    const double z = (m - 1) / (m + 1), q = z * z;
    double sum = 0;
    for (int n = 23; n > 0; n -= 2)
        sum = 1.0 / n + q * sum;
    constexpr double LN2 = 0.69314718055994530942;
    const double power = y * (2 * z * sum + e * LN2);
    if (power < -700)
        return 0;
    const double whole = std::floor(power / LN2 + 0.5);
    const double r = power - whole * LN2;
    double result = 1;
    for (int n = 16; n > 0; --n)
        result = 1 + r / n * result;
    return std::ldexp(result, static_cast<int>(whole));
}

double AngleOf(double y, double x)
{
    const double ax = std::fabs(x), ay = std::fabs(y);
    if (!(ax + ay > 0))
        return 0;
    // The tangent of the smaller angle to an axis, then twice the half angle: from 45 to 11.25 degrees at most.
    double t = ax > ay ? ay / ax : ax / ay;
    t = t / (1 + std::sqrt(1 + t * t));
    t = t / (1 + std::sqrt(1 + t * t));
    const double q = t * t;
    double sum = 0;
    for (int n = 25; n > 0; n -= 2)
        sum = 1.0 / n - q * sum;
    double angle = 4 * t * sum;
    if (ax <= ay)
        angle = PI / 2 - angle;
    if (x < 0)
        angle = PI - angle;
    return y < 0 ? -angle : angle;
}
} // namespace septim::trees::detail
