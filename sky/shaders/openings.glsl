// Where a program hangs in what it adds itself. This file adds nothing. To add something, give the compiler a folder with an
// openings.glsl of your own before this one.

// Rain, snow and mist: the share of the alpha that is left, such as less of it close to a wall. `alpha` is what the answer will
// scale: where it is 0 there is nothing to look up. `far`: how far away the drop is, straight ahead of the eye, which is the w of
// its place on the screen. gl_FragCoord is there too.
float DropsLeft(float alpha, float far) { return 1.0; }
