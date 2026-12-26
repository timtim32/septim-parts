// Things for the tests, and a mover that does what a test says.
#ifndef SEPTIM_SCENE_TESTS_MADE_H
#define SEPTIM_SCENE_TESTS_MADE_H

#include "septim/scene/Thing.h"

#include <cstring>
#include <functional>

using namespace septim::scene;
using septim::core::Identity;
using septim::core::Point3;

inline Placement At(float x, float y = 0, float z = 0, float size = 1) { return {Identity(), {x, y, z}, size}; }

template <typename T> bool SameBits(const T& a, const T& b) { return std::memcmp(&a, &b, sizeof(T)) == 0; }

inline Held<Thing> Shape(const Placement& place, float radius)
{
    Held<Thing> r = Thing::Make();
    r->SetPlace(place);
    r->SetBall({{0, 0, 0}, radius});
    return r;
}

// Does what the test says.
struct Told final : Mover
{
    std::function<bool(const Thing&, const Pass&)> leavesOut;
    std::function<bool(Thing&, const Pass&)> move, placed;
    bool asksAlways = false;
    bool LeavesOut(const Thing& t, const Pass& p) noexcept override { return leavesOut && leavesOut(t, p); }
    bool Move(Thing& t, const Pass& p) noexcept override { return move && move(t, p); }
    bool Placed(Thing& t, const Pass& p) noexcept override { return placed && placed(t, p); }
    bool AsksAlways() const noexcept override { return asksAlways; }
    Held<Mover> Copy() const override { return {}; }
};
inline Told& Tell(Thing& thing)
{
    Held<Told> r(new Told());
    thing.Add(r);
    return *r;
}

#endif
