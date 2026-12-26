# Ground

The shaders that draw the ground, the hills far away and grass, with numbers of our own layout, and what a program needs to feed them. No
dependencies, no global state, no threads; the C++ side is two headers that do not talk to a graphics card and can be read by C++14.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

A piece of ground is **one draw**, where the game takes up to ten: all layers, sun, sky, lamps, glow, the far picture and fog.

## The shaders

GLSL for Vulkan 1.0 and later, in [shaders](shaders). Compile them with `glslc`, or with `glslangValidator -V`. They find `common/shaders` by
themselves, as long as the folders of this repository stay together.

    glslc -I ground/shaders -DLAYERS=5 ground/shaders/ground.frag -o ground.frag.spv

| Shape | Vertex half | Pixel half | Reads |
|---|---|---|---|
| A piece of ground | `ground.vert` | `ground.frag` | place, picture place, facing, right, up, corner colour, weights |
| Far ground | `hills.vert` | `hills.frag` | place, picture place |
| Grass | `grass.vert` | `grass.frag` | place, picture place, corner colour with the sway as alpha, and the rows of the copies |

| Word for the compiler | Gives |
|---|---|
| `-DLAYERS=n`, 1 to 9, the same for both halves | room for so many layers, with the lowest. A draw says which there are |
| `-DLAMPS=n`, 1 to 8, the same for both halves | room for so many lamps. A draw says how many there are |
| `-DGLOW`, pixel half of the ground | layers can have a glow picture |
| `-DFAR`, pixel half of the ground | the far picture comes over the piece. Only for the pieces that reach that far: see "Use" |
| `-DCROWNS`, pixel half of the ground and of grass | the shadow of tree crowns of the old game: see "Under trees" |
| `-DLIGHT_STOPS`, pixel half of the ground and of the far ground | light stops at 1, for a picture without HDR: see "Without HDR" |
| `-DOWN_FACING`, vertex half of grass | light by how the tuft's own corner faces, which it then reads, and not by the slope below the tuft |
| `-DMIRROR`, pixel half of the far ground | the middle of the loaded square is left out. For the mirror of water |

- **The numbers of a draw are push constants,** 80 bytes. All else stands in one storage buffer for the whole frame, that is bound once.
- **One sampler serves all pictures** of a draw: a sampler at binding 0, and pictures without one at `ColourOf`, `BumpsOf` and `GlowOf` of
  [Ground.h](include/septim/ground/Ground.h). A piece can have 30 pictures, and some cards allow 16 samplers. It must be smooth, also
  between the sizes, repeat in both directions, and take up to 8 samples for a surface seen on edge.
- **A binding that a shader names must hold something.** Give a layer that a piece does not have, and a glow that it does not have, any
  picture, such as one of one dot; it is never read. With `-DLAYERS=3` the shader names those of three layers.
- **Rooms:** 1, 3, 5 and 9 layers with 0, 1, 4 and 8 lamps do for everything.

| What | Bytes | Once for each |
|---|---:|---|
| `Numbers` | 80 | draw |
| `Light` | 48 | place: the same for all things under one sky |
| `Piece` | 48, and 32 for each lamp | piece and frame |
| `Hills` | 48 | frame |
| `GrassNumbers` | 80 | draw of grass |
| `Grass` | 64 | kind of grass and frame |
| `Copy` | 32 | tuft that stands somewhere, when the grass is made |
| `Crowns` | 32 | frame, or piece when each has a space of its own. Only with `-DCROWNS` |

**The rows of a mesh** can be smaller than the 104 bytes of the game. The shader reads floats, and the card makes them out of anything: weights
of one byte (`R8G8B8A8_UNORM`), the ways and the colour of four bytes. That is 40 bytes for a corner. Bind no weights when a piece has one
layer, and only the first four up to five layers. A weight above 1, which some meshes of the game have, may stay in the rows: the vertex half holds it at 1.

## Use

```cpp
#include "septim/ground/Ground.h"

using namespace septim::ground;

Rows rows(memoryOfThisFrame, size); // Mapped memory of the card.
SetFog(light, 4096, 150000);
numbers.light = rows.Put(light);

Piece piece{};
... // The sun, and with -DFAR the middle of the loaded square and the place in the far picture.
SetFar(piece, 8192, 10240);
lamps[0].perUnit = 1 / reach;
numbers.piece = rows.Put(piece, lamps, 2);
if (numbers.piece == NONE)
    ... // The buffer is too small: the caller must know, or the piece is not there.
numbers.has = FOG | HasLamps(2);
numbers.layers = HasLayer(0) | HasLayer(1) | HasLayer(4) | HasGlow(4);
vkCmdPushConstants(commands, layout, VERTEX | FRAGMENT, 0, sizeof(numbers), &numbers);
```

The settings of a pipeline: depth test "less or equal", nothing is mixed, the front is the side whose corners run against the clock, and backs
are left out. The alpha that comes out is 1.

- **A piece needs `-DFAR`** when any of its corners is farther than `begins` from the middle of the loaded square. The other pieces do without
  and look the same.
- **More than eight lamps on a piece:** give those that matter most. A piece is 2048 units wide, so sort them by what arrives there.
- **Draws that come on top** of the ground, such as blood, find it at the same spot to the last bit when they take their place from `ToScreen` in
  `common/shaders`. A test looks at that for all shaders of the ground.
- **Far ground first,** then clear the depth, then everything that is near, as the game does. A program that draws the hills last, behind a depth
  that says how far away they are, saves the pixels that the ground covers.
- **In the mirror of water** a piece has only its layers with sun and sky, and fog. Leave `HasLamps` and `HasGlow` out of its numbers and take the
  shader without `-DFAR`; its row can stay the same. The far ground gets `loweredBy` 0, `leftOut` 0.6 of the half width, and `-DMIRROR`.
- **Fog is off** without `FOG`, for a piece that lies nearer as a whole than where the fog begins.

### Grass

```cpp
#include "septim/ground/Grass.h"

std::vector<Copy> copies; // Once, when the grass is made. A vertex buffer whose rate is "instance", 32 bytes a row.
for (const Stands& s : ...)
    copies.push_back(Pack(s));

Grass grass{}; // Each picture.
... // The way of the sun, the eye, and the moment, strength and way of the wind.
SetFade(grass, 0, 0, GameFade(7000), GameFade(8000)); // Without a near end; the far end out of the game's settings.
numbers.grass = rows.Put(grass);
vkCmdDrawIndexed(commands, corners, copies.size(), 0, 0, 0); // The tuft itself is in memory once.
```

- **Mixed over what is there,** with depth tested and written, and both sides drawn. The colour comes out not yet multiplied by its alpha.
- **The light of the sun** already has the number that the weather holds for grass in it.
- **A draw of which no tuft fades** may also be drawn solid, without mixing. That gives the same picture, and is no quicker on our card.
- **A wind of your own:** write a `grass_wind.glsl` with `WindOn` and name its folder first. It hears where the tuft stands, how much the corner sways
  and how late the tuft is.
- A size over 16 is held at 16. A number that makes no sense gives a tuft that is wrong or not there, and nothing worse.

### Under trees

The shadow of tree crowns is for the old look only. A program that has shadows of its own leaves `-DCROWNS` out, and then the shaders are byte for
byte what they were without it. It gives two pictures, the mask and the pattern, and these numbers:

```cpp
const float corner[2] = {west - pieceX, south - pieceY}; // Of the loaded square, in the space of the piece.
const double sway[2] = {swayX + pieceX, swayY + pieceY}; // Whole repeats are taken off, so it stays sharp far away.
SetCrowns(piece, rows.Put(septim::common::CrownsOf(corner, 20480, sway, 512)));
// Before rows.Put(piece). The same for a Grass, with the strength behind the 512.
```

- **Ground** reads both with its one sampler, at `CROWN_MASK` and `CROWN_PATTERN` (31 and 32). The openings of a program that also uses those numbers can move
  the two: `-DCROWN_BINDING=40` puts them at 40 and 41.
- **Grass** has a sampler for each picture, because the pattern repeats and the tuft does not. They are at `GRASS_CROWN_MASK` and `GRASS_CROWN_PATTERN`.
- **No trees, no shadow:** where there is no mask, or the player has set the repeat to 0, take the shader without `-DCROWNS`. With it, a repeat of 0
  gives no shadow either, but both pictures must be there.
- It comes on top of `SunLeft` of the program, and `End` gets the sun with both in it. `sunLeft` is only what the program gave.
- **For other parts:** the sum and both places are in [common/shaders/crowns.glsl](../common/shaders/crowns.glsl), and the numbers in
  `Frame.h`. `things` and `foliage` use it as well.

### Without HDR

For a player who has "Bloom" or "None" in place of HDR, a program takes the pixel halves with `-DLIGHT_STOPS`, for the ground and for the far
ground both. All else stays as it is: the vertex halves, the numbers, the rows and the pictures. What stops, and what does not, stands in
[BEHAVIOUR.md](BEHAVIOUR.md).

- **It goes together with every other word.** `End` gets the light of the sun and all light after they have stopped, but with the glow on top.
- **It is a word for the compiler and not a number of a draw.** As a number it changed the rounding of the card also when it was off, by up to
  0.0000002 in 242 of 1500 made-up draws. Now the shaders without the word are byte for byte what they were.

### What a program can hang in

`openings.glsl` holds functions for what Septim adds itself: a shadow of the sun that may tint what is left, the shadow of each lamp, light of
the sky by direction, and more light, such as that of lava. They are asked **once for a pixel** and not for each layer, with the shape of the
ground. The answers go to every layer and to the far picture. Glow takes none of them. `End` gets the light of the sun and all light, how much of the
sun its shadow left, and how far away the pixel is; of several layers it gets the middle, by how much of each is seen. The far ground asks
the same functions, except that for lamps, with the shape that its bump picture has. Grass asks only for the shadow of the sun, and tells `End`.

By itself all this adds nothing. To add something, write an `openings.glsl` of your own and name its folder first:

    glslc -I my/shaders -I ground/shaders ground/shaders/ground.frag -o ground.frag.spv

It may use the sets from 2 on, the bindings of set 1 from 31 on (from 33 on with `-DCROWNS`), and more push constants behind the 80 bytes. An output of its own goes to
location 1 or later. It differs from the one of `things` in one way: `SunLeft` gives a colour and not one number.

## Design

- **From the top layer down.** Each layer takes its part of what is still open, and what is covered by then is never read. The result is the
  same as from below to above. The far picture comes first of all, so beyond the end of the loaded ground no layer is read.
- **How the place in the pictures changes from pixel to pixel is worked out once,** before anything is skipped. Inside a branch a card does not know
  it, and would take a wrong size of the picture along the edge of a layer.
- **The way to the sun comes from the corners,** as with things. The ways to the lamps are worked out at each pixel, from right, up and
  facing. That costs two locations between the halves for any number of lamps, and a lamp close to the ground gives a round spot.
- **Loops over the lamps have a fixed length,** so the compiler can write them out. See the times below.
- **The far picture and the far ground come out of one function,** so they are the same where they meet.
- **The far ground faces as its bump picture says** for the openings. Its mesh has few corners and knows less.

- **A copy is 32 bytes:** three floats for the place, a turn as four numbers of 16 bits, three sizes and "late" of 16 bits, and the slope and the
  brightness of 8 bits. All of it is worked out when the grass is made, so a picture needs no work on the processor for each tuft.
- **A tuft that is not there costs no pixels:** its corners go before the eye, where the card drops them.

## Where it differs from the game on purpose

**Grass fades by its true distance.** The game counts the depth twice, so a tuft in the middle of the picture was gone sooner than one at the edge, and
tufts there came and went when the player turned. `GameFade` divides a number out of the game's settings by 1.41, which gives the same distance as in
the game in the middle of the picture. Grass at the edges now goes somewhat sooner. That shows in no recorded draw: none has grass that fades. The
test "grass comes and goes by its true distance, on every side alike" holds it.

**A layer covers the lamps and the glow of what lies below it.** In the game those of an upper layer come on top and nothing covers them. The
recordings have it that way, so they differ from what this part draws in:

- 16 of the 50 single points of `lamps`, by up to 63 % of the brightest light in the point, and 10 of the 40 of `glow`, by up to 32 %;
- the recorded draw `ground-torch`, 5.0 % off as a whole, where 2 % is allowed. The other draws with a lamp or glow stay within the
  limits as they are: 1.0 % at most.

`tools/compare_cases.py` works out that one difference and puts it in. Then all of these points are right, and `ground-torch` is 0.2 % off. It also prints how
far each is from the recording itself, on the lines that say "recorded". The test "a layer covers the lamps and the glow of what lies below it, like
all other light" holds the numbers of the game and ours beside each other.

## Checked

On an Apple M5 Pro, through MoltenVK. `ground_card_tests` draws made-up ground and looks up what comes out in the tables of the describing side.
`tools/compare_cases.py` draws the recorded draws of the game and lets the `compare.py` of the describing side judge them, each twice: as the card
drew it, and worked out slowly from what the vertex half gives.

    python3 -I ground/tools/compare_cases.py build/ground/ground_case FOLDER

| Recorded draws: 17 of ground, 5 of far ground, as parts of the middle brightness | Allowed | Worst on the card |
|---|---:|---:|
| Covered pixels that differ | 1 % | 0 % |
| The colour of the whole | 2 % | 1.0 % (`ground-torch-two`), all others 0.3 % |
| Blocks of 8 x 8 pixels | 2.5 % | 1.0 %, all others 0.3 % |
| Single pixels | 7 % | 1.1 %, all others 0.4 % |
| Corners | 0.01 pixel | 0.0022 |

`ground-crowns-layers` has four corners with a weight above 1. The vertex half holds those at 1, and the draw is less than 0.05 % off as a whole.

With lamps and glow that means with the one difference above put in. All 360 single points are right: the worst is 0.4 % off, in fog, where 2 % is
allowed.

| Recorded draws of grass, 7 | Allowed | Worst on the card |
|---|---:|---:|
| Covered pixels that differ | 8 % | 2.5 % |
| The colour of the whole | 3.5 % | 0.5 % |
| Blocks of 8 x 8 pixels | 4 % | 1.4 % |
| Single pixels | 10 % | 4.2 % |
| Corners | 0.01 pixel | 0.0080 |

All 100 single points of grass are right: at most 0.4 % off, and corners at most 0.009 units, where 0.1 is allowed. The program for them is `grass_case`:

    python3 -I ground/tools/compare_grass.py build/ground/grass_case FOLDER

**Under trees:** four of the draws of ground and two of grass have the shadow of tree crowns. The 120 single points for it are right too: their
colour at most 0.1 % off, and the places in both pictures at most 0.00006, where 0.0001 is allowed.

**Time on the card,** M5 Pro. One made-up piece close by that fills a picture of 1920 x 1080, so 2,073,600 pixels, with pictures of 512 x 512
from the game. "Patches": each layer lies in patches of its own, as in most of the game. "Everywhere": every layer above the lowest
covers half of what is below it, in every pixel, which is the worst.

| Microseconds | 1 layer | 3 | 6 | 9 |
|---|---:|---:|---:|---:|
| Patches, no lamp | 32 | 64 | 121 | 121 |
| Patches, 1 lamp | 58 | 103 | 168 | 163 |
| Patches, 4 lamps | 127 | 180 | 274 | 260 |
| Patches, 8 lamps | 221 | 311 | 409 | 402 |
| Everywhere, no lamp | 32 | 82 | 174 | 232 |
| Everywhere, 1 lamp | 58 | 104 | 190 | 288 |
| Everywhere, 4 lamps | 118 | 217 | 347 | 442 |
| Everywhere, 8 lamps | 236 | 344 | 447 | 662 |

- Nine layers in patches cost no more than six: more of them lie over the lower ones, and those are not read then.
- The loops over the lamps have a fixed length, also when a draw has fewer lamps than there is room for. A loop that stopped at the number of the draw
  took 1.3 to 1.5 times as long with 1 lamp and 2.5 to 5 times as long with 8.

The shadow of tree crowns over the same picture, no lamp. Measured on a busier card, two rounds, so both numbers are given:

| Microseconds | 1 layer | 3 | 6 | 9 |
|---|---:|---:|---:|---:|
| Patches, without it | 30 and 39 | 58 and 76 | 101 and 150 | 114 and 159 |
| Patches, with it | 52 and 50 | 79 and 92 | 185 and 180 | 188 and 189 |
| Everywhere, without it | 31 and 34 | 72 and 92 | 154 and 217 | 232 and 284 |
| Everywhere, with it | 63 and 59 | 125 and 124 | 246 and 250 | 313 and 312 |

That is `ground_case near` with `ground-nine` and `ground-crowns`. A recorded draw of grass takes 0.3 to 1.1 microseconds more with it.

A whole field: 100 pieces of 17 x 17 corners around the eye, five by five cells, that cover 1,244,404 pixels of the same picture. The pieces at
the edge go over into the far picture.

| Microseconds for all 100 draws, layers in patches | 1 layer | 3 | 6 | 9 | 3 to 6, mixed |
|---|---:|---:|---:|---:|---:|
| No lamp | 182 | 244 | 339 | 414 | 289 |
| 1 lamp on every piece | 208 | 257 | 370 | 429 | 350 |

Near pieces first or any order makes no difference that can be told from the noise. The processor needs some 50 microseconds to write the 100 draws down.

`ground_case near` and `ground_case field` measure this with the pictures of `ground-nine`, and `ground_case time` the recorded draws: 2.7 to 19 microseconds
each. Every one is the quickest of 15 passes, and for the field the middle one of 15 such measurements, while other programs use the card too.

**Grass:** 178 draws of 228 copies of a tuft of 35 triangles, 1.4 million triangles, on a flat field around the eye in the same picture. It covers
963,037 pixels.

| Milliseconds for all of it | Card | Processor |
|---|---:|---:|
| Mixed, in any order | 0.53 | 0.06 |
| Mixed, near draws first | 0.52 | 0.05 |
| Solid, in any order | 0.62 | 0.05 |
| Solid, near draws first | 0.62 | 0.04 |

So drawing it solid is no quicker on this card. While other programs kept the card busier, all four took 0.74 to 0.80 ms. One recorded draw of 228 copies takes 9 to 25 microseconds.

**No recording has** the hills in the mirror of water, more than one lamp, glow with a lamp, or grass that fades, nor the shadow of tree crowns together with lamps, glow or the far picture.
`ground_card_tests` has made-up ones of each, but for the shadow of crowns in the mirror.

**On a second card,** a GeForce RTX 3080 of a laptop with Windows, `ground_card_tests` is good as well. Three checks of grass asked for more there
than floats can give, and now have a limit with its reason beside it. Nothing of it can be seen, and the shaders did not change:

- A tuft right on the far edge of its fading, at 3000 units, was still drawn with an alpha of 0.00000024. From 3000.001 on it was gone.
- The alpha of a tuft that is all there is at most 0.00000024 below 1 where the picture has depth, in 177,264 pixels at many depths.

**Light that stops at 1** costs too little to measure on that card, while other programs kept it 88 % busy. Microseconds for a full picture of
1920 x 1080, made-up pictures of one dot, off and on in turn, the quickest of 15 rounds, or of 7 for the last three:

| | 1 layer | 3 layers | 9 layers | 1 layer, 4 lamps | Far ground |
|---|---:|---:|---:|---:|---:|
| Off | 233 | 203 | 480 | 242 | 216 |
| On | 240 | 203 | 501 | 227 | 205 |

**Not checked:** in the game, the recorded draws on another real card, and next to the old shaders for time. Light that stops at 1 has no recorded draw.
