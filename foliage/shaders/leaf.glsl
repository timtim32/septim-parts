// Where the corner of a leaf is, for the picture and for the shadow: only the card's right and up differ. All corners of a
// card have the same place in the mesh, its middle.
layout(location = 0) in vec3 place;
layout(location = 1) in vec2 picturePlace;
layout(location = 2) in vec4 leaf; // Share of the wind, wind group, corner with the shade behind the point, size.

const float PI = 3.14159265;

// How the corner lies from the middle at rest, before the size: to the right and up.
vec2 LeafCorner()
{
    const uint corner = min(uint(leaf.z), 47u);
    const vec4 two = rows[corners + corner / 2u];
    return (corner & 1u) == 0u ? two.xy : two.zw;
}

vec2 Turned(vec2 v, float angle)
{
    const float c = cos(angle), s = sin(angle);
    return vec2(c * v.x - s * v.y, s * v.x + c * v.y);
}

vec3 LeafSpot(vec2 corner)
{
    // Each card has a phase of its own, from its place, so all its corners agree, and those of its shadow too.
    const vec4 swing = rows[wind + 14u]; // Rock: strength and phase; rustle: strength and phase. One whole swing is 2.
    const float rock = swing.x * sin(PI * (swing.y + dot(place, vec3(0.021, 0.027, 0.017))));
    const float rustle = swing.z * sin(PI * (swing.w + dot(place, vec3(-0.019, 0.023, 0.029))));

    const vec2 lying = Turned(corner * leaf.w, rock);
    vec3 way = lying.x * rows[card].xyz + lying.y * rows[card + 1u].xyz;
    way.xy = Turned(way.xy, rustle); // About the upright axis.
    return InGroupWind(InOwnWind(place, leaf.x) + way, leaf.x, leaf.y);
}
