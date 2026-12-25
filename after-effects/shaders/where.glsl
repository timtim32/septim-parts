// The first push constants of every step: `Where` in septim/after_effects/AfterEffects.h. Its own come behind them.
#define WHERE \
    vec2 begin; \
    vec2 pixel;

// The place of this pixel in the picture: 0 to 1 from left to right, and from top to bottom.
#define HERE (begin + gl_FragCoord.xy * pixel)

// Which picture of its pass a step draws into. -DINTO=1 is for a step that goes along in the pass of another one.
#ifndef INTO
#define INTO 0
#endif
