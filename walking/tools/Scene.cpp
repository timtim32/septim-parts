#include "Scene.h"

#include <Jolt/Core/Factory.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/RegisterTypes.h>

#include <fstream>
#include <sstream>

namespace scene
{
namespace
{
constexpr float UNIT = 1.0f / 70.0f;

// Everything in a scene stops him, so one layer will do.
class OneLayer final : public JPH::BroadPhaseLayerInterface
{
public:
    JPH::uint GetNumBroadPhaseLayers() const override { return 1; }
    JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer) const override { return JPH::BroadPhaseLayer(0); }
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
    const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer) const override { return "all"; }
#endif
};

JPH::Quat TurnOf(const float q[4]) { return JPH::Quat(q[0], q[1], q[2], q[3]).Normalized(); }

// Takes `count` numbers off the line.
bool Take(std::istringstream& line, float* to, int count)
{
    for (int i = 0; i < count; ++i)
        if (!(line >> to[i]))
            return false;
    return true;
}

JPH::Vec3 At(const float* p) { return JPH::Vec3(p[0], p[1], p[2]) * UNIT; }

struct Parts
{
    std::string reference;
    bool moves = false;
    JPH::Vec3 place = JPH::Vec3::sZero();
    JPH::Quat turn = JPH::Quat::sIdentity();
    JPH::StaticCompoundShapeSettings shapes; // In the world.
    JPH::TriangleList triangles;
    int count = 0;
};
} // namespace

void StartJolt()
{
    if (JPH::Factory::sInstance != nullptr)
        return; // Once is enough.
    JPH::RegisterDefaultAllocator();
    JPH::Factory::sInstance = new JPH::Factory();
    JPH::RegisterTypes();
}

std::string Scene::Read(const std::string& file)
{
    std::ifstream in(file);
    return in ? Read(in, file) : file + ": cannot be opened";
}

std::string Scene::Read(std::istream& in, const std::string& file)
{
    layers = std::make_unique<OneLayer>();
    layerPairs = std::make_unique<JPH::ObjectVsBroadPhaseLayerFilter>();
    pairs = std::make_unique<JPH::ObjectLayerPairFilter>();
    system = std::make_unique<JPH::PhysicsSystem>();
    system->Init(4096, 0, 1024, 1024, *layers, *layerPairs, *pairs);
    JPH::BodyInterface& bodies = system->GetBodyInterface();

    moving.clear();
    water = -1e9f;
    std::string error;
    Parts now;
    const auto finish = [&]
    {
        if (!now.triangles.empty())
        {
            JPH::MeshShapeSettings mesh(now.triangles);
            const auto made = mesh.Create();
            if (made.HasError())
                error = now.reference + ": " + made.GetError().c_str();
            else
                now.shapes.AddShape(JPH::Vec3::sZero(), JPH::Quat::sIdentity(), made.Get());
            ++now.count;
        }
        if (now.count > 0 && error.empty())
        {
            const auto made = now.shapes.Create();
            if (made.HasError())
                error = now.reference + ": " + made.GetError().c_str();
            else
            {
                // The shapes lie in the world already: back to the place of the body.
                const JPH::Quat back = now.turn.Conjugated();
                JPH::RefConst<JPH::Shape> shape = made.Get();
                if (now.moves)
                {
                    JPH::StaticCompoundShapeSettings moved;
                    moved.AddShape(back * -now.place, back, shape);
                    shape = moved.Create().Get();
                }
                const JPH::BodyID id = bodies.CreateAndAddBody(
                    JPH::BodyCreationSettings(shape, JPH::RVec3(now.place), now.turn,
                                              now.moves ? JPH::EMotionType::Kinematic : JPH::EMotionType::Static, 0),
                    JPH::EActivation::DontActivate);
                if (now.moves)
                    moving[now.reference] = id;
            }
        }
        now = Parts();
    };

    std::string text;
    for (int number = 1; std::getline(in, text) && error.empty(); ++number)
    {
        std::istringstream line(text);
        std::string what, material;
        line >> what;
        if (what == "water")
            line >> water;
        if (what.empty() || what == "water")
            continue;
        const auto add = [&](JPH::Vec3 place, JPH::Quat turn, const JPH::ShapeSettings::ShapeResult& made)
        {
            if (made.HasError())
                error = file + ":" + std::to_string(number) + ": " + made.GetError().c_str();
            else
                now.shapes.AddShape(place, turn, made.Get());
            ++now.count;
        };
        float f[10];
        bool good = true;
        if (what == "body")
        {
            finish();
            std::string how;
            line >> now.reference >> how;
            now.moves = how == "moves";
            if (now.moves)
            {
                // The name of the model may hold spaces, so the seven numbers are taken from the end.
                std::vector<std::string> words;
                for (std::string word; line >> word;)
                    words.push_back(word);
                // A loose thing may come without them: it lies where its shapes are.
                now.moves = words.size() >= 7;
                for (std::size_t i = 0; now.moves && i < 7; ++i)
                    f[i] = std::strtof(words[words.size() - 7 + i].c_str(), nullptr);
                if (now.moves)
                {
                    now.place = At(f);
                    now.turn = TurnOf(f + 3);
                }
            }
        }
        else if (line >> material; what == "box")
        {
            good = Take(line, f, 10);
            if (good)
                add(At(f), TurnOf(f + 6), JPH::BoxShapeSettings(At(f + 3), 0).Create());
        }
        else if (what == "ball")
        {
            good = Take(line, f, 4);
            if (good)
                add(At(f + 1), JPH::Quat::sIdentity(), JPH::SphereShapeSettings(f[0] * UNIT).Create());
        }
        else if (what == "capsule" || what == "cylinder")
        {
            good = Take(line, f, 7);
            if (good)
            {
                const JPH::Vec3 a = At(f + 1), b = At(f + 4);
                const float half = (b - a).Length() / 2, radius = f[0] * UNIT;
                const JPH::Quat turn = JPH::Quat::sFromTo(JPH::Vec3::sAxisY(), b - a);
                add((a + b) / 2, turn,
                    half < 1e-4f        ? JPH::SphereShapeSettings(radius).Create()
                    : what == "capsule" ? JPH::CapsuleShapeSettings(half, radius).Create()
                                        : JPH::CylinderShapeSettings(half, radius, 0).Create());
            }
        }
        else if (what == "hull")
        {
            float round = 0;
            int count = 0;
            good = static_cast<bool>(line >> round >> count) && count > 0 && count < 100000;
            JPH::Array<JPH::Vec3> points;
            for (int i = 0; good && i < count; ++i)
            {
                good = Take(line, f, 3);
                points.push_back(At(f));
            }
            // Jolt keeps its rounding inside; here the hull is a little too small by `round`, at most a tenth of a unit
            // or so.
            if (good)
                add(JPH::Vec3::sZero(), JPH::Quat::sIdentity(), JPH::ConvexHullShapeSettings(points, 0).Create());
        }
        else if (what == "triangle" || what == "ground")
        {
            good = Take(line, f, 9);
            now.triangles.push_back(JPH::Triangle(At(f), At(f + 3), At(f + 6)));
        }
        else
            good = false;
        if (!good && error.empty())
            error = file + ":" + std::to_string(number) + ": cannot be read";
    }
    if (error.empty())
        finish();
    system->OptimizeBroadPhase();
    return error;
}

septim::walking::World Scene::World() const
{
    septim::walking::World world;
    world.query = &system->GetNarrowPhaseQueryNoLock();
    world.bodies = &system->GetBodyLockInterfaceNoLock();
    world.unit = UNIT;
    return world;
}

void Scene::Place(const std::string& reference, const float place[3], const float turn[4])
{
    const auto found = moving.find(reference);
    if (found != moving.end())
        system->GetBodyInterface().SetPositionAndRotation(found->second, JPH::RVec3(At(place)), TurnOf(turn),
                                                          JPH::EActivation::DontActivate);
}

JPH::BodyID Scene::Add(const JPH::Shape* shape, float height, const septim::walking::Vec& place, bool loose)
{
    const float at[3] = {place.x, place.y, place.z + height / 2};
    return system->GetBodyInterface().CreateAndAddBody(
        JPH::BodyCreationSettings(shape, JPH::RVec3(At(at)), JPH::Quat::sIdentity(),
                                  loose ? JPH::EMotionType::Dynamic : JPH::EMotionType::Kinematic, 0),
        JPH::EActivation::DontActivate);
}

void Scene::Move(JPH::BodyID body, float height, const septim::walking::Vec& place)
{
    const float at[3] = {place.x, place.y, place.z + height / 2};
    system->GetBodyInterface().SetPosition(body, JPH::RVec3(At(at)), JPH::EActivation::DontActivate);
}

void Scene::Remove(JPH::BodyID body)
{
    system->GetBodyInterface().RemoveBody(body);
    system->GetBodyInterface().DestroyBody(body);
}
} // namespace scene
