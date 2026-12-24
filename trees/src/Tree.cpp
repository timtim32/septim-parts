#include "septim/trees/Tree.h"

#include "Exact.h"
#include "StemMesh.h"

#include <algorithm>
#include <exception>
#include <numeric>

namespace septim::trees
{
namespace
{
using namespace detail;

constexpr std::uint32_t MOST_DETAIL = 8; // Levels of detail. The game's files have 4 at most. [own]
// The part of the leaves that a coarser level keeps, before what the file takes off. [own], from the numbers of leaves
// that were measured.
constexpr double KEPT_LEAVES = 0.63;
// What one mesh of the game can hold: it counts points and triangles in 16 bits, and a leaf has 4 points. [code] A
// level with more is thinned out; no tree of the game comes near.
constexpr std::size_t MOST_SHOWN = 65535, MOST_SHOWN_LEAVES = 16383;

Vec3 ToVec3(const Place& p) { return {static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z)}; }
Place ToPlace(const Vec3& v) { return {v.x, v.y, v.z}; }

Place Unit(const Place& v)
{
    const double length = std::sqrt(Dot(v, v));
    return length > 1e-9 ? v * (1 / length) : Place{0, 0, 1};
}

double Part(double v) { return v >= 0 ? std::fmin(v, 1) : 0; } // Also 0 for what is no number.

// The box around the centres of all leaves. Leaves are put in order by their place in it. [own]
struct Crown
{
    Place centre, half{1, 1, 1};

    explicit Crown(const std::vector<LeafPlace>& leaves)
    {
        if (leaves.empty())
            return;
        Place low = leaves.front().centre, high = low;
        for (const LeafPlace& l : leaves)
        {
            low = {std::fmin(low.x, l.centre.x), std::fmin(low.y, l.centre.y), std::fmin(low.z, l.centre.z)};
            high = {std::fmax(high.x, l.centre.x), std::fmax(high.y, l.centre.y), std::fmax(high.z, l.centre.z)};
        }
        centre = (low + high) * 0.5;
        half = (high - low) * 0.5;
        half = {std::fmax(half.x, 1), std::fmax(half.y, 1), std::fmax(half.z, 1)};
    }

    Place Scaled(const Place& p) const
    {
        const Place d = p - centre;
        return {d.x / half.x, d.y / half.y, d.z / half.z};
    }
};

// How light a leaf is that lies so deep in the crown: full light at the tips, and darker inward, at first quickly.
double LeafShade(double inside, double dimming)
{
    const double out = 1 - Part(inside);
    return 1 - dimming * (1 - out * out * out);
}

// Turns the picture on a card left to right.
void TurnPicture(TextureCorners& picture)
{
    std::array<float, 8>& uv = picture.uv;
    std::swap(uv[0], uv[2]);
    std::swap(uv[1], uv[3]);
    std::swap(uv[4], uv[6]);
    std::swap(uv[5], uv[7]);
}

// The trunk and all branches, from the largest surface to the smallest. In a bush the trunk can be a stub that is
// smaller than its branches.
std::vector<const Stem*> BySurface(const Trunk& trunk, const Growth& growth, std::vector<double>& surfaces)
{
    std::vector<const Stem*> all{&trunk.stem};
    for (const Stem& branch : growth.branches)
        all.push_back(&branch);
    std::vector<std::pair<double, std::size_t>> order(all.size());
    for (std::size_t i = 0; i < all.size(); ++i)
        order[i] = {-all[i]->Surface(), i};
    std::sort(order.begin(), order.end());
    std::vector<const Stem*> stems;
    for (const auto& [surface, i] : order)
    {
        stems.push_back(all[i]);
        surfaces.push_back(-surface);
    }
    return stems;
}

void MakeBranches(const TreeFile& file, const Trunk& trunk, const Growth& growth, const Wind& wind, double dimming,
                  Tree& tree)
{
    std::vector<double> surfaces;
    const std::vector<const Stem*> stems = BySurface(trunk, growth, surfaces);
    const double whole = std::accumulate(surfaces.begin(), surfaces.end(), 0.0);
    const StemMeshes meshes(file, trunk.size, wind);

    // The leaves hide the thin branches, so only the largest ones are drawn: as many as together have the part of the
    // whole surface that the file wants. A coarser level draws the first ones of the same list.
    const std::uint32_t levels = std::clamp(file.section9000.branchLevels, 1u, MOST_DETAIL);
    tree.branchLevels.resize(levels);
    for (std::uint32_t i = 0; i < levels; ++i)
    {
        const double coarse = levels > 1 ? static_cast<double>(i) / (levels - 1) : 0;
        const double fine = file.section9000.fineBranches;
        const double part = Part(fine + (file.section9000.coarseBranches - fine) * coarse);
        if (!(part > 0) && i > 0)
            continue; // Nothing but leaves.
        Mesh& mesh = tree.branchLevels[i];
        double sum = 0;
        std::size_t count = 0;
        // The one that goes over the limit still counts.
        while (count < stems.size() && (part >= 1 || sum <= part * whole))
            sum += surfaces[count++];
        // The thinnest ones are left out when there are more than fit.
        for (std::size_t s = 0; s < count; ++s)
        {
            const std::size_t points = mesh.points.size(), corners = mesh.triangles.size();
            meshes.Add(*stems[s], mesh);
            if (mesh.points.size() > MOST_SHOWN || mesh.triangles.size() / 3 > MOST_SHOWN)
            {
                mesh.points.resize(points);
                mesh.triangles.resize(corners);
                break;
            }
        }
        for (MeshPoint& p : mesh.points)
            p.shade = static_cast<float>(1 - dimming * Part(p.shade));
    }
}

// The rings were checked, but the bulges of a trunk, the wind and the places in the picture have numbers of their own.
bool GoodNumbers(const Tree& tree)
{
    for (const Leaf& leaf : tree.leaves)
        if (!std::isfinite(leaf.windWeight))
            return false;
    for (const Mesh& mesh : tree.branchLevels)
        for (const MeshPoint& p : mesh.points)
        {
            const float far = std::fabs(p.position.x) + std::fabs(p.position.y) + std::fabs(p.position.z);
            if (!(far < 1e10f) || !std::isfinite(p.across) || !std::isfinite(p.along) || !std::isfinite(p.windWeight))
                return false;
        }
    return true;
}

void MakeCards(const TreeFile& file, Tree& tree)
{
    const std::vector<LeafKind>& kinds = file.leaves.kinds;
    for (std::size_t i = 0; i < kinds.size() && i < 32767; ++i)
    {
        const LeafKind& kind = kinds[i];
        const double size = double{file.general.size} * 10;
        const double width = size * kind.relativeSize.x, height = size * kind.relativeSize.y;
        LeafCard card;
        card.kind = static_cast<std::uint32_t>(i);
        card.left = static_cast<float>(-(1 - kind.middle.x) * width);
        card.right = static_cast<float>(kind.middle.x * width);
        card.bottom = static_cast<float>(-kind.middle.y * height);
        card.top = static_cast<float>((1 - kind.middle.y) * height);
        card.colour = kind.colour;
        if (i < file.texturePlaces.leaves.size())
        {
            // A file counts the height in a texture from below.
            card.picture = file.texturePlaces.leaves[i];
            for (std::size_t c = 1; c < 8; c += 2)
                card.picture.uv[c] = 1 - card.picture.uv[c];
        }
        else
            card.picture.uv = {1, 0, 0, 0, 0, 1, 1, 1}; // The whole picture.
        // The middle counts from the left of the picture, and it must stand on the twig: this card has it to the right.
        TurnPicture(card.picture);
        tree.cards.push_back(card);

        std::swap(card.left, card.right);
        card.left = -card.left;
        card.right = -card.right;
        TurnPicture(card.picture);
        tree.cards.push_back(card);
    }
}

// Spreads the lowest 10 bits, with two empty ones between each.
std::uint32_t Spread(std::uint32_t v)
{
    v = (v | v << 16) & 0x030000ff;
    v = (v | v << 8) & 0x0300f00f;
    v = (v | v << 4) & 0x030c30c3;
    return (v | v << 2) & 0x09249249;
}

// Puts the leaves in such an order that the first so many are spread evenly over the crown, for each level. Leaves that
// are close together in space are close on the curve of Morton as well, so leaving out some of each few on it thins the
// crown evenly. [own]
std::vector<std::size_t> LeafOrder(const TreeFile& file, const std::vector<LeafPlace>& leaves, const Crown& crown,
                                   std::vector<LeafLevel>& levels)
{
    std::vector<std::pair<std::uint32_t, std::size_t>> curve(leaves.size());
    for (std::size_t i = 0; i < leaves.size(); ++i)
    {
        const Place s = crown.Scaled(leaves[i].centre);
        const auto side = [](double v) { return static_cast<std::uint32_t>(std::clamp((v + 1) * 511.5, 0.0, 1023.0)); };
        curve[i] = {Spread(side(s.x)) | Spread(side(s.y)) << 1 | Spread(side(s.z)) << 2, i};
    }
    std::sort(curve.begin(), curve.end());
    std::vector<std::size_t> kept(leaves.size());
    for (std::size_t i = 0; i < kept.size(); ++i)
        kept[i] = curve[i].second;

    if (kept.size() > MOST_SHOWN_LEAVES)
    {
        // Evenly over the crown, as for a coarser level.
        const std::size_t all = kept.size();
        for (std::size_t i = 0; i < MOST_SHOWN_LEAVES; ++i)
            kept[i] = kept[i * all / MOST_SHOWN_LEAVES];
        kept.resize(MOST_SHOWN_LEAVES);
    }

    const std::uint32_t count = std::clamp(file.section9000.leafLevels, 1u, MOST_DETAIL);
    const double part = KEPT_LEAVES * (1 - Part(file.section9000.fewerLeaves));
    std::vector<std::size_t> last; // From the back: what the coarser levels leave out.
    levels.clear();
    for (std::uint32_t level = 0; level < count; ++level)
    {
        if (level > 0)
        {
            std::vector<std::size_t> stay, leave;
            double sum = 0.5;
            for (const std::size_t leaf : kept)
            {
                sum += part;
                (sum >= 1 ? stay : leave).push_back(leaf);
                sum -= std::floor(sum);
            }
            if (stay.empty())
                std::swap(stay, leave); // A crown does not go bare.
            std::sort(leave.begin(), leave.end(), std::greater<>());
            last.insert(last.end(), leave.begin(), leave.end());
            kept = std::move(stay);
        }
        const double scale = 1 + level * std::fmax(0, double{file.section9000.leafGrowth});
        levels.push_back({static_cast<std::uint32_t>(kept.size()), static_cast<float>(std::fmin(scale, 100))});
    }
    std::sort(kept.begin(), kept.end());
    kept.insert(kept.end(), last.rbegin(), last.rend());
    return kept;
}

void MakeLeaves(const TreeFile& file, const Trunk& trunk, const Growth& growth, const Wind& wind, const Crown& crown,
                double dimming, Tree& tree)
{
    const std::size_t pictures = file.leaves.kinds.size();
    for (const std::size_t i : LeafOrder(file, growth.leaves, crown, tree.leafLevels))
    {
        const LeafPlace& place = growth.leaves[i];
        const Stem& branch = growth.branches[place.branch];
        const LeafKind& kind = file.leaves.kinds[place.card / 2];
        Leaf leaf;
        leaf.centre = ToVec3(place.centre);
        // The light falls on a leaf as if it stood straight away from where a branch starts: its own, or one of those
        // that carry it.
        const Stem* from = &branch;
        for (std::uint32_t up = 0; up < file.leaves.lightFrom && from != &trunk.stem; ++up)
            from = from->parent == Stem::NONE ? &trunk.stem : &growth.branches[from->parent];
        const Place out = Unit(place.centre - from->rings.front().centre);
        // How it differs from leaf to leaf is [own], and as much as was measured.
        const Place side = Unit(Cross(out, std::fabs(out.z) < 0.9 ? Place{0, 0, 1} : Place{1, 0, 0}));
        const double most = Part(kind.lightVariation);
        leaf.normal = ToVec3(
            Unit(out + side * (most * (2 * place.first - 1)) + Cross(out, side) * (most * (2 * place.second - 1))));
        leaf.shade = static_cast<float>(
            std::clamp(LeafShade(place.inside, dimming) * (1 + most * (2 * place.second - 1)), 0.0, 1.0));
        leaf.card = static_cast<std::uint16_t>(place.card);
        leaf.windWeight = static_cast<float>(wind.At(branch, place.onBranch));
        leaf.windGroup = branch.windGroup;
        leaf.half = static_cast<std::uint8_t>(pictures <= 3 ? i % 2 : 0);
        tree.leaves.push_back(leaf);
    }
}

void Measure(Tree& tree)
{
    Place least{1e30, 1e30, 1e30}, most{-1e30, -1e30, -1e30}, cardLeast = least, cardMost = most;
    const auto grow = [](Place& low, Place& high, const Place& from, const Place& to)
    {
        low = {std::fmin(low.x, from.x), std::fmin(low.y, from.y), std::fmin(low.z, from.z)};
        high = {std::fmax(high.x, to.x), std::fmax(high.y, to.y), std::fmax(high.z, to.z)};
    };
    for (const MeshPoint& p : tree.branchLevels.front().points)
    {
        const Place at = ToPlace(p.position);
        grow(least, most, at, at);
        grow(cardLeast, cardMost, at, at);
    }
    for (const Leaf& l : tree.leaves)
    {
        // The width along x is that seen from the +y side, where right is toward -x, and the one along y that from +x.
        const LeafCard& card = tree.cards[l.card];
        const Place at = ToPlace(l.centre);
        grow(least, most, at, at);
        grow(cardLeast, cardMost, {at.x - card.right, at.y + card.left, at.z + card.bottom},
             {at.x - card.left, at.y + card.right, at.z + card.top});
    }
    if (tree.branchLevels.front().points.empty() && tree.leaves.empty())
        return;
    tree.least = ToVec3(least);
    tree.most = ToVec3(most);
    tree.height = static_cast<float>(cardMost.z);
    tree.widthX = static_cast<float>(cardMost.x - cardLeast.x);
    tree.widthY = static_cast<float>(cardMost.y - cardLeast.y);
}

std::optional<Tree> Grow(const TreeFile& file, std::uint32_t seed, const GrowSettings& settings, std::string& error)
{
    const std::optional<Trunk> trunk = GrowTrunk(file, seed, error);
    if (!trunk)
        return std::nullopt;
    const Wind wind(file);
    const std::optional<Growth> growth = GrowBranches(file, *trunk, wind, error);
    if (!growth)
        return std::nullopt;

    const auto dimming = [](float wanted, double otherwise) { return wanted >= 0 && wanted <= 1 ? wanted : otherwise; };
    const Crown crown(growth->leaves);
    Tree tree;
    MakeBranches(file, *trunk, *growth, wind, dimming(settings.branchDimming, 0), tree);
    MakeCards(file, tree);
    for (const LeafCard& card : tree.cards)
        if (!(std::fabs(card.left) + std::fabs(card.right) + std::fabs(card.bottom) + std::fabs(card.top) < 1e9f))
        {
            error = "a leaf is too large";
            return std::nullopt;
        }
    MakeLeaves(file, *trunk, *growth, wind, crown,
               file.leaves.darkened != 0 ? dimming(settings.leafDimming, Part(file.leaves.dimming)) : 0, tree);
    if (!GoodNumbers(tree))
    {
        error = "a point of the trunk or of a branch is too far away, or its wind or picture has numbers that are too "
                "large";
        return std::nullopt;
    }
    tree.fade = file.section9000.fade;
    Measure(tree);
    tree.trunkHeight = static_cast<float>(trunk->height);
    tree.trunkWidth = static_cast<float>(trunk->width);
    if (file.collision)
    {
        // As large as the size in the file, with the game's factor of 10. The seed does not change them.
        tree.crown = *file.collision;
        const auto larger = [](Vec3& v) { v = {v.x * 10, v.y * 10, v.z * 10}; };
        for (Ball& b : tree.crown.balls)
        {
            larger(b.centre);
            b.radius *= 10;
        }
        for (Box& b : tree.crown.boxes)
        {
            larger(b.position);
            larger(b.size);
        }
        for (Cylinder& c : tree.crown.cylinders)
        {
            larger(c.position);
            c.radius *= 10;
            c.height *= 10;
        }
    }
    const Ending ending = file.ending.value_or(Ending{1, 1, 0}); // What the game takes without it. [code, seen]
    tree.rock = ending.rock;
    tree.rustle = ending.rustle;
    tree.crownText = file.section19000.crownText;
    return tree;
}
} // namespace

std::optional<Tree> GrowTree(const TreeFile& file, std::uint32_t seed, const GrowSettings& settings,
                             std::string& error) noexcept
{
    error.clear();
    try
    {
        return Grow(file, seed, settings, error);
    }
    catch (const std::exception&) // No memory, or a list that would be longer than any can be.
    {
        error = "out of memory"; // Short enough to need none itself.
        return std::nullopt;
    }
}

Showing LevelsAt(const Tree& tree, float nearness)
{
    Showing s;
    const double near = Part(nearness);
    const auto branchLevels = static_cast<std::uint32_t>(std::max<std::size_t>(tree.branchLevels.size(), 1));
    const auto leafLevels = static_cast<std::uint32_t>(std::max<std::size_t>(tree.leafLevels.size(), 1));
    s.branchLevel = std::min(static_cast<std::uint32_t>((1 - near) * branchLevels), branchLevels - 1);

    // The leaf levels and the distant picture divide the way evenly, and fade around each change.
    const double each = 1.0 / (leafLevels + 1);
    const double fade = std::clamp(double{tree.fade}, 0.001, each / 2);
    const double at = (1 - near) / each;
    // The change that is nearest: 1 is from the finest leaves to the next, and the last one is to the picture.
    const auto change = std::clamp(static_cast<std::uint32_t>(at + 0.5), 1u, leafLevels);
    const double t = std::clamp(((1 - near) - (change * each - fade)) / (2 * fade), 0.0, 1.0);
    // What comes is there fully before the other one starts to go, so the crown never gets thin in between. [own]
    const auto comes = static_cast<float>(std::fmin(1, 2 * t)), stays = static_cast<float>(std::fmin(1, 2 - 2 * t));
    s.leafLevel = change - 1;
    s.leaves = stays;
    if (change < leafLevels)
    {
        s.nextLeafLevel = change;
        s.nextLeaves = comes;
    }
    else
    {
        s.nextLeafLevel = change - 1;
        s.picture = comes;
        s.branches = stays;
    }
    return s;
}
} // namespace septim::trees
