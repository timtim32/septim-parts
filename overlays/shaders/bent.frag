#version 450
// The finished picture, bent where bend.frag says so.
layout(set = 1, binding = 0) uniform sampler2D picture; // Smooth.
layout(set = 1, binding = 1) uniform sampler2D shifts;  // As large as what is drawn here.
layout(location = 0) out vec4 colour;

void main()
{
    const ivec2 size = textureSize(shifts, 0);
    const vec2 at = gl_FragCoord.xy / vec2(size);
    const vec4 shift = texelFetch(shifts, ivec2(gl_FragCoord.xy), 0);
    vec2 from = at;
    if (shift.a > 0.0)
    {
        // Only out of what bends as well: otherwise the picture pulls in what stands beside or before it.
        const vec2 there = at + shift.xy;
        const ivec2 pixel = ivec2(floor(there * vec2(size)));
        if (all(greaterThanEqual(pixel, ivec2(0))) && all(lessThan(pixel, size)) && texelFetch(shifts, pixel, 0).a > 0.0)
            from = there;
    }
    colour = textureLod(picture, from, 0.0);
}
