// Every shape goes through this one function. `precise` keeps a compiler from working it out in another way for another
// shape: where two meshes touch, light would shine through the crack, and a second draw of a thing would miss the first.
vec4 ToScreen(vec3 place)
{
    precise vec4 screen = toScreen * vec4(place, 1.0);
    return screen;
}
