// What each step does to a colour, without any picture or number of a draw: a program can put them together in one draw as it
// likes. None of them cuts at 1; the steps that need it do so themselves.
#ifndef SEPTIM_AFTER_EFFECTS
#define SEPTIM_AFTER_EFFECTS

float SumOf(vec3 colour) { return colour.r + colour.g + colour.b; }

// Seeing in the dark: only the sum of the colours is left, on a blue tint. Cut at 1 after it, before anything else.
vec3 NightSight(vec3 colour) { return SumOf(colour) * vec3(0.21, 0.5, 0.78); }

// ---- Brightness, and the glow of the game ----

// By how much the picture is scaled down. `average`: the kept one. `upTo`: up to this sum of the average nothing changes.
float DarkerBy(vec3 average, float upTo) { return upTo / max(SumOf(average), upTo); }

// What the glow adds to a picture that has been scaled down.
vec3 GlowAdds(vec3 glow, vec3 average, float upTo) { return max(glow * (0.5 / max(SumOf(average), upTo)), 0.0); }

// What of a colour goes into the glow.
vec3 BrightPart(vec3 colour, float limit, float times) { return max(colour - limit, 0.0) * times; }

// The same for the older glow, by the alpha of the picture too. `more`: 1, and higher for a vampire in the sun.
vec3 OlderBrightPart(vec4 colour, float more)
{
    const float bright = 0.5 * more * min(dot(colour.rgb, vec3(0.6, 0.73, 0.8)), 1.0);
    return colour.rgb * (bright * bright + 0.2 * more * colour.a);
}

// ---- After a hit ----

// How much of the blurred picture is seen, by the place in the picture: nothing in the middle, most in the corners.
float BlurredPart(vec2 at, float blur) { return min(0.5 * blur * length(2.0 * at - 1.0), 1.0); }

// ---- Behind menus ----

// `share`: 0 is the picture as it was, 1 all brown.
vec3 BrownBehindMenu(vec3 colour, float share)
{
    return mix(colour, dot(colour, vec3(0.299, 0.587, 0.114)) + vec3(0.22, 0.136, -0.05), share);
}

// ---- The local map ----

vec3 MapGround(vec3 picture, vec3 paper) { return mix(paper, picture, 0.25); }

// `across` and `down`: how much the picture for the lines changes here, over the eight pixels around, where the four beside this one count
// double. Alpha tells where something was drawn at all.
vec3 MapLines(vec3 ground, vec4 across, vec4 down)
{
    const vec4 jump = across * across + down * down;
    const float solid = min(dot(jump.rgb, vec3(0.2, 0.2, 0.15)) + min(10.0 * jump.a, 0.1), 0.5);
    return mix(ground, vec3(0.459, 0.231, 0.129), solid);
}
#endif
