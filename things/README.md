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

`thing.frag` is the pixel half of both. Compile it a second time with `-DHOLES` for draws with a cut-off: a card can leave out early what
lies behind something else, but not when the shader may throw pixels away.

- **The numbers of a draw are push constants,** 84 bytes; every card takes 128. What a thing has, such as fog or shine, is a number too,
  so one pipeline serves things with and without.
- **All else stands in one storage buffer** for the whole frame, that is bound once.
- **The rows of a mesh** stay as `geometry` makes them. Give each location of [Things.h](include/septim/things/Things.h) the offset
  that the layout of the mesh says; never a fixed one.

| What | Bytes | Once for each |
|---|---:|---|
| `Numbers` | 84 | draw |
| `Light` | 48 | place: the same for all things under one sky |
| `Thing` | 32 | thing and frame |
| Bones | 48 each | body and frame; the shadow maps use the same rows |

## Use

```cpp
#include "septim/things/Things.h"

using namespace septim::things;

Rows rows(memoryOfThisFrame, size); // Mapped memory of the card.
SetFog(light, 4096, 150000);
numbers.light = rows.Put(light); // Once for all things.

Thing thing{};
... // The sun and the eye as seen from the thing.
numbers.thing = rows.Put(thing);
numbers.firstBone = rows.PutBones(bones, 18); // Bodies.
if (numbers.thing == NONE)
    ... // The buffer is too small: the caller must know, or the thing is not there.
numbers.has = CORNER_COLOURS | FOG | SHINE;
numbers.cutOff = CutOffFor(84); // With HOLES.
vkCmdPushConstants(commands, layout, VERTEX | FRAGMENT, 0, sizeof(numbers), &numbers);
```

The settings of a pipeline: depth test "less or equal"; the front is the side whose corners run against the clock, and backs are left out
unless the draw asks for both. The viewport is that of `ViewportFor` of `shadows`. For a thing that fades: mix by the alpha that comes out.

**Shine that is added on top** of a plain thing needs no shader of its own: a black picture, no sky, and adding instead of covering. With
fog it must fade out in it, so give it black fog.

### What a program can hang in

`openings.glsl` holds functions for what Septim adds itself: the shadow of the sun, light of the sky by direction, and more light, such as
that of lava. Beside those it calls `Begin` before everything else and `End` after it. By itself all this adds nothing. To add something, write an `openings.glsl` of your own and name its folder first:

    glslc -I my/shaders -I things/shaders things/shaders/thing.frag -o thing.frag.spv

It may use set 1 from binding 3 on, which stays free, the sets from 2 on, and more push constants behind the 84 bytes. An output of its
own, such as one for what `End` is given, goes to location 1 or later.

## Design

- **One draw for a thing.** Light, shine and fog are in one shader; what a thing has not is skipped.
- **The ways of the light come from the corners** and are not made 1 long in between, except the one for the shine. So a round thing with
  few corners looks as it does in the game.
- **A smooth end of the shine** where the light goes down, in place of a step.
- **`precise` places.** Every shader puts a corner on the same spot to the last bit.

## Checked

On an Apple M5 Pro, through MoltenVK. `things_card_tests` draws made-up things and looks up what comes out in the tables of the describing
side. `tools/compare_cases.py` draws the recorded draws of the game and lets the `compare.py` of the describing side judge them, each twice: as
the card drew it, and worked out slowly from what the vertex half gives.

| Recorded draws without lamps or glow, 16 cases, as parts of the middle brightness | Allowed | Worst on the card |
|---|---:|---:|
| Covered pixels that differ | 1 %, holes 5 % | 0 %, holes 0.2 % |
| The colour of the whole | 3.5 % | 1.2 % |
| Blocks of 8 x 8 pixels | 4 % | 1.3 % |
| Single pixels | 10 % | 1.8 % |
| Corners | 0.01 pixel | 0.0003 |

The 17th case, `shine-alone-sun`, has only 495 pixels and wider limits, and is 3.7 % off as a whole, where 5 % is allowed.
Worked out instead of drawn it is 0.1 % off.

The 200 single points of light without lamps or glow, put through both halves on the card, are all right. The worst are 6.3 % off, where the
shine ends; 20 % is allowed there.

| Time on the card for one draw | Microseconds | Corners | Pixels |
|---|---:|---:|---:|
| A house (`plain-house`) | 3.1 | 1,100 | 13,971 |
| A house that fills much of the picture (`plain-fog-house`) | 14.2 | 2,194 | 89,852 |
| A stone close by (`plain-stone-near`) | 2.5 | 80 | 23,637 |
| A body (`plain-body`) | 1.4 | 410 | 744 |
| A body with shine (`shine-body`) | 3.9 | 962 | 20,643 |

`things_case time` draws a case 200 times in one pass and takes the quickest of 15 passes, while other programs use the card too.

**Not checked:** in the game, on another real card, and next to the old shaders for time.
