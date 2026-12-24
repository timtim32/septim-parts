// `Glow` in septim/overlays/Overlays.h, in the rows from `thing` on.
vec4 Fill() { return rows[thing]; }
vec4 Edge() { return rows[thing + 1u]; }
vec2 PatternMoved() { return rows[thing + 2u].xy; }
float EdgeNarrow() { return rows[thing + 2u].z; }
vec3 GlowEye() { return rows[thing + 3u].xyz; }
