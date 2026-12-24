// A corner of a body: the weighted middle of where its four bones put it. The three rows of that middle matrix; each bone has
// three rows of its own, from row `first` on.
#include "rows.glsl"
layout(location = 2) in vec3 weights;
layout(location = 3) in uvec4 bones; // Whole numbers from 0.

struct Pose
{
    vec4 x, y, z;
};

Pose PoseOf(uint first)
{
    // `precise`, as in ToScreen.
    precise const vec4 pull = vec4(weights, 1.0 - weights.x - weights.y - weights.z);
    precise Pose pose = Pose(vec4(0.0), vec4(0.0), vec4(0.0));
    for (int i = 0; i < 4; ++i)
    {
        const uint row = first + 3u * bones[i];
        pose.x += pull[i] * rows[row];
        pose.y += pull[i] * rows[row + 1u];
        pose.z += pull[i] * rows[row + 2u];
    }
    return pose;
}

vec3 PlaceIn(Pose pose, vec3 place)
{
    const vec4 from = vec4(place, 1.0);
    precise const vec3 to = vec3(dot(pose.x, from), dot(pose.y, from), dot(pose.z, from));
    return to;
}

vec3 WayIn(Pose pose, vec3 way) { return vec3(dot(pose.x.xyz, way), dot(pose.y.xyz, way), dot(pose.z.xyz, way)); }
