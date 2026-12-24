// Where a program hangs in what it adds itself. This file adds nothing. To add something, give the compiler a folder with an
// openings.glsl of your own before this one. The place is in the tree's own space, after the wind; gl_FragCoord is there too.

// Called first of all in every pixel half of the picture, before a pixel can be thrown away: here how a number changes to the
// pixels beside this one can be trusted.
void Begin() {}

// The sun's shadow. x: the share of the sun's light that is left. y: the share of the light through the leaves that is left;
// a shadow takes that away wholly, also when the shadow itself is drawn weaker. `sun` is all that the answer will make less,
// before the colour of the picture: where it is 0 there is nothing to look up. Far trees do not ask.
vec2 SunLeft(vec3 place, vec3 sun) { return vec2(1.0); }

// Trunks and tree cards: the light of the sky by direction, with dark corners, in place of the plain one. `facing` is the way the
// bark faces without its bumps, about 1 long, in the tree's own space; for a card it is "up".
vec3 SkyOn(vec3 facing, vec3 place, vec3 plain) { return plain; }

// Trunks only: the lamp's shadow. The share of the lamp's light that is left. `lamp` is what the answer will make less.
float LampLeft(vec3 place, vec3 lamp) { return 1.0; }

// Trunks, tree cards and far trees, called last of all. `sun`: the sun's light on this pixel, after its shadow and without
// shine; `light`: all light on it, without shine. Both before the colour of the picture. An output for them, from location 1 on, is for the program to add.
// `sunLeft`: the x that SunLeft gave; `far`: how far away the place is, straight ahead of the eye, which is the w of its place on the
// screen. For the distance along the line of sight, stretch it by the length of the ray whose part straight ahead is 1.
void End(vec3 sun, vec3 light, float sunLeft, float far) {}
