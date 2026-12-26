// Where a program hangs in what it adds itself to the ground and the far ground. This file adds nothing. To add something, give the compiler a
// folder with an openings.glsl of your own before this one. Each is asked once for a pixel and serves all layers, with the shape of
// the ground and without bumps. The far ground asks too, with the shape that its bump picture has. `place` is in the space of the piece; `facing` is about 1 long. gl_FragCoord is there too.

// Called first of all: here how a number changes to the pixels beside this one can be trusted.
void Begin() {}

// The sun's shadow: what is left of the red, green and blue of its light, so a shadow can have a tint. `sun` is what the answer
// will make less: where it is 0 there is nothing to look up.
vec3 SunLeft(vec3 place, vec3 sun) { return vec3(1.0); }

// The shadow of a lamp, 0 for the first of this draw: the share of its light that is left. `light` is what the answer will make
// less.
float LampLeft(int lamp, vec3 place, vec3 light) { return 1.0; }

// The light of the sky by direction, with dark corners, in place of the plain one.
vec3 SkyOn(vec3 facing, vec3 place, vec3 plain) { return plain; }

// Light that comes on top, such as that of lava. It takes the colour of the ground.
vec3 MoreLight(vec3 facing, vec3 place) { return vec3(0.0); }

// Called last of all. `sun`: the sun's light on this pixel, after its shadow; `light`: all light on it, with glow. Both before the
// colour of the ground, and of all layers by how much of each is seen. With -DLIGHT_STOPS the two have stopped at 1 already, but for
// the glow. An output for them, from location 1 on, is for the program to add. `sunLeft`: what SunLeft gave, without
// the shadow of tree crowns; `far`: how far away the place is, straight ahead of the eye.
void End(vec3 sun, vec3 light, vec3 sunLeft, float far) {}
