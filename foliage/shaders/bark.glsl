// Where a point of a trunk or branch is, for the picture and for the shadow.
layout(location = 0) in vec3 place;
layout(location = 2) in vec4 bark; // Share of the wind, wind group, shade, and one that nothing reads.

vec3 BarkSpot() { return InGroupWind(InOwnWind(place, bark.x), bark.x, bark.y); }
