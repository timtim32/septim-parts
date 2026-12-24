// The promise of GLSL that shaders which work out a place in the same way get the same place.
invariant gl_Position;

// Every shape goes through this one function. `precise` keeps a compiler from working it out in another way for another
// shape: where two meshes touch, light would shine through the crack, and a second draw of a thing would miss the first.
vec4 ToScreen(vec3 place)
{
    // toScreen * vec4(place, 1.0), written out: on a Mac many draws take up to half the time by it.
    precise vec4 screen = toScreen[0] * place.x + toScreen[1] * place.y + toScreen[2] * place.z + toScreen[3];
    return screen;
}
