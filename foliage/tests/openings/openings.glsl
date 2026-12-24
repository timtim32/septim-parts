// What a program could hang in, for the tests: on one side of the tree shadows take a known share.
bool Dark(vec3 place) { return place.x < 0.0; }

vec2 SunLeft(vec3 place) { return Dark(place) ? vec2(0.25, 0.0) : vec2(1.0); }

vec3 SkyOn(vec3 facing, vec3 place, vec3 plain) { return Dark(place) ? plain * facing.z : plain; }

float LampLeft(vec3 place) { return Dark(place) ? 0.5 : 1.0; }
