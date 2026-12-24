// Where a program hangs in what it adds itself. This file adds nothing. To add something, give the compiler a folder with an
// openings.glsl of your own before this one. The place is in the tree's own space, after the wind; gl_FragCoord is there too.

// The sun's shadow. x: the share of the sun's light that is left. y: the share of the light through the leaves that is left;
// a shadow takes that away wholly, also when the shadow itself is drawn weaker.
vec2 SunLeft(vec3 place) { return vec2(1.0); }

// Trunks only: the light of the sky by direction, with dark corners, in place of the plain one. `facing` is the way the bark
// faces without its bumps, about 1 long, in the tree's own space.
vec3 SkyOn(vec3 facing, vec3 place, vec3 plain) { return plain; }

// Trunks only: the lamp's shadow. The share of the lamp's light that is left.
float LampLeft(vec3 place) { return 1.0; }
