#include "Stem.h"

namespace septim::trees::detail
{
namespace
{
Place Turned(const Place& v, const Place& axis, const SinCos& by)
{
    return v * by.cos + Cross(axis, v) * by.sin + axis * (Dot(axis, v) * (1 - by.cos));
}
} // namespace

void Heading::Turn(const Place& axis, double angle)
{
    const SinCos by = SinCosOf(angle);
    const Place around = axis; // It may be one of the three below.
    forward = Turned(forward, around, by);
    front = Turned(front, around, by);
    side = Turned(side, around, by);
}

void Heading::Straighten(double strength)
{
    const Place axis{forward.y, -forward.x, 0}; // At right angles to `forward` and to the z axis.
    const double sine = std::sqrt(axis.x * axis.x + axis.y * axis.y);
    if (!(sine > 1e-12))
        return;
    // Past level it is the angle to straight down that counts, so what hangs is hardly turned.
    const double angle = AngleOf(sine, forward.z), toAxis = AngleOf(sine, std::fabs(forward.z));
    Turn(axis * (1 / sine), strength * toAxis * (1 - angle / PI));
}

LevelCurves::LevelCurves(const BranchLevel& l)
    : level(l), bend(l.bend), strength(l.straightenStrength), wind(l.wind), length(l.length), radius(l.radius),
      radiusAlong(l.radiusAlong), startAngle(l.startAngle), straighten(l.straighten)
{
}

std::vector<Ring> GrowRings(const LevelCurves& curves, double ringPower, Random& random, const Place& foot,
                            Heading heading, double length, double radius, double strength)
{
    const BranchLevel& level = curves.level;
    const std::uint64_t segments = level.segments;
    const auto radiusAt = [&](double along)
    {
        return radius * (Value(level.radiusAlong, curves.radiusAlong, along) +
                         level.radiusAlong.variation * random.NextAround());
    };

    std::vector<Ring> rings;
    rings.reserve(static_cast<std::size_t>(segments) + 1);
    Place centre = foot;
    double along = 0;
    double ringRadius = radiusAt(0);
    for (std::uint64_t i = 0;; ++i)
    {
        const double up = Value(level.straighten, curves.straighten, along);
        heading.Straighten(strength * 2 * (2 * up - 1));
        const double first = random.NextAround(), second = random.NextAround();
        if (i > 0) // Two numbers are drawn for the first ring as well, and do nothing.
        {
            const double most = curves.MostBend(along);
            heading.Turn(heading.front, -most * first);
            heading.Turn(heading.side, most * second);
        }
        rings.push_back({along, centre, heading.forward, heading.front, heading.side, ringRadius});
        if (i == segments)
            return rings;
        const double next = Power(static_cast<double>(i + 1) / static_cast<double>(segments), ringPower);
        centre = centre + heading.forward * (length * (next - along));
        along = next;
        ringRadius = radiusAt(along);
        random.Next(); // The use of these two is not known.
        random.Next();
    }
}

bool GoodLevel(const TreeFile& file, std::size_t index, std::string& error)
{
    const BranchLevel& level = file.general.levels[index];
    if (level.segments == 0 || (std::uint64_t{level.segments} + 1) * (std::uint64_t{level.sides} + 1) > MOST_POINTS)
    {
        error = "branch level " + std::to_string(index) + " asks for " + std::to_string(level.segments) + " by " +
                std::to_string(level.sides) + " points";
        return false;
    }
    if (index < file.levels16000.size())
    {
        const double power = file.levels16000[index].ringPower;
        if (!(power >= 0 && power <= 100))
        {
            error = "branch level " + std::to_string(index) + " asks for rings at a power of " + std::to_string(power);
            return false;
        }
    }
    return true;
}

bool GoodRings(const std::vector<Ring>& rings)
{
    double sum = 0;
    for (const Ring& r : rings)
        sum = std::fmax(sum, std::fabs(r.centre.x) + std::fabs(r.centre.y) + std::fabs(r.centre.z) +
                                 std::fabs(r.radius)) +
              (r.centre.x + r.centre.y + r.centre.z + r.radius) * 0; // Keeps a NaN, which fmax would lose.
    return sum < 1e9;
}
} // namespace septim::trees::detail
