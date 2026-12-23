#include "StemMesh.h"

#include "Stem.h"

#include <algorithm>

namespace septim::trees::detail
{
namespace
{
// The bulges do not follow the tree's seed but one of their own, in the row of numbers that the rand() of Microsoft's C
// library gives. Its constants are public.
class BulgeRandom
{
public:
    explicit BulgeRandom(std::uint32_t seed) : m_state(seed) {}

    double Next() // From 0 to 1.
    {
        m_state = m_state * 214013u + 2531011u;
        return static_cast<double>(m_state >> 16 & 0x7fff) / 0x7fff;
    }
    double NextAround() { return 2 * Next() - 1; }

private:
    std::uint32_t m_state;
};

struct Bulge
{
    double angle, width; // In degrees, counted from the first point of a ring; the width is to one side.
    double length;       // As a part of the trunk.
    double height;       // As a part of the radius.
};

// More would not fit around any trunk; the game's files have 38 at most. [own]
constexpr std::uint32_t MOST_BULGES = 1000;

std::vector<Bulge> MakeBulges(const Level16000& l, std::uint32_t seed)
{
    BulgeRandom random(seed);
    std::vector<Bulge> bulges;
    const std::uint32_t count = std::min(l.bulges, MOST_BULGES);
    bulges.reserve(count);
    const double first = 360 * random.Next();
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const double place = random.Next();
        Bulge b;
        b.angle = first + 360.0 / count * i * (place + l.bulgeSpread * (1 - place));
        b.width = l.bulgeWidth + l.bulgeWidthVariation * random.NextAround();
        b.length = l.bulgeLength + l.bulgeLengthVariation * random.NextAround();
        b.height = l.bulgeHeight + l.bulgeHeightVariation * random.NextAround();
        bulges.push_back(b);
    }
    return bulges;
}

double ToThePower(double x, double power) { return Power(x, std::clamp(power, 0.0, 100.0)); }

// By how much the radius grows. Bulges that overlap count together.
double Outward(const std::vector<Bulge>& bulges, const Level16000& l, double along, double angle)
{
    double sum = 1;
    for (const Bulge& b : bulges)
    {
        const double turns = (angle - b.angle) / 360;
        const double away = 360 * std::fabs(turns - std::floor(turns + 0.5));
        if (away < b.width && along < b.length)
            sum += b.height * ToThePower(1 - away / b.width, l.bulgeRoundness) *
                   ToThePower(1 - along / b.length, l.bulgeSlope);
    }
    return sum;
}

// How dark the bark is at a place, from 0 to 1. The bare trunk is in full light, but for its lowest ring. It is darkest
// where the crown begins, and gets lighter toward the top. A branch starts as dark as the place it grows from, and ends
// in full light.
double Dark(const Stem& stem, const BranchLevel& level, double along)
{
    if (stem.level > 0)
        return stem.darkAtFoot * (1 - along);
    if (along <= 0)
        return 1;
    const double from = level.childrenFrom, to = level.childrenTo;
    if (along < from || !(to > from))
        return 0;
    const double up = std::fmin((along - from) / (to - from), 1);
    return 1 - up * up;
}

Vec3 ToVec3(const Place& p) { return {static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z)}; }

} // namespace

StemMeshes::StemMeshes(const TreeFile& file, double size, const Wind& wind) : m_file(file), m_size(size), m_wind(wind)
{
}

void StemMeshes::Add(const Stem& stem, Mesh& mesh) const
{
    const BranchLevel& level = m_file.general.levels[stem.level];
    const std::size_t sides = level.sides, rings = stem.rings.size(), across = sides + 1;
    if (sides < 1 || rings < 2)
        return;
    std::vector<Bulge> bulges;
    Level16000 shape;
    if (stem.level == 0 && !m_file.levels16000.empty())
    {
        shape = m_file.levels16000.front();
        bulges = MakeBulges(shape, m_file.bulgeSeed);
    }
    const Level15000 picture = stem.level < m_file.levels15000.size() ? m_file.levels15000[stem.level] : Level15000{};

    // The picture turns to the one side for an even seed and to the other for an odd one.
    const double twist = stem.seed % 2 == 0 ? picture.twist : -double{picture.twist};
    const double repeat = level.repeatAlong * (level.repeatAlongWhole ? 1 : stem.length / m_size);
    const double shift = picture.shiftAlong ? level.repeatAlong * (-0.5 - stem.direction) : 0;

    std::vector<SinCos> around(sides);
    for (std::size_t j = 0; j < sides; ++j)
        around[j] = SinCosOf(2 * PI * static_cast<double>(j) / static_cast<double>(sides));
    std::vector<Place> places(rings * sides);
    for (std::size_t i = 0; i < rings; ++i)
    {
        const Ring& r = stem.rings[i];
        for (std::size_t j = 0; j < sides; ++j)
        {
            const double angle = 360 * static_cast<double>(j) / static_cast<double>(sides);
            const double radius = r.radius * Outward(bulges, shape, r.along, angle);
            places[i * sides + j] = r.centre + (r.side * around[j].cos - r.front * around[j].sin) * radius;
        }
    }

    const auto start = static_cast<std::uint32_t>(mesh.points.size());
    for (std::size_t i = 0; i < rings; ++i)
    {
        const Ring& r = stem.rings[i];
        const std::size_t below = i == 0 ? 0 : i - 1, above = i + 1 == rings ? i : i + 1;
        const double wind = m_wind.At(stem, r.along), dark = Dark(stem, level, r.along);
        // The last point is the first one again, with another place in the picture.
        for (std::size_t j = 0; j < across; ++j)
        {
            const std::size_t k = j % sides;
            MeshPoint p;
            p.position = ToVec3(places[i * sides + k]);
            const Place& next = places[i * sides + (k + 1) % sides];
            const Place& before = places[i * sides + (k + sides - 1) % sides];
            const Place normal = Cross(next - before, places[above * sides + k] - places[below * sides + k]);
            const double length = std::sqrt(Dot(normal, normal));
            p.normal = length > 1e-12 ? ToVec3(normal * (1 / length)) : Vec3{0, 0, 1}; // [code], from BEHAVIOUR.md
            p.tangent = ToVec3(r.side * -around[k].sin - r.front * around[k].cos);
            p.secondTangent = ToVec3(r.forward * -1);
            p.across = static_cast<float>(level.repeatAcross * static_cast<double>(j) / static_cast<double>(sides) +
                                          twist * r.along);
            p.along = static_cast<float>(shift - repeat * r.along);
            p.windWeight = static_cast<float>(wind);
            p.windGroup = stem.windGroup;
            p.shade = static_cast<float>(dark); // Not the shade yet: that takes the dimming as well.
            mesh.points.push_back(p);
        }
    }
    for (std::size_t i = 0; i + 1 < rings; ++i)
        for (std::size_t j = 0; j < sides; ++j)
        {
            const auto low = static_cast<std::uint32_t>(start + i * across + j);
            const auto high = static_cast<std::uint32_t>(low + across);
            mesh.triangles.insert(mesh.triangles.end(), {high, low, high + 1, high + 1, low, low + 1});
        }
}
} // namespace septim::trees::detail
