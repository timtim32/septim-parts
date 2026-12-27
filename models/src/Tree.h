// What several files of this part need: a little arithmetic, and the way through the tree of a model.
#ifndef SEPTIM_MODELS_SRC_TREE_H
#define SEPTIM_MODELS_SRC_TREE_H

#include "septim/models/Model.h"

#include <cmath>
#include <vector>

namespace septim::models
{
inline Vec3 operator+(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(const Vec3& a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 Cross(const Vec3& a, const Vec3& b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
// Nothing stays nothing.
inline Vec3 OneLong(const Vec3& a)
{
    const float squared = Dot(a, a);
    return squared > 0 ? a * (1 / std::sqrt(squared)) : Vec3();
}

inline Vec3 Turned(const Mat3& a, const Vec3& p)
{
    return {a.m[0] * p.x + a.m[1] * p.y + a.m[2] * p.z, a.m[3] * p.x + a.m[4] * p.y + a.m[5] * p.z,
            a.m[6] * p.x + a.m[7] * p.y + a.m[8] * p.z};
}
inline Mat3 Times(const Mat3& a, const Mat3& b)
{
    Mat3 t;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k)
                t.m[3 * i + j] += a.m[3 * i + k] * b.m[3 * k + j];
    return t;
}

inline Transform Unmoved()
{
    Transform t;
    t.rotation.m[0] = t.rotation.m[4] = t.rotation.m[8] = 1;
    return t;
}

// b hangs under a.
inline Transform Under(const Transform& a, const Placed& b)
{
    return {Times(a.rotation, b.rotation), a.translation + Turned(a.rotation, b.translation) * a.scale,
            a.scale * b.scale};
}

// Calls f(placed, where it stands, state) for everything in the tree, from the top down. Each gets a copy of the state
// that the node above it left, and may change it. When f gives false, what hangs under it is left out. A model never
// holds a ring, but it can be a chain as long as the file: so no recursion.
template <class State, class F> void WalkTree(const Model& model, F f)
{
    struct Step
    {
        const Placed* placed;
        Transform above;
        State state;
    };
    std::vector<Step> steps;
    for (std::size_t i = model.roots.size(); i-- > 0;)
        if (const Placed* root = model.Get<Placed>(model.roots[i]))
            steps.push_back({root, Unmoved(), {}});
    while (!steps.empty())
    {
        Step step = steps.back();
        steps.pop_back();
        const Transform place = Under(step.above, *step.placed);
        if (!f(*step.placed, place, step.state))
            continue;
        if (const Node* node = As<Node>(step.placed))
            for (std::size_t i = node->children.size(); i-- > 0;)
                if (const Placed* child = model.Get(node->children[i]))
                    steps.push_back({child, place, step.state});
    }
}
} // namespace septim::models

#endif
