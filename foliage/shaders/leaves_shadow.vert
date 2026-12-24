#version 450
#extension GL_GOOGLE_include_directive : require
// Leaves in a shadow map. Their cards face the light. leaves_shadow.frag is the pixel half.
#include "numbers.glsl"
#include "../../common/shaders/to_screen.glsl"
#include "wind.glsl"
#include "leaf.glsl"

layout(location = 0) out vec2 at;

void main()
{
    at = picturePlace;
    gl_Position = ToScreen(LeafSpot(LeafCorner()));
}
