# Things

The shaders that draw things and bodies in the picture: walls, houses, stones, furniture, weapons, animals and people, with numbers of our
own layout, and what a program needs to feed them. No dependencies, no global state, no threads; the C++ side is one header that does not
talk to a graphics card and can be read by C++14.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

**A folder of its own beside [foliage](../foliage):** a tree has wind and leaves, a thing has bones and corner colours. What is really the
same stands once, in [common/shaders](../common/shaders): the place on the screen, bones, light, fog, and the end of the shine. `shadows` and
`foliage` read it from there too.

## The shaders

GLSL for Vulkan 1.0 and later, in [shaders](shaders). Compile them with `glslc`, or with `glslangValidator -V`. They find
`common/shaders` by themselves, as long as the folders of this repository stay together.

    glslc -I things/shaders things/shaders/thing.frag -o thing.frag.spv

| Shape | Vertex half | Reads |
|---|---|---|
| Thing | `thing.vert` | place, picture place, facing, right, up, corner colour |
| Body | `body.vert` | the same, with weights and bone numbers |
| What an eye mirrors | `mirror.vert` | place, picture place, corner colour |

`mirror.frag` goes with `mirror.vert`; see "Eyes". `thing.frag` is the pixel half of the other two. Compile it a second time with `-DHOLES` for draws with a cut-off: a card can leave out early what
lies behind something else, but not when the shader may throw pixels away.

| Word for the compiler | Gives |
|---|---|
| `-DLAMPS=n`, 1 to 8, the same for both halves | room for so many lamps. A draw says how many there are, so 0, 1, 4 and 8 are enough |
| `-DHOLES`, pixel half | the cut-off |
| `-DGLOW`, pixel half | a glow picture, at binding 2 |
| `-DADDED`, pixel half | a draw that is added on top of another one of the same thing. See "Use" |
| `-DDEPTH`, the same for both halves | stone with depth: the alpha of the picture is a height. Not with `-DHOLES`. It always needs the eye |
| `-DFINE`, the same for both halves | the ways of the light worked out at each pixel. For what the game draws with all lamps at once; see below. Not with `-DMATT` |
| `-DSKIN`, the same for both halves | skin: light along its edges, and two pictures more. No shine. Not with `-DDEPTH` |
| `-DSHINY`, beside `-DSKIN`, the same for both halves | skin that shines when the draw says `SHINE`. Not with `-DMATT` |
| `-DHAIR`, pixel half | hair, with two pictures more. Its vertex half is one with `-DFINE`. Goes with `-DLAMPS`, `-DHOLES` and `-DADDED` only |
| `-DCROWNS`, pixel half | the shadow of tree crowns of the old game. See "Under trees". Not with `-DHAIR` |
| `-DMATT`, the same for both halves | no shine from the lamps; the sun still shines. Quicker for a thing without shine and with many lamps |

**Room for lamps costs room between the two halves:** 22 locations for 8 lamps, 88 numbers, or 14 with `-DMATT` or with `-DSKIN` alone; `-DDEPTH` and `-DSKIN` take one more.
Every card of a normal computer has 124 or more, but Vulkan only promises 64, enough for 5, and with `-DMATT` for 8: look at
`maxVertexOutputComponents` and `maxFragmentInputComponents`.

**`-DFINE`** always takes 6 locations, 18 numbers, so one pair of shaders with room for 8 lamps does for everything that needs it: that is
hardly slower than less room. It is for what mixes with the background, what the makers of the game marked for it, and what changes its
shape: bags, signs, flags, glass. Other things keep the ways of the corners. With `-DFINE` a round one with few corners would be brighter
than in the game, and in draws of the same thing the two must not be mixed.

- **The numbers of a draw are push constants,** 84 bytes; every card takes 128. What a thing has, such as fog or shine, is a number too,
  so one pipeline serves things with and without.
- **All else stands in one storage buffer** for the whole frame, that is bound once.
- **When a thing shines the program says,** by `SHINE`. It is when the bump picture has an alpha: `HasAlpha` of [pictures](../pictures) tells.
  How much is left far away, and how a lamp flickers, stand in [BEHAVIOUR.md](BEHAVIOUR.md) and are worked out by the program too. `[measured]`
- **Two parts in one buffer:** what is drawn after the things with another part, such as [overlays](../overlays), goes on behind them with
  `overlays::Rows more(memory, bytes, rows.BytesUsed())`. The numbers of its rows then count from the begin of the buffer.
- **The rows of a mesh** stay as `geometry` makes them. Give each location of [Things.h](include/septim/things/Things.h) the offset
  that the layout of the mesh says; never a fixed one.
- **`UP` is where the green of the bump picture counts, and in the game that is down in the picture:** the first list of
  the tangents in a model file, as it stands there, and `RIGHT` is the second. So do not turn it round.
  `WaysOf` of [models](../models) calls it `down`. `[measured]`, see [models/FORMAT.md](../models/FORMAT.md#pictures-and-the-way-they-lie).

| What | Bytes | Once for each |
|---|---:|---|
| `Numbers` | 84 | draw |
| `Light` | 48 | place: the same for all things under one sky |
| `Thing` | 48, and 32 for each lamp | thing and frame |
| `TurnedCrowns` | 64, right behind the thing and its lamps | the same, only with `-DCROWNS` |
| Bones | 48 each | body and frame; the shadow maps use the same rows |

## Use

```cpp
#include "septim/things/Things.h"

using namespace septim::things;

Rows rows(memoryOfThisFrame, size); // Mapped memory of the card.
SetFog(light, 4096, 150000);
numbers.light = rows.Put(light); // Once for all things.

Thing thing{};
... // The sun, the eye and the lamps as seen from the thing.
lamps[0].fade = LampFade(reach);
numbers.thing = rows.Put(thing, lamps, 3);
numbers.firstBone = rows.PutBones(bones, 18); // Bodies.
if (numbers.thing == NONE)
    ... // The buffer is too small: the caller must know, or the thing is not there.
numbers.has = CORNER_COLOURS | FOG | SHINE | HasLamps(3);
numbers.cutOff = CutOffFor(84); // With HOLES.
vkCmdPushConstants(commands, layout, VERTEX | FRAGMENT, 0, sizeof(numbers), &numbers);
```

The settings of a pipeline: depth test "less or equal"; the front is the side whose corners run against the clock, and backs are left out
unless the draw asks for both. The viewport is that of `ViewportFor` of `shadows`. For a thing that fades: mix by the alpha that comes out.

**Shine that gets weaker far away:** give `shineLeft` less than 1. It counts before the shine of a light is held at 1. Where nothing is left, leave out `SHINE` and take the shaders for matt
things.

**A draw that is added on top** of the first one of a thing takes the pixel half with `-DADDED`, and adding instead of covering:

- **More than eight lamps:** the other lamps, the picture as it is, and a sun without light. For a thing that mixes, leave the lamps after the
  eighth out: an added draw would not know what the mixing left over. The first lamps are those that matter most, so there is no need to
  sort them.
- **Shine alone:** a black picture.

`-DADDED` leaves out what may count only once for a pixel: the light of the sky, `SkyOn`, `MoreLight` and `End`. In fog it fades out. So **it
writes no marks** for later steps, but the pipeline must leave the pictures of those marks alone too: put nothing in their colour mask, or
draw in a pass without them.

### Skin

`FACE_TONE` and `FACE_DETAIL` in [Things.h](include/septim/things/Things.h) are the bindings of its two pictures more. A body part without one
takes a picture of one dot: 0.5 for the tone, 0.25 for the detail. All lamps go in the one draw, with the colour.

Skin that shines takes the shaders with `-DSHINY` as well, `SHINE` in its numbers and a `shinePower`. Without `-DSHINY` the shader does not look
at `SHINE`, and has less to do. Skin always needs the eye, for the light along its edges.

### Hair

`LAYER` and `BAND` are the bindings of its two pictures more. The band picture is one for all hair, the file `aniso.dds` among the effects of the
game; the program loads it once. The hair colour goes into `Thing::ownLight`, as hair never glows. Hair always has its shine, so `SHINE`
and `shinePower` do not count, but `shineLeft` does. It always needs the eye.

Hair mixes, and has layers that lie over each other. Draw it in two parts, as everything that mixes and writes its depth: first with `-DHOLES` and a
cut-off of 127, then the thinner rest without writing depth.

### Eyes

The eye itself is a plain thing. On top of it comes a draw of the same mesh with `mirror.vert` and `mirror.frag`, that is added and writes no
depth. It takes the push constants of any draw, and in the rows a `Mirror` in place of the `Thing`:

```cpp
Mirror mirror{};
... // From the eye to the world, the middle of its ball, who looks, and the light.
numbers.thing = rows.Put(mirror);
numbers.has = CORNER_COLOURS; // Or 0. Nothing else counts.
```

The mirror picture is a cube, at binding `MIRROR`. It comes from the game, and the program loads it. Where an eye turns away by more than 37 degrees nothing is
left, so a program can leave the draw out for a head that looks away.

### A pixel half of your own

For a thing that is drawn once more in another way, such as blood on a wall, `thing.vert` and `body.vert` with `-DFINE` do without a `Thing`: they
read the light, for the fog, and the bones, and **nothing at the row `thing`**. So that row can hold what your pixel half needs. They put every corner
on the same spot to the last bit as all others here. Tests hold both. A vertex half of your own can include `corner.glsl` and call `Give`,
`Surface` and `SeenFrom`; those names stay.

### Under trees

The shadow of tree crowns is for the old look only. A program that has shadows of its own leaves `-DCROWNS` out, and then the shaders are byte for byte what they were
without it. With it a thing brings one row more:

```cpp
// toWorld: how the thing or the body stands in the world, row by row. A size in it is fine.
const TurnedCrowns crowns = septim::common::TurnedCrownsOf(toWorld, corner, 20480, sway, 512); // Corner and sway in the world.
numbers.thing = rows.Put(thing, lamps, 3, &crowns); // And HasLamps(3), or the shader looks for it in the wrong place.
```

- **Its two pictures** are the mask and the pattern of `ground`, at `CROWN_MASK` and `CROWN_PATTERN` (10 and 11). The sampler of the mask stops at the edge, that of the
  pattern repeats, is smooth between the sizes too, and takes 8 samples on edge. `-DCROWN_BINDING=n` puts them at n and n + 1.
- **A draw that is added on top** takes `-DCROWNS` too when it has light or shine of the sun.
- **It comes on top of `SunLeft`** of the program, and `End` gets the sun with both in it. `sunLeft` is only what the program gave.
- **Hair, and all that is indoors,** takes the shader without it.

### What a program can hang in

`openings.glsl` holds functions for what Septim adds itself: the shadow of the sun and of each lamp, light of the sky by direction, and more
light, such as that of lava. `Begin` is called before everything else and `End` after it. `End` gets the light of the sun and all light, how
much of the sun its shadow left, and how far away the pixel is. `SkyOn` has been asked by then, so it can leave there what it found. By itself
all this adds nothing. To add something, write an `openings.glsl` of your own and name its folder first:

    glslc -I my/shaders -I things/shaders things/shaders/thing.frag -o thing.frag.spv

It may use the bindings 3 to 7 of set 1, which stay free, the sets from 2 on, and more push constants behind the 84 bytes. An output of its
own, such as one for what `End` is given, goes to location 1 or later.

## Design

- **One draw for a thing.** Light, shine and fog are in one shader; what a thing has not is skipped.
- **The ways of the light come from the corners.** The one to the sun is not made 1 long in between, so a round thing with few corners looks as
  it does in the game. Those to the lamps and those for the shine are: they count as a direction only. A floor of two triangles
  right under a lamp is as bright in its middle as the lamp makes it.
- **With `-DFINE` the corners give how the surface lies,** its right, up and facing, and each is made 1 long again at the pixel before the ways
  are measured against them.
- **Depth is one read of the picture more,** and no search along the way to the eye, as in the game.
- **The bands of hair are read from the largest size** of their picture. It is a table and not something that is seen, so the smaller sizes, which
  spread the bands out, are not wanted.
- **The mirror of an eye is worked out in the world** and at the corners, so its dots stay where they are when a head turns.
- **A smooth end of the shine** where the light goes down, in place of a step.
- **`precise` and `invariant` places.** Every shader puts a corner on the same spot to the last bit, so a second draw of a thing with other
  shaders hits it. A test looks at that for all of them.

## Checked

On an Apple M5 Pro, through MoltenVK. `things_card_tests` draws made-up things and looks up what comes out in the tables of the describing
side. `tools/compare_cases.py` draws the recorded draws of the game and lets the `compare.py` of the describing side judge them, each twice: as
the card drew it, and worked out slowly from what the vertex half gives.

| Recorded draws, 29 cases, as parts of the middle brightness | Allowed | Worst without lamps or glow | Worst with |
|---|---:|---:|---:|
| Covered pixels that differ | 1 %, holes 5 % | 0 %, holes 0.2 % | 0 % |
| The colour of the whole | 3.5 % | 1.2 % | 1.8 % |
| Blocks of 8 x 8 pixels | 4 % | 1.3 % | 2.1 % |
| Single pixels | 10 % | 1.8 % | 8.9 % |
| Corners | 0.01 pixel | 0.0003 | 0.0006 |

The 30th case, `shine-alone-sun`, has only 495 pixels and wider limits, and is 3.7 % off as a whole, where 5 % is allowed. Worked out instead
of drawn it is 0.1 % off.

**Stone with depth,** 15 recorded draws: all right on the card, at most 0.7 % off as a whole and in blocks of pixels, and 0.8 % in single
pixels. Only `fading-fog`, of 272 pixels, is 1.5 % off, where 5 % is allowed. Worked out slowly one case is a little too far off,
`shine-near`: 3.6 % as a whole where 3.5 % is allowed. The slow way takes another size of its very fine pictures; on the card it is 0.0 %
off. The 210 single points are right in light, and in how far the picture moves: at most 0.00003 of its width off.

**All lamps at once,** 6 recorded draws: all right on the card. `all-sun` is the worst of those that a card drew, 1.4 % off as a whole and
1.7 % in single pixels, apart from `all-mixing-shop` with 681 pixels: 0.9 % and 4.2 %. `all-three`, a picture that was worked out and not
drawn, is 0.6 % off as a whole and 10.4 % in single pixels, where 20 % is allowed: its bump picture is very fine, and cards choose
differently between the sizes of it. All 100 single points are right.

**Skin and eyes,** 11 recorded draws: all right on the card. Without a lamp, and with light only, skin is at most 0.3 % off as a whole and 0.4 % in
single pixels. The two small pieces with a lamp, of 313 and 517 pixels, are 0.4 % off as a whole, where 5 % and 3.5 % are allowed. The mirror over an eye is 1.8 % off as
a whole and 7.3 % in single pixels, where 10 % is allowed. All 210 single points are right.

**Hair,** 5 recorded draws: all right on the card, 0.4 % off or less as a whole for the three that are close by. `hair-1`, of 2,612 pixels, is 1.8 % off as a whole and 3.1 %
in single pixels. `hair-shop`, a head far away of 109 pixels, is 8.3 % off as a whole, where its wider limits allow 15 %. All 135 single points are right.

**Under trees:** the 120 single points of light of `crown-shadow-more.json` are right, less than 0.01 % off where 2 % is allowed. Its 36 places of things and bodies are too: at most
0.00006 off in both pictures, where 0.0001 is allowed. No recorded draw has this shadow yet, and its time on the card is not measured. Both programs in one go:

    python3 -I common/tools/compare_crowns.py build/things/things_case build/foliage/foliage_case FOLDER

The 340 single points of light of plain things, put through both halves on the card, are all right. The worst are 6.3 % off, where the shine
ends; 20 % is allowed there.

| Time on the card for one draw | Microseconds | Corners | Pixels |
|---|---:|---:|---:|
| A house (`plain-house`) | 2.7 | 1,100 | 13,971 |
| A house that fills much of the picture (`plain-fog-house`) | 14.7 | 2,194 | 89,852 |
| A stone close by (`plain-stone-near`) | 2.5 | 80 | 23,637 |
| A body (`plain-body`) | 1.2 | 410 | 744 |
| A body with shine (`shine-body`) | 4.2 | 962 | 20,643 |
| A wall with depth (`stone-wall`) | 2.6 | 185 | 7,138 |
| Stone with depth and shine that fills much of the picture (`shine-near`) | 8.2 | 292 | 134,732 |
| Stone with depth, shine and a lamp (`lamp-near`) | 1.4 | 51 | 2,318 |
| A body with shine and a lamp (`shine-lamp-body`) | 6.4 | 1,075 | 82,310 |
| Skin of a body (`body-market`) | 3.8 | 1,275 | 11,060 |
| Skin of a head (`head`) | 2.2 | 742 | 1,283 |
| Skin with two lamps (`light-ruin`) | 5.8 | 1,275 | 25,241 |
| Skin with two lamps, `-DSHINY`, without `SHINE` and with it | 5.5 and 7.5 | 1,275 | 25,241 |
| Hair in the sun (`hair-2`) | 7.4 | 1,283 | 14,411 |
| Hair with three lamps (`hair-lamps`) | 8.6 | 1,659 | 26,372 |
| The mirror over an eye (`eye`) | 0.9 | 186 | 1,553 |

| Microseconds, by the number of lamps that reach the whole thing | 0 | 1 | 2 | 4 | 8 |
|---|---:|---:|---:|---:|---:|
| The house | 2.7 | 2.9 | 3.0 | 4.1 | 7.6 |
| The house, `-DMATT` | | 2.7 | 2.9 | 3.3 | 5.6 |
| The house, `-DFINE` | 2.7 | 2.7 | 3.2 | 4.9 | 7.0 |
| The body | 1.2 | 1.9 | 2.4 | 3.3 | 5.5 |
| The body, `-DMATT` | | 1.6 | 1.9 | 2.4 | 3.5 |
| The body, `-DFINE` | 1.6 | 1.6 | 1.6 | 2.4 | 3.6 |

The loop over the lamps has a fixed length, so the compiler writes it out. A loop that stopped at the number of the draw took twice as long with 8 lamps
and shine.

So take the shaders with the least room that is enough, and those for matt things where there is no shine.

**500 things in one pass,** 250 houses and 250 bodies, spread over a picture of 1920 x 1080 and sorted by shader:

| Milliseconds on the card | No lamps | Half with 4 lamps | All with 4 lamps |
|---|---:|---:|---:|
| Room for 8 lamps for every thing | 1.10 | 1.16 | 1.14 |
| Room for 4 for every thing | 0.70 | 0.66 | 0.77 |
| The least room for each thing | 0.33 | 0.58 | 0.68 |
| The same, `-DMATT` | | 0.42 | 0.55 |
| `-DFINE`, room for 8 for every thing | 0.45 | 0.54 | 0.50 |

- **The least room matters most.** Without lamps it takes a third of the time of room for 8.
- **Sorting matters little.** In a random order the card needs at most 0.1 ms more, or 0.4 ms with room for 8, and the processor some 0.05 ms for 250 to 390 changes of
  shader. The processor needs 0.1 to 0.2 ms in all to write the 500 draws down.
- **The same picture, whatever the shader?** The depth is the same in every pixel. The colour is not in up to 1 of 100 pixels, by 0.18 at most.
  Those lie where two triangles meet. The shaders read the pictures at the same place there, but the card works out from the pixels
  around which size of a picture to take, and across an edge it does so in another way for another shader. Vulkan leaves that to the card.

`things_case time`, `things_case lamps` for the second table, and `things_case many` for the third draw a case 200 times, or the 500 things once,
in one pass and take the quickest of the passes, while other programs use the card too.

**No recording has** a stone with depth that is a body, has a lamp without shine, more than one lamp, or glow; and none has three lamps or
more, glow with a lamp or on a body, or shine alone on a body. `things_card_tests` has made-up ones of each, except a stone with glow: they
follow the rules of the description, not a picture of the game. Of skin there is no recording in fog, with corner colours, with colour and more than one lamp,
or of a face close by; the first two have single points. Of skin that shines there is no recording and no single point
yet: the tests hold its shine beside that of a plain thing with the same numbers, and the rest beside skin without shine. On the meshes of nine
recorded things with shine, drawn black, it was at most 0.0000015 off from the plain shader; one of the nine is all dark then. With `-DSHINY` but without `SHINE`, ten
recorded draws of skin came out as with `-DSKIN` alone, but for the rounding of the card, and in one of them 0.012 in some 16 pixels. Of hair there is none of the thin second part, and the one with
three lamps was worked out and not drawn by a card.

**Not checked:** in the game, on another real card, and next to the old shaders for time.
