#version 450
// Covers the whole picture with one triangle. It needs no corners from outside: draw 3. It goes well over the edge, so
// that a pixel right on it is in.
layout(location = 0) out vec2 screen;

void main()
{
    screen = vec2(gl_VertexIndex == 1 ? 7.0 : -3.0, gl_VertexIndex == 2 ? 7.0 : -3.0);
    gl_Position = vec4(screen, 0.0, 1.0);
}
