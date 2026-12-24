#version 450
#extension GL_GOOGLE_include_directive : require
// The pixel half of everything with holes. A pixel that is thrown away writes no depth. There is no colour.
#include "numbers.glsl"

// False: what is above the cut-off stays. True: what is the same as the cut-off, which is rare.
layout(constant_id = 0) const bool ONLY_THE_SAME = false;

layout(set = 1, binding = 0) uniform sampler2D picture;
layout(location = 0) in vec2 at;

void main()
{
    const float alpha = texture(picture, at).a;
    const bool stays = ONLY_THE_SAME ? abs(alpha - cutOff) < 0.5 / 255.0 : alpha > cutOff;
    if (!stays)
        discard;
}
