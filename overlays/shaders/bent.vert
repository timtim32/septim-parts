#version 450
// One triangle over the whole picture, without a mesh: draw three corners. bent.frag is the pixel half.
void main()
{
    gl_Position = vec4(gl_VertexIndex == 1 ? 3.0 : -1.0, gl_VertexIndex == 2 ? 3.0 : -1.0, 0.0, 1.0);
}
