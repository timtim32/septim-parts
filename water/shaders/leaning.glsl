// As a colour, how a spot leans of which the height goes up this steeply to +x and +y.
vec4 Leaning(vec2 steepness) { return vec4(normalize(vec3(-steepness, 1.0)) * 0.5 + 0.5, 1.0); }
