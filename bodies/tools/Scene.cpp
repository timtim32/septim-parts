#include "Scene.h"

#include <algorithm>
#include <cmath>
#include <sstream>

using namespace septim::bodies;

namespace scene
{
namespace
{
bool Take(std::istringstream& line, float* to, int count)
{
    for (int i = 0; i < count; ++i)
        if (!(line >> to[i]))
            return false;
    return true;
}

Vec Long(const float* f) { return {f[0] * FILE_UNIT, f[1] * FILE_UNIT, f[2] * FILE_UNIT}; }

// From three columns.
Turn TurnOf(const float* c)
{
    const float xx = c[0], yx = c[1], zx = c[2], xy = c[3], yy = c[4], zy = c[5], xz = c[6], yz = c[7], zz = c[8];
    // The largest of the four first, so that nothing is divided by almost nothing.
    const float w = 1 + xx + yy + zz, x = 1 + xx - yy - zz, y = 1 - xx + yy - zz, z = 1 - xx - yy + zz;
    if (w >= x && w >= y && w >= z)
        return {zy - yz, xz - zx, yx - xy, w};
    if (x >= y && x >= z)
        return {x, yx + xy, xz + zx, zy - yz};
    if (y >= z)
        return {yx + xy, y, zy + yz, xz - zx};
    return {xz + zx, zy + yz, z, yx - xy};
}
} // namespace

std::string Read(std::istream& in, Scene& scene)
{
    std::string text;
    for (int number = 1; std::getline(in, text); ++number)
    {
        std::istringstream line(text);
        std::string what;
        line >> what;
        if (what.empty() || what[0] == '#' || what == "gravity")
            continue;
        const std::string where = "line " + std::to_string(number) + ": ";
        float f[24];
        if (what == "body")
        {
            Item item;
            std::string skipped;
            int awake = 0;
            line >> skipped >> item.reference >> item.name >> item.recorded >> skipped >> skipped >> item.layer >>
                awake;
            if (!Take(line, f, 12))
                return where + "a body without a place";
            item.body.place = {Long(f + 9), TurnOf(f)};
            item.body.awake = awake != 0;
            scene.items.push_back(item);
            continue;
        }
        if (what == "soft") // How soft is not used: see compare.py.
            line >> f[0] >> f[1] >> what;
        if (what == "joint")
        {
            Scene::Tie tie;
            std::string kind;
            line >> tie.one >> tie.other >> kind;
            Joint& joint = tie.joint;
            if ((kind != "ragdoll" && kind != "hinge") || tie.one < 0)
            {
                ++scene.left;
                continue;
            }
            if (!Take(line, f, 24))
                return where + "a joint has 24 numbers";
            const auto way = [&](int at) { return Vec{f[at], f[at + 1], f[at + 2]}; };
            joint.its = {Long(f), way(3), way(6)};
            if (kind == "ragdoll")
            {
                joint.kind = Joint::Kind::Limb;
                joint.others = {Long(f + 9), way(12), way(15)};
                joint.cone = f[18];
                joint.leanLow = f[19];
                joint.leanHigh = f[20];
                joint.low = f[21];
                joint.high = f[22];
            }
            else
            {
                joint.kind = Joint::Kind::Hinge;
                joint.its.across = way(9);
                joint.others = {Long(f + 12), way(15), way(18)};
                joint.low = f[21];
                joint.high = f[22];
            }
            joint.friction = f[23] * FILE_UNIT * FILE_UNIT;
            scene.ties.push_back(tie);
            continue;
        }
        if (what == "apart")
        {
            int one = 0, other = 0;
            line >> one >> other;
            scene.apart.insert(std::minmax(one, other));
            continue;
        }
        if (what == "water")
        {
            ++scene.left;
            continue;
        }
        if (what == "hold")
        {
            Hold hold;
            line >> hold.step >> hold.reference;
            if (!Take(line, f, 6))
                return where + "a hold without its two points";
            hold.to = Long(f);
            hold.point = Long(f + 3);
            scene.holds.push_back(hold);
            continue;
        }
        if (scene.items.empty())
            return where + "nothing before the first body can have it";
        Item& item = scene.items.back();
        Body& body = item.body;
        if (what == "still")
        {
            if (!Take(line, f, 2))
                return where + "friction and bounce";
            body.friction = f[0];
            body.bounce = f[1];
        }
        else if (what == "weight")
        {
            if (!Take(line, f, 20 + 3))
                return where + "a weight has 23 numbers";
            body.weight = f[0];
            body.friction = f[1];
            body.bounce = f[2];
            body.damping = f[3];
            body.spinDamping = f[4];
            body.topSpeed = f[5] * FILE_UNIT;
            body.topSpin = f[6];
            body.middle = Long(f + 8);
            for (int i = 0; i < 9; ++i)
                body.inertia[i] = f[11 + i] * FILE_UNIT * FILE_UNIT;
            body.speed = Long(f + 20);
            if (!Take(line, f, 3))
                return where + "a weight without a spin";
            body.spin = {f[0], f[1], f[2]};
        }
        else if (what == "triangle")
        {
            if (!Take(line, f, 11))
                return where + "a triangle has three corners";
            // All triangles of a body are one piece.
            if (item.pieces.empty() || item.pieces.back().kind != Piece::Kind::Mesh)
            {
                item.pieces.emplace_back();
                item.pieces.back().kind = Piece::Kind::Mesh;
                item.pieces.back().rounding = f[1] * FILE_UNIT;
            }
            Piece& mesh = item.pieces.back();
            for (int corner = 0; corner < 3; ++corner)
            {
                mesh.corners.push_back(static_cast<std::uint32_t>(mesh.points.size()));
                mesh.points.push_back(Long(f + 2 + corner * 3));
            }
            mesh.materials.push_back(static_cast<std::uint32_t>(f[0]));
        }
        else
        {
            Piece piece;
            if (!Take(line, f, 14))
                return where + "a shape without a place";
            piece.material = static_cast<std::uint32_t>(f[0]);
            const float rounding = f[1] * FILE_UNIT;
            piece.place = {Long(f + 11), TurnOf(f + 2)};
            if (what == "box")
            {
                piece.kind = Piece::Kind::Box;
                piece.rounding = rounding;
                if (!Take(line, f, 3))
                    return where + "a box without a size";
                piece.half = Long(f);
            }
            else if (what == "capsule")
            {
                piece.kind = Piece::Kind::Capsule;
                piece.radius = rounding;
                if (!Take(line, f, 6))
                    return where + "a capsule without ends";
                piece.ends[0] = Long(f);
                piece.ends[1] = Long(f + 3);
            }
            else if (what == "sphere")
            {
                piece.kind = Piece::Kind::Sphere;
                piece.radius = rounding;
            }
            else if (what == "hull")
            {
                piece.kind = Piece::Kind::Hull;
                piece.rounding = rounding;
                int count = 0;
                line >> count;
                for (int i = 0; i < count; ++i)
                {
                    if (!Take(line, f, 3))
                        return where + "a hull with too few corners";
                    piece.points.push_back(Long(f));
                }
            }
            else
                return where + "unknown: " + what;
            item.pieces.push_back(piece);
        }
    }
    return "";
}

std::string Fill(World& world, Scene& scene, std::vector<BodyId>& all)
{
    for (const Scene::Tie& tie : scene.ties)
        if (std::max(tie.one, tie.other) >= static_cast<int>(scene.items.size()))
            return "a joint to a body that is not there";
    std::string wrong;
    all.assign(scene.items.size(), BodyId());
    for (size_t i = 0; i < scene.items.size(); ++i)
    {
        Item& item = scene.items[i];
        if (item.pieces.empty())
            continue;
        item.body.shape =
            Shape::Make(item.pieces, item.body.weight > 0 ? Shape::For::Loose : Shape::For::Still, &wrong);
        item.body.user = i;
        if (item.layer == DEAD)
        {
            item.body.awake = item.body.awake || item.recorded; // The scenes say that all limbs sleep; the ways do not.
            item.body.rounds = 4;
            item.body.rest.seconds = 0.5f;
            item.body.rest.way = 3; // Limbs stir a little for long.
        }
        all[i] = item.body.shape ? world.Add(item.body, &wrong) : BodyId();
        if (!all[i])
            return item.reference + " " + item.name + ": " + wrong;
    }
    for (Scene::Tie& tie : scene.ties)
    {
        tie.joint.one = all[static_cast<size_t>(tie.one)];
        tie.joint.other = tie.other >= 0 ? all[static_cast<size_t>(tie.other)] : BodyId();
        const bool still = scene.items[static_cast<size_t>(tie.one)].body.weight <= 0 &&
                           (tie.other < 0 || scene.items[static_cast<size_t>(tie.other)].body.weight <= 0);
        if (!still && !world.AddJoint(tie.joint, &wrong))
            return "a joint: " + wrong;
    }
    return "";
}
} // namespace scene
