// Where a program hangs in what it adds itself. This file adds nothing. To add something, give the compiler a folder with an
// openings.glsl of your own before this one.

// Small things, called last of all: what goes to the picture, from what came out. Here a puff can get thin where it touches a wall:
// scale the alpha of what adds or mixes, and the colour of what adds without its alpha. Here a pixel can also be left out, to draw
// what mixes and writes depth in two rounds. `far`: how far away the place is, straight ahead of the eye, which is the w of its
// place on the screen. gl_FragCoord is there too.
vec4 SmallThing(vec4 seen, float far) { return seen; }
