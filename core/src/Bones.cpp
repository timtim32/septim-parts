#include "septim/core/Bones.h"

#include <cstring>

namespace septim
{
namespace core
{
namespace
{
bool IsPlain(float v) { return std::fabs(v) <= LARGEST; } // Not endless, and a number.
bool IsPlain(const Point3& p) { return IsPlain(p.x) && IsPlain(p.y) && IsPlain(p.z); }

// What is endless or no number stays no number when it is added to others and multiplied by 0. Everything else becomes
// 0, so one comparison at the end answers for all. A number that is no number is not 0 either.
float SumOf(const Point3& p) { return p.x + p.y + p.z; }
float SumOf(const BoneRows& rows)
{
    float sum = 0;
    for (const auto& row : rows.m)
        for (const float v : row)
            sum += v;
    return sum;
}

constexpr float NO_ROWS[12] = {};

struct Pulls
{
    float by[4];
};
// In the order of the sum in common/shaders/bones.glsl.
Pulls PullsOf(const float* weights)
{
    return {{weights[0], weights[1], weights[2], 1 - weights[0] - weights[1] - weights[2]}};
}

// By three rows of four numbers, without the move.
Point3 Turned(const float (&m)[12], const Point3& p)
{
    return {m[0] * p.x + m[1] * p.y + m[2] * p.z, m[4] * p.x + m[5] * p.y + m[6] * p.z,
            m[8] * p.x + m[9] * p.y + m[10] * p.z};
}
} // namespace

const char* RowsOfBones(const BodyBones& body, const Placement& into, const std::uint16_t* list, std::uint32_t count,
                        BoneRows* out, std::size_t room) noexcept
{
    if (count == 0)
        return nullptr;
    if (count > MOST_PIECE_BONES)
        return "the piece has more bones than one draw can take";
    if (!body.stands || !body.fixed || !list || !out)
        return "a list is missing";
    if (body.fixedCount < body.bones)
        return "the body has fewer fixed placements than bones";
    if (room < count)
        return "there is no room for the rows of all bones";
    const float back = 1 / into.size;
    if (!IsPlain(back) || !IsPlain(into.size) || !IsPlain(into.move))
        return "the asked space has no size, or a number that is endless or none";

    // The way back of the asked space, without its move. To draw it has no turn, and then half of the work falls away.
    const Matrix toSpace = Transpose(into.turn) * back;
    const bool turned = into.turn != Identity();

    // First here and then all at once to `out`: so nothing is written when the last bone is wrong, and memory of the
    // card is written once, in rising order.
    BoneRows rows[MOST_PIECE_BONES];
    float wrong = 0;
    for (std::uint32_t i = 0; i < count; ++i)
    {
        if (list[i] >= body.bones)
            return "the piece has a bone that the body does not have";
        const Placement &bone = body.stands[list[i]], &fixed = body.fixed[list[i]];
        const Matrix turn = turned ? toSpace * bone.turn : bone.turn;
        const float size = turned ? bone.size : bone.size * back;
        // Both moves are large and near each other, so the origin goes off before anything small is added.
        const Point3 off = bone.move - into.move, begin = turned ? toSpace * off : off * back;
        const float begins[3] = {begin.x, begin.y, begin.z};
        const auto& f = fixed.turn.m;
        for (int r = 0; r < 3; ++r)
        {
            const float x = turn.m[r][0] * size, y = turn.m[r][1] * size, z = turn.m[r][2] * size;
            float* const row = rows[i].m[r];
            const float ofX = (x * f[0][0] + y * f[1][0] + z * f[2][0]) * fixed.size;
            const float ofY = (x * f[0][1] + y * f[1][1] + z * f[2][1]) * fixed.size;
            const float ofZ = (x * f[0][2] + y * f[1][2] + z * f[2][2]) * fixed.size;
            const float move = begins[r] + (x * fixed.move.x + y * fixed.move.y + z * fixed.move.z);
            row[0] = ofX;
            row[1] = ofY;
            row[2] = ofZ;
            row[3] = move;
            wrong += (ofX + ofY + (ofZ + move)) * 0; // Every number that went in is in one of these.
        }
    }
    if (wrong != 0)
        return "a placement has a number that is endless or none, or is too large";
    std::memcpy(out, rows, count * sizeof(BoneRows));
    return nullptr;
}

const char* CarryCorners(const BoneRows* rows, std::uint32_t rowCount, const Skin& skin, const std::uint16_t* which,
                         std::uint32_t count, Point3* places, Point3* facings, std::size_t room) noexcept
{
    if (!which)
        count = skin.corners;
    if (count == 0)
        return nullptr;
    if (count > MOST_CORNERS || skin.corners > MOST_CORNERS)
        return "there are more corners than a mesh can have";
    if (rowCount > MOST_PIECE_BONES)
        return "the piece has more bones than one draw can take";
    if ((!rows && rowCount > 0) || !skin.places || !skin.weights || !skin.bones || !places)
        return "a list is missing";
    if (facings && !skin.facings)
        return "facings are asked of a mesh that has none";
    if (skin.weightsWidth != 3 && skin.weightsWidth != 4)
        return "a corner must have 3 or 4 weights";
    if (room < count)
        return "there is no room for all corners";
    for (std::uint32_t b = 0; b < rowCount; ++b)
        if (SumOf(rows[b]) * 0 != 0)
            return "the rows of a bone have a number that is endless or none, or is too large";

    // Everything is looked at before anything is written.
    float wrong = 0;
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const std::uint32_t corner = which ? which[i] : i;
        if (corner >= skin.corners)
            return "a corner is asked that the piece does not have";
        const std::uint32_t at = skin.inMesh ? skin.inMesh[corner] : corner;
        if (at >= skin.meshCorners)
            return "the piece has a corner that the mesh does not have";
        const Pulls pulls = PullsOf(skin.weights + std::size_t{corner} * skin.weightsWidth);
        wrong += (pulls.by[3] + SumOf(skin.places[at]) + (facings ? SumOf(skin.facings[at]) : 0)) * 0;
        const std::uint8_t* const bones = skin.bones + std::size_t{corner} * 4;
        for (int k = 0; k < 4; ++k)
            if (pulls.by[k] != 0 && bones[k] >= rowCount)
                return "a corner goes along with a bone that the piece does not have";
    }
    if (wrong != 0)
        return "a corner has a number that is endless or none, or is too large";

    for (std::uint32_t i = 0; i < count; ++i)
    {
        const std::uint32_t corner = which ? which[i] : i;
        const std::uint32_t at = skin.inMesh ? skin.inMesh[corner] : corner;
        const Pulls pulls = PullsOf(skin.weights + std::size_t{corner} * skin.weightsWidth);
        const std::uint8_t* const bones = skin.bones + std::size_t{corner} * 4;
        const float* from[4];
        for (int k = 0; k < 4; ++k) // Where the pull is 0 the bone number may point nowhere.
            from[k] = pulls.by[k] == 0 ? NO_ROWS : &rows[bones[k]].m[0][0];
        float pose[12];
        for (int n = 0; n < 12; ++n)
            pose[n] = pulls.by[0] * from[0][n] + pulls.by[1] * from[1][n] + pulls.by[2] * from[2][n] +
                      pulls.by[3] * from[3][n];
        places[i] = Turned(pose, skin.places[at]) + Point3{pose[3], pose[7], pose[11]};
        if (facings)
        {
            facings[i] = Turned(pose, skin.facings[at]);
            Normalize(facings[i]); // Zeros when it is too short.
        }
    }
    return nullptr;
}
} // namespace core
} // namespace septim
