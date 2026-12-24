#include "septim/core/Turn.h"

namespace septim
{
namespace core
{
namespace
{
// Below this the axis of a turn is not to be trusted.
constexpr double LEAST_TURN = 0.001;

double AxisLength(const Turn& q) { return std::sqrt(double{q.x} * q.x + double{q.y} * q.y + double{q.z} * q.z); }

Turn WithAxis(double w, const Turn& q, double scale)
{
    return {static_cast<float>(w), static_cast<float>(q.x * scale), static_cast<float>(q.y * scale),
            static_cast<float>(q.z * scale)};
}
} // namespace

Turn TurnAboutX(float angle) noexcept
{
    const SineCosine a = SinCos(0.5f * angle);
    return {a.cosine, a.sine, 0, 0};
}

Turn FromMatrix(const Matrix& a) noexcept
{
    const auto& m = a.m;
    const float sum = m[0][0] + m[1][1] + m[2][2];
    if (sum > 0)
    {
        float root = std::sqrt(sum + 1);
        const float w = 0.5f * root;
        root = 0.5f / root;
        return {w, (m[2][1] - m[1][2]) * root, (m[0][2] - m[2][0]) * root, (m[1][0] - m[0][1]) * root};
    }
    // The largest of x, y and z first, so that no small number is divided by.
    int i = 0;
    if (m[1][1] > m[0][0])
        i = 1;
    if (m[2][2] > m[i][i])
        i = 2;
    const int j = (i + 1) % 3, k = (i + 2) % 3;
    float root = std::sqrt(m[i][i] - m[j][j] - m[k][k] + 1);
    float axis[3];
    axis[i] = 0.5f * root;
    root = 0.5f / root;
    axis[j] = (m[j][i] + m[i][j]) * root;
    axis[k] = (m[k][i] + m[i][k]) * root;
    return {(m[k][j] - m[j][k]) * root, axis[0], axis[1], axis[2]};
}

AngleAxis ToAngleAxis(const Turn& q) noexcept
{
    const double length = AxisLength(q);
    if (length < LEAST_TURN)
        return {0, {0, 0, 0}};
    const Turn axis = WithAxis(0, q, 1 / length);
    return {2 * Acos(q.w), {axis.x, axis.y, axis.z}};
}

Turn Log(const Turn& q) noexcept
{
    // From w alone: then a turn that is not of length 1 gives what it always gave.
    const float angle = Acos(q.w);
    const double sine = std::sin(double{angle});
    return WithAxis(0, q, AxisLength(q) < LEAST_TURN || !(sine > 0) ? 1 : angle / sine);
}

Turn Exp(const Turn& q) noexcept
{
    const double angle = AxisLength(q), sine = std::sin(angle);
    return WithAxis(std::cos(angle), q, std::fabs(sine) < LEAST_TURN ? 1 : sine / angle);
}

Turn Between(float t, const Turn& p, const Turn& q) noexcept
{
    const float cosine = Dot(p, q);
    float shareP = 1 - t, shareQ = t;
    // When they are nearly the same a straight line goes at even speed too, and there is no angle to divide by. Two
    // that are nearly opposite have no shortest way: also a line.
    if (std::fabs(cosine) < 0.9999f)
    {
        const float angle = std::acos(cosine);
        shareP = std::sin(shareP * angle);
        shareQ = std::sin(shareQ * angle);
    }
    const Turn sum = p * shareP + q * shareQ;
    // Between two that are opposite the line goes through zero, where hardly more than rounding is left. They are the
    // same turn, so nothing has to move there. All others are at least 0.014 long.
    constexpr float NOTHING_LEFT = 0.001f * 0.001f;
    if (Dot(sum, sum) <= NOTHING_LEFT)
        return t > 0.5f ? q : p;
    // Both shares are still to be divided by the sine of the angle: making the length 1 does that.
    return Normalized(sum);
}

Turn BetweenBent(float t, const Turn& p, const Turn& a, const Turn& b, const Turn& q) noexcept
{
    return Between(2 * t * (1 - t), Between(t, p, q), Between(t, a, b));
}

Turn Helper(const Turn& before, const Turn& here, const Turn& after) noexcept
{
    const Turn back = Inverse(here);
    return here * Exp((Log(back * before) + Log(back * after)) * -0.25f);
}

Turn SmallToZero(const Turn& q) noexcept
{
    return {SmallToZero(q.w), SmallToZero(q.x), SmallToZero(q.y), SmallToZero(q.z)};
}
} // namespace core
} // namespace septim
