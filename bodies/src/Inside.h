// What a world is made of: that of Jolt, and what this part keeps beside it.
#ifndef SEPTIM_BODIES_INSIDE_H
#define SEPTIM_BODIES_INSIDE_H

#include "septim/bodies/World.h"

#include "Convert.h"

#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/NarrowPhaseQuery.h>
#include <Jolt/Physics/PhysicsSystem.h>

#include <algorithm>
#include <cmath>

namespace septim
{
namespace bodies
{
constexpr int PARTS = 2;             // Of a step. With whole steps thin floors do not hold what falls fast.
constexpr float SPINS_OVER = 3;      // Things pass the top spin of their file in today's game, up to this many times.
constexpr float LEAST_BOUNCE = 0.2f; // Metres a second: what comes down slower does not come up again.
constexpr float SLACK = 0.001f;      // Metres that things may stay in each other. With 0.005 a high stack slides apart.
constexpr JPH::uint ROUNDS = 20;     // Of the solver. With the 10 of Jolt a stack of ten things wanders and falls.
constexpr float LIES_ON = 1.0f;      // Game units: what is this close to a body lies on it.
constexpr float LARGEST = 1e7f;      // Game units: no place in any game.

constexpr JPH::ObjectLayer STILL = 0, MOVES = 1;

class Layers final : public JPH::BroadPhaseLayerInterface
{
public:
    JPH::uint GetNumBroadPhaseLayers() const override { return 2; }
    JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer layer) const override
    {
        return JPH::BroadPhaseLayer(static_cast<JPH::BroadPhaseLayer::Type>(layer));
    }
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
    const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer layer) const override
    {
        return layer == JPH::BroadPhaseLayer(0) ? "still" : "moves";
    }
#endif
};

// What never moves does not look for what never moves.
class LayerPairs final : public JPH::ObjectVsBroadPhaseLayerFilter
{
public:
    bool ShouldCollide(JPH::ObjectLayer one, JPH::BroadPhaseLayer other) const override
    {
        return one == MOVES || other == JPH::BroadPhaseLayer(MOVES);
    }
};

class Pairs final : public JPH::ObjectLayerPairFilter
{
public:
    bool ShouldCollide(JPH::ObjectLayer one, JPH::ObjectLayer other) const override
    {
        return one == MOVES || other == MOVES;
    }
};

class OnlyLoose final : public JPH::BodyFilter
{
public:
    explicit OnlyLoose(JPH::BodyID itself) : body(itself) {}
    bool ShouldCollide(const JPH::BodyID& other) const override { return other != body; }
    bool ShouldCollideLocked(const JPH::Body& other) const override { return other.IsDynamic(); }

private:
    JPH::BodyID body;
};

// The geometric mean, so that something without bounce does not bounce on a floor that has some.
inline float Combine(float one, float other) { return std::sqrt(std::max(one, 0.0f) * std::max(other, 0.0f)); }

inline bool Sane(const Vec& v)
{
    return Finite(v) && std::max({std::abs(v.x), std::abs(v.y), std::abs(v.z)}) <= LARGEST;
}
inline bool Sane(const Place& p) { return Sane(p.at) && Finite(p.turn); }
inline bool Size(float value) { return std::isfinite(value) && value >= 0; }

inline JPH::BodyID Id(BodyId body) { return JPH::BodyID(body.value); }
inline BodyId Id(JPH::BodyID body) { return {body.GetIndexAndSequenceNumber()}; }

struct World::Inside
{
    // What is kept beside each body, at its index.
    struct Kept
    {
        // The step before the last one.
        JPH::Vec3 middle = JPH::Vec3::sZero();
        JPH::Quat turn = JPH::Quat::sIdentity();
        // Where it began to lie still, and for how long it did.
        JPH::Vec3 restMiddle = JPH::Vec3::sZero();
        JPH::Quat restTurn = JPH::Quat::sIdentity();
        float restFor = 0;
        Rest rest;
        float reach = 0;        // From its middle to its furthest corner, in metres.
        std::uint32_t step = 0; // The last one that told of it.
    };

    explicit Inside(const Settings& its) : settings(its), temporary(16 * 1024 * 1024), alone(JPH::cMaxPhysicsJobs)
    {
        system.Init(its.mostBodies, 0, its.mostPairs, its.mostTouches, layers, layerPairs, pairs);
        system.SetGravity(To(its.gravity, its.unit));
        system.SetCombineFriction([](const JPH::Body& a, const JPH::SubShapeID&, const JPH::Body& b,
                                     const JPH::SubShapeID&) { return Combine(a.GetFriction(), b.GetFriction()); });
        system.SetCombineRestitution(
            [](const JPH::Body& a, const JPH::SubShapeID&, const JPH::Body& b, const JPH::SubShapeID&)
            { return Combine(a.GetRestitution(), b.GetRestitution()); });
        JPH::PhysicsSettings physics;
        physics.mMinVelocityForRestitution = LEAST_BOUNCE;
        physics.mNumVelocitySteps = ROUNDS;
        physics.mPenetrationSlop = SLACK;
        // This part says itself what lies still, for each body in its own time, and holds back the timer of Jolt until
        // then. Jolt adds only that what touches falls asleep together.
        physics.mTimeBeforeSleep = STEP;
        physics.mPointVelocitySleepThreshold = 1000;
        system.SetPhysicsSettings(physics);
        kept.resize(its.mostBodies);
    }

    Settings settings;
    Layers layers;
    LayerPairs layerPairs;
    Pairs pairs;
    JPH::TempAllocatorImplWithMallocFallback temporary;
    JPH::JobSystemSingleThreaded alone;
    JPH::PhysicsSystem system;
    std::vector<Kept> kept;
    std::vector<JPH::BodyID> movedLast, awakeBefore; // The last step.
    std::uint32_t steps = 0;

    JPH::Body* Find(BodyId body) const
    {
        return body ? system.GetBodyLockInterfaceNoLock().TryGetBody(Id(body)) : nullptr;
    }
    JPH::Body* Find(JPH::BodyID body) const { return system.GetBodyLockInterfaceNoLock().TryGetBody(body); }
    JPH::BodyInterface& Bodies() { return system.GetBodyInterfaceNoLock(); }
    Kept& Of(const JPH::Body& body) { return kept[body.GetID().GetIndex()]; }
    const Kept& Of(const JPH::Body& body) const { return kept[body.GetID().GetIndex()]; }

    static void Settle(Kept& its, const JPH::Body& body)
    {
        its.restMiddle = body.GetCenterOfMassPosition();
        its.restTurn = body.GetRotation();
        its.restFor = 0;
    }

    static void Remember(Kept& its, const JPH::Body& body)
    {
        its.middle = body.GetCenterOfMassPosition();
        its.turn = body.GetRotation();
    }

    // Once a step for each body that is awake.
    void Rests(JPH::Body& body)
    {
        Kept& its = Of(body);
        const float turned = 2 * (its.restTurn.Conjugated() * body.GetRotation()).GetXYZ().Length();
        const float way = (body.GetCenterOfMassPosition() - its.restMiddle).Length() + turned * its.reach;
        if (way > its.rest.way * settings.unit)
            Settle(its, body);
        its.restFor += STEP;
        if (its.restFor < its.rest.seconds)
            body.ResetSleepTimer();
    }

    State Tell(const JPH::Body& body) const
    {
        State state;
        state.body = Id(body.GetID());
        state.user = body.GetUserData();
        state.place = {From(body.GetPosition(), settings.unit), From(body.GetRotation())};
        if (!body.IsStatic())
        {
            state.speed = From(body.GetLinearVelocity(), settings.unit);
            state.spin = From(body.GetAngularVelocity());
        }
        state.awake = body.IsActive();
        return state;
    }

    // Everything loose that lies on the body, or against it.
    void WakeOthers(const JPH::Body& body)
    {
        JPH::CollideShapeSettings close;
        close.mMaxSeparationDistance = LIES_ON * settings.unit;
        close.mBackFaceMode = JPH::EBackFaceMode::CollideWithBackFaces;
        JPH::AllHitCollisionCollector<JPH::CollideShapeCollector> found;
        system.GetNarrowPhaseQueryNoLock().CollideShape(
            body.GetShape(), JPH::Vec3::sOne(), body.GetCenterOfMassTransform(), close, body.GetPosition(), found,
            JPH::SpecifiedBroadPhaseLayerFilter(JPH::BroadPhaseLayer(MOVES)), JPH::SpecifiedObjectLayerFilter(MOVES),
            OnlyLoose(body.GetID()));
        for (const JPH::CollideShapeResult& hit : found.mHits)
            WakeIt(*Find(hit.mBodyID2));
    }

    void WakeIt(JPH::Body& body)
    {
        if (!body.IsActive())
            Settle(Of(body), body);
        Bodies().ActivateBody(body.GetID());
    }
};
} // namespace bodies
} // namespace septim

#endif
