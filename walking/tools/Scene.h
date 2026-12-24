// The scenes of the describing side as bodies of Jolt.
#ifndef SEPTIM_WALKING_TOOLS_SCENE_H
#define SEPTIM_WALKING_TOOLS_SCENE_H

#include "septim/walking/Person.h"

#include <Jolt/Physics/PhysicsSystem.h>

#include <istream>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace scene
{
// Once for the program, before anything else of Jolt.
void StartJolt();

class Scene
{
public:
    // Empty when it is read, and what is wrong otherwise.
    std::string Read(const std::string& file);
    std::string Read(std::istream& in, const std::string& file);
    septim::walking::World World() const;

    // Where a body that moves on its own is now.
    void Place(const std::string& reference, const float place[3], const float turn[4]);

    // Somebody whom others can meet: with Person::BodyForOthers, his feet at `place`.
    JPH::BodyID Add(const JPH::Shape* shape, float height, const septim::walking::Vec& place, bool loose = false);
    void Move(JPH::BodyID body, float height, const septim::walking::Vec& place);
    void Remove(JPH::BodyID body);

    // The height of the water, far down when there is none.
    float Water() const { return water; }

private:
    // Before the system, which uses them.
    std::unique_ptr<JPH::BroadPhaseLayerInterface> layers;
    std::unique_ptr<JPH::ObjectVsBroadPhaseLayerFilter> layerPairs;
    std::unique_ptr<JPH::ObjectLayerPairFilter> pairs;
    std::unique_ptr<JPH::PhysicsSystem> system;
    std::map<std::string, JPH::BodyID> moving;
    float water = -1e9f;
};
} // namespace scene

#endif
