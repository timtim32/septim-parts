// What a program could hang in, for the tests: on one side of the tree shadows take a known share.
bool Dark(vec3 place) { return place.x < 0.0; }

vec2 SunLeft(vec3 place) { return Dark(place) ? vec2(0.25, 0.0) : vec2(1.0); }
