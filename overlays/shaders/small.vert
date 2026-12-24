#version 450
#extension GL_GOOGLE_include_directive : require
// Flames, sparks, smoke, dust, halos and beams of light: one picture and one colour. small.frag is the pixel half.
#include "../../common/shaders/rows.glsl"
#include "small.glsl"
#include "../../common/shaders/to_screen.glsl"

layout(location = 0) in vec3 place;
layout(location = 1) in vec2 picturePlace;
layout(location = 4) in vec3 facing;
layout(location = 7) in vec4 cornerColour;
layout(location = 0) out vec2 at;
layout(location = 1) out vec4 tint;

void main()
{
    gl_Position = ToScreen(place);
    at = picturePlace;
    if (Has(PICTURE_TURNED))
    {
        const vec3 from = vec3(picturePlace, 1.0);
        at = vec2(dot(rows[small + 2u].xyz, from), dot(rows[small + 3u].xyz, from));
    }

    tint = Has(CORNER_COLOURS) ? cornerColour : vec4(1.0);
    if (Has(LIT))
    {
        const vec4 own = rows[small];
        vec3 arrives = vec3(0.0);
        if (light != NONE) // The sky, and the sun by its angle.
            arrives = rows[light].rgb + rows[light + 1u].rgb * max(dot(facing, rows[small + 1u].xyz), 0.0);
        tint = vec4(clamp(own.rgb + tint.rgb * arrives, 0.0, 1.0), Has(CORNER_COLOURS) ? tint.a : own.a);
    }
}
