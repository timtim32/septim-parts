// The rounding of triangles. Those of Jolt have none, so each touch with one is moved out here before Jolt hears of it.
#ifndef SEPTIM_BODIES_ROUNDING_H
#define SEPTIM_BODIES_ROUNDING_H

#include "Convert.h"

#include <Jolt/Physics/Collision/CollideShape.h>

namespace septim
{
namespace bodies
{
// Hands on what touches the second shape, which is `grown` times as large as it was made. What is still further than
// `within` from the rounding does not count.
class Rounding final : public JPH::CollideShapeCollector
{
public:
    Rounding(JPH::CollideShapeCollector& after, const JPH::Shape& second, float grown, float within)
        : JPH::CollideShapeCollector(after), next(after), shape(second), size(grown), reach(within)
    {
    }

    void AddHit(const JPH::CollideShapeResult& bare) override
    {
        const float rounding = static_cast<const Material*>(shape.GetMaterial(bare.mSubShapeID2))->rounding * size;
        if (bare.mPenetrationDepth + rounding < -reach)
            return;
        JPH::CollideShapeResult hit = bare;
        const JPH::Vec3 out = -rounding * bare.mPenetrationAxis.NormalizedOr(JPH::Vec3::sZero());
        hit.mPenetrationDepth += rounding;
        hit.mContactPointOn2 += out;
        for (JPH::Vec3& corner : hit.mShape2Face)
            corner += out;
        next.SetContext(GetContext());
        next.AddHit(hit);
        UpdateEarlyOutFraction(next.GetEarlyOutFraction());
    }

private:
    JPH::CollideShapeCollector& next;
    const JPH::Shape& shape;
    const float size, reach;
};
} // namespace bodies
} // namespace septim

#endif
