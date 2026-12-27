# Shadows

The shaders that draw solid things, things with holes and bodies into the shadow maps of the sun and of lamps, with
numbers of our own layout, and what a program needs to feed them. No dependencies, no global state, no threads; the C++
side does not talk to a graphics card, and its header can be read by C++14.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

It also holds the shadow of a person or animal in the original look: see [below](#the-shadow-of-a-person).

Leaves are in [foliage](../foliage), with the leaves of the picture: both must move together.

## The shaders

GLSL for Vulkan 1.0 and later, in [shaders](shaders). Compile them with `glslc`, or with `glslangValidator -V`. What other parts need as well
stands in [common/shaders](../common/shaders); they find it by themselves, as long as the folders of this repository stay together.

    glslc shadows/shaders/body_holes.vert -o body_holes.vert.spv

| Shape | Vertex half | Pixel half | Reads | Bytes of numbers |
|---|---|---|---|---|
| Solid | `solid.vert` | none | place | 64 |
| With holes | `holes.vert` | `holes.frag` | place, picture place | 68 |
| Body | `body.vert` | none | place, weights, bone numbers | 72, and 48 for each bone |
| Body with holes | `body_holes.vert` | `holes.frag` | all four | 72, and 48 for each bone |

- **The numbers are push constants**, 72 bytes at most; every card takes 128. One pipeline layout serves all shapes: a
  range of 72 bytes for both halves, set 0 with the bones and set 1 with the picture.
- **The rows of a mesh** stay as `geometry` makes them. Give each location of
  [Shadows.h](include/septim/shadows/Shadows.h) the offset that the layout of the mesh says; never a fixed one.
- **The bones of a whole frame** stand in one storage buffer that is bound once. A draw says at which row its own begin.

## Use

```cpp
#include "septim/shadows/Shadows.h"

using namespace septim::shadows;

BoneRows bones(memoryOfThisFrame, size); // Mapped memory of the card.
const std::uint32_t firstRow = bones.Put(rows, 18); // Once for each piece of a body; the same number in every map.
if (firstRow == NONE)
    ... // The buffer is too small: the caller must know, or the body has no shadow.

const Viewport viewport = ViewportFor(x, y, width, height); // With x, y, width, height as the scissor.

const CutOff cut = CutOffFor(Test::Above, 84);
if (cut.kept == Kept::Nothing)
    return; // Everything: draw it as a solid thing. Otherwise take the pipeline for TestNumber(cut.kept).

Numbers numbers;
std::memcpy(numbers.toScreen, toScreen, 64);
numbers.cutOff = cut.number;
numbers.firstBoneRow = firstRow;
vkCmdPushConstants(commands, layout, VERTEX | FRAGMENT, 0, BytesOf(Shape::BodyHoles), &numbers);
```

The settings of a pipeline: depth test "less or equal", depth written, no bias, no stencil, no colour, both sides drawn
(or as the player chose). Nearly every draw with holes has the test "above". For the others make `holes.frag` once more
with its constant 0 set to what `TestNumber` says: 1 the same, 2 below, 3 not the same.

## The shadow of a person

The outline of one body, thrown by a lamp close to him, as the game of 2006 had it. It has nothing to do with the maps of the sun, and a program draws one
or the other. [People.h](include/septim/shadows/People.h) says who has one and gives all numbers; the shaders are `person.vert` with `person.frag`, and `veil.frag`.

**No other part knows of it.** It is laid on the finished picture by a pass of its own, which reads the depth of the world. So `ground`, `things` and `foliage` have no
other shaders and no pictures more, and a program that draws no such shadow has exactly the picture of before. The pass reads three pictures at most.

**What the program does in a frame:**

1. While it draws the world, it writes a mark into the lowest five bits of the stencil (`MARK_BITS`): `MARK_GROUND` for the ground, `MARK_THING` for things, stone and bark,
   and for grass when the player wants it. All else writes `MARK_NONE`: people, leaves, water, far land, hands in first person. Who shades himself writes his
   own `MarkOf`; for that `Choose` must run before he is drawn. What lies in front must overwrite the mark of what lies behind.
2. After all solid things, and what glows on them, and before water, smoke and rain, it asks `Throwers::Choose` who has a shadow.
3. For each one it draws his body, hair, clothes and weapon into a square depth picture, cleared to 1, with the shapes above (`solid`, `holes`, `body`, `body_holes`) and
   the matrix from `SetOutline` times the place of the piece. The viewport is `ViewportFor(0, 0, side, side)`.
   What one can see through goes into a second picture of one byte for each dot, cleared to 1, with `holes.vert` or `body_holes.vert` and `veil.frag`; `cutOff` says how solid
   the whole piece is. There what is there is multiplied by the colour. Without such pieces there is no second picture.
4. It lays the shadow on the picture: one draw for each kind of mark.

```cpp
#include "septim/shadows/People.h"

using namespace septim::shadows;

// All places are less the eye. `view` is "to screen" from there, row by row, just as the world was drawn.
Around around{};
std::copy(player, player + 3, around.player);
std::copy(toSun, toSun + 3, around.toSun); // Indoors: against the way of the light of the room.
std::copy(sunColour, sunColour + 3, around.sunColour);
around.lamps = lamps.data();
around.lampCount = lamps.size();

Thrown thrown[MOST_SLOTS];
const std::uint32_t count = throwers.Choose(people.data(), people.size(), around, indoors ? 4 : 2, seconds, thrown);

PersonRows rows(memoryOfThisFrame, size); // Mapped memory of the card, bound as set 0.
const std::uint32_t light = rows.Put(lightOfThisFrame); // The common::Light of the ground: for its fog.
for (std::uint32_t i = 0; i < count; ++i)
{
    const Thrown& t = thrown[i];
    const Part part = PartOf(t, view, viewport); // The viewport of the world.
    if (!(t.strength > 0) || part.width == 0)
        continue;
    float toOutline[4][4];
    SetOutline(toOutline, t);
    const bool veils = DrawOutline(people[t.person], toOutline, picturesOf[t.slot]); // Step 3, of the program.

    Look look;
    look.side = 1024;
    look.softness = softnessOfTheMenu; // 0 to 1.
    look.veils = veils;
    look.lowest = waterHeight - eye[2]; // Only where there is water.
    PersonNumbers numbers{rows.Put(ShadowOf(t, view, look)), fog ? light : NONE, On::Things};
    vkCmdSetScissor(...part...);
    Lay(numbers, MARK_THING); // Push constants, the stencil reference, and vkCmdDraw(commands, 3, 1, 0, 0).
    numbers.on = On::Ground;
    Lay(numbers, MARK_GROUND);
    if (onHimself)
    {
        numbers.on = On::Himself;
        Lay(numbers, MarkOf(t));
    }
}
```

**The pipeline of `person.frag`:**
- No corners, no depth test, no depth written. The stencil test is "equal" with `MARK_BITS` as its compare mask, and writes nothing.
- Mixed as: source x 1, and what is there x the alpha of the source. The alpha of the picture is not written.
- The viewport is that of the world, to the half pixel: from it the shader knows where a pixel lies.
- Set 0 is the buffer with the rows. Set 1 has the depth of the world at `WORLD_DEPTH`, the outline at `OUTLINE`, and the second picture at `VEILS`; without one bind any picture there.
  None is smoothed, none compares, and the edge goes on.
- The depth of the world is read while its stencil is tested: in Vulkan that is the layout `VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL`.

**Mind:**
- Take the eye as the origin of all places. Far from the middle of the world single floats are too coarse for a sharp edge.
- `Person::half` is a box around the body as it stands, sits or lies now. `round` holds the weapon as well; what lies outside of it throws nothing.
- Who leaves the list has no shadow at once. Who only becomes invisible, or mounts, stays in it with `throws` off, and his fades away. The player in first person leaves it.
- Give `seconds` as 1 in the first frame of a place, or all shadows come up slowly.
- A slot is his as long as he has a shadow, so the pictures can stay with it: at most `MOST_SLOTS`, and seldom more than were asked for.
- For horse and rider give one person whose box holds both, and draw both into the outline.

**Checked** on an RTX 3080 Laptop. `shadows_tests` has the places and tables of the game as numbers: the market at noon and at 17 h, the inn, the low sun, the end by distance;
what is left of the light is within 0.02 outdoors and 0.05 indoors. `shadows_card_tests` draws a made-up world: a shadow of 123 to 131 long where the game has 123, an edge of 2.5
and 0.5 units, one floor half ground and half thing, fog, two over each other, ten at a time, a wall, a table before the lamp, holes, veils, water. `shadows_people` makes a picture of
all that to look at.

**It costs** 0.09 ms for one shadow in that picture of 1280 x 720 with the softest edge, and 0.05 ms with a sharp one, without drawing the outline.

**Not checked:** in the game; on another card; the stencil and the mixing on the card itself, which the tests do on the processor; animals, of which no numbers are known.

## Design

- **No matrix is taken apart.** "To screen" comes ready from the game; places in the world are so large that single
  floats would lose the last bits.
- **One function for "to screen"** in all shapes, marked `precise` and `invariant`, so that a compiler does not work it out in two ways.
- **The sun needs only three rows,** 48 bytes. The fourth goes along all the same: then lamps use the same shaders.
- **Nothing is rounded in the shader.** An alpha counts as its nearest whole step, and the cut-off that the shader gets
  lies halfway between two of those: then a plain comparison says the same. `foliage` and `things` take that number from
  the same place, [Frame.h](../common/include/septim/common/Frame.h).
- **The half pixel is in the viewport.** The scissor keeps it inside the rectangle, so a kept picture beside it is not
  touched.

## Checked

On an Apple M5 Pro, through MoltenVK. `shadows_card_tests` draws made-up things, and `tools/compare_cases.py` draws the
14 recorded draws of the game that are not leaves and lets the `compare.py` of the describing side judge them:

| | Allowed | Worst of the 14 |
|---|---|---|
| Corners | 0.002 pixel, 0.000001 of depth | 0.0003 pixel, 0.00000014 |
| Pixels without holes, 13,067 in 10 draws | 1 in 200 | none missing, none extra |
| Their depth | 0.00003 | 0.0000008 |
| Pixels with holes, 1,471 in 4 draws | 1 in 10 | none missing, none extra, none with another depth |

The same corners, put through the slow calculation of `compare.py` instead of the card, are good too.

- Made up, because no recording has them: bodies with holes, every test with alphas at both sides of its border (0.4 and
  0.6 of a step from a whole one), a rectangle inside a larger picture, and a corner that must be equal to the last bit
  with and without holes.
- GitHub runs the made-up draws on Linux, on a graphics card in software.
- **Not checked:** in the game, on another real card, lamps with holes, and how much time it saves.
