// Where a program hangs in what it adds itself. This file adds nothing. To add something, give the compiler a folder with an
// openings.glsl of your own before this one. The place is in the space of the thing or the body, where the bones have put it;
// gl_FragCoord is there too. `facing` is the way the surface faces without its bumps, about 1 long.

// Called first of all, before a pixel can be thrown away: here how a number changes to the pixels beside this one can be
// trusted.
void Begin() {}

// The sun's shadow: the share of its light and of its shine that is left. `sun` is all that the answer will make less, before
// the colour of the thing: where it is 0 there is nothing to look up.
float SunLeft(vec3 place, vec3 sun) { return 1.0; }

// The shadow of a lamp, 0 for the first of this draw: the share of its light and of its shine that is left. `light` is what the
// answer will make less.
float LampLeft(int lamp, vec3 place, vec3 light) { return 1.0; }

// The light of the sky by direction, with dark corners, in place of the plain one.
vec3 SkyOn(vec3 facing, vec3 place, vec3 plain) { return plain; }

// Light that comes on top, such as that of lava from below. It takes the colour of the thing.
vec3 MoreLight(vec3 facing, vec3 place) { return vec3(0.0); }

// Called last of all. `sun`: the sun's light on this pixel, after its shadow and without shine; `light`: all light on it,
// without shine. Both before the colour of the thing. An output for them, from location 1 on, is for the program to add.
void End(vec3 sun, vec3 light) {}
