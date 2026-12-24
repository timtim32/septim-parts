// What a program could hang in, for the tests: a wall 100 units away, before which drops get thin within 50 units.
float DropsLeft(float alpha, float far) { return alpha > 0.0 ? clamp((100.0 - far) / 50.0, 0.0, 1.0) : 0.0; }
