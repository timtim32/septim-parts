// A corner of a body: the weighted middle of where its four bones put it.
layout(location = 2) in vec3 weights;
layout(location = 3) in uvec4 bones; // Whole numbers from 0.

// The bones of all bodies of a frame, three rows each.
layout(std430, set = 0, binding = 0) readonly buffer BoneRows
{
    vec4 boneRows[];
};

vec3 ByBones(vec3 place)
{
    const vec4 pull = vec4(weights, 1.0 - weights.x - weights.y - weights.z);
    vec4 x = vec4(0.0), y = vec4(0.0), z = vec4(0.0);
    for (int i = 0; i < 4; ++i)
    {
        const uint row = firstBoneRow + 3u * bones[i];
        x += pull[i] * boneRows[row];
        y += pull[i] * boneRows[row + 1u];
        z += pull[i] * boneRows[row + 2u];
    }
    const vec4 from = vec4(place, 1.0);
    return vec3(dot(x, from), dot(y, from), dot(z, from));
}
