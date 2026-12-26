// The physics of the game takes one step at a time: the gravity of a whole step comes first, then the floor, and what
// comes up again is told at the end of that step. Here a step has two parts. What lands in the first one has only half
// of that gravity yet, and loses the other half on its way up. So it would come up again too slowly, by up to a third.
#include "Inside.h"

namespace septim
{
namespace bodies
{
// Jolt takes the gravity of this part off what lands, and gives back the bounce of what is left. This gives a bounce
// that makes good for both.
void World::Inside::Bounce(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where,
                           JPH::ContactSettings& settingsOf) const
{
    const JPH::Body& body = a.IsStatic() ? b : a;
    const JPH::Body& floor = a.IsStatic() ? a : b;
    if (!floor.IsStatic() || !Mine(body) || !body.IsDynamic() || !(settingsOf.mCombinedRestitution > 0))
        return;
    if (Of(body).pushed) // How that bounces in the game is not known yet, so it stays with Jolt.
        return;
    JPH::Vec3 arm = JPH::Vec3::sZero();
    for (const JPH::Vec3 point : where.mRelativeContactPointsOn1)
        arm += point;
    arm = where.mBaseOffset - body.GetCenterOfMassPosition() +
          arm / static_cast<float>(std::max<size_t>(where.mRelativeContactPointsOn1.size(), 1));
    const JPH::Vec3 away = &body == &a ? -where.mWorldSpaceNormal : where.mWorldSpaceNormal;
    const float comes = -(body.GetLinearVelocity() + body.GetAngularVelocity().Cross(arm)).Dot(away);
    if (comes < LEAST_BOUNCE * settings.unit)
        return;
    const float gains =
        -system.GetGravity().Dot(away) * body.GetMotionProperties()->GetGravityFactor() * (STEP / PARTS);
    if (comes <= 2 * gains) // Nearly all of its speed is from this part: too little to tell it from lying.
        return;
    // In the first part it did not move yet.
    const float later = body.GetCenterOfMassPosition() == Of(body).middle ? gains : 0;
    const float up = settingsOf.mCombinedRestitution * (comes + later) + later;
    settingsOf.mCombinedRestitution = std::max(up / (comes - gains), 0.0f);
}
} // namespace bodies
} // namespace septim
