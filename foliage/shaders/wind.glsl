// The wind. Trunk, leaves and the shadows of both go through these functions, or a leaf comes loose from its branch.
// Everything is in the tree's own space, z up.

// Septim's own wind. Branches bob and sway, the more so the further they are from the trunk, and later there.
vec3 InOwnWind(vec3 at, float share)
{
    const vec4 way = rows[wind + 12u];  // x and y: where it blows; z: how far branches bob; w: how far they sway.
    const vec4 beat = rows[wind + 13u]; // The phase of bobbing, of swaying, the delay for each unit of distance, the push.
    if (!(way.z > 0.0))
        return at;
    const float away = length(at.xy);
    const float reach = away * away / (away + 250.0) * min(share * 10.0, 1.5);
    const float late = away * beat.z;
    const float bob = sin(beat.x - late + dot(at, vec3(0.0041, 0.0033, 0.0052)));
    const float sway = sin(beat.y - late + dot(at, vec3(-0.0029, 0.0037, 0.0045)));
    return at + reach * vec3(way.xy * (beat.w + way.w * sway), way.z * bob);
}

// The wind of the group: its matrix moves the point, as far as the share says. Group: 0, 4, 8 or 12.
vec3 InGroupWind(vec3 at, float share, float group)
{
    const uint row = wind + 3u * min(uint(group) / 4u, 3u);
    const vec4 from = vec4(at, 1.0);
    return mix(at, vec3(dot(rows[row], from), dot(rows[row + 1u], from), dot(rows[row + 2u], from)), share);
}
