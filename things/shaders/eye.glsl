// `Mirror` in septim/things/Things.h, in the rows from `thing` on.
vec3 InWorld(vec3 place)
{
    const vec4 from = vec4(place, 1.0);
    return vec3(dot(rows[thing], from), dot(rows[thing + 1u], from), dot(rows[thing + 2u], from));
}
vec3 WatcherPlace() { return rows[thing + 3u].xyz; }
float MirrorStrength() { return rows[thing + 3u].w; }
vec3 BallMiddle() { return rows[thing + 4u].xyz; }
vec3 MirrorLight() { return rows[thing + 5u].rgb; }
