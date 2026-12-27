# Things and bodies in the picture: what the part must do

Written by the builder in own words, after the first version of the describing side (24 December 2026). Where that differs from this
page, it counts.

Marks: `[code]` found in the present program by the describing side, `[counted]` counted in recordings of the running game,
`[card]` seen in pictures that the graphics card made, `[point]` measured by the describing side on single points with a known light,
`[tried]` found by the builder: the recorded draws come out right this way and not another, `[own]` our choice.

## In short

Walls, houses, stones, furniture, weapons, animals, people and what they wear: most of what is drawn. One pair of shaders does
all of it, in one draw for a thing. `[own]`

Not its work: trunks and leaves (`foliage`), shadow maps (`shadows`), the rows of a mesh (`geometry`), ground and water, and what reads the shadow maps.

## Light

Colours are light and may be far above 1. They are handed on like that. `[code]`

- **The sun** goes by the cosine of the angle between the way a spot faces and the sun: nothing from behind. `[point]`
- **A lamp** does the same by its angle, times 1 less the square of the distance as a part of its reach: 0.75 at half its reach. `[point]`
- **The sky** gives the same on every side and does not notice bumps. It may be a little below 0 in a dark mood, and takes from the
  other light then; the sum is never below 0. `[point]`
- **A lamp flickers** when its record says so, each by itself: between 0.75 and 0.91 of its full light, 0.82 on average, half of the time between 0.79 and
  0.85, and never all of it. The slow kind (0x40) passes its average 2.7 times a second and the other (0x8) 5.3 times, without a fixed beat and without jumps. The
  program works out the number. `[measured]`
- **A lamp stands** at the node `AttachLight` of its model, moved and scaled with the thing, or else at the place of the thing. Its fade multiplies its
  light and counts as 1 above 1. Its falloff does nothing. `[measured]`
- Lights add up and nothing is held at 1. `[point]` All lamps are in one draw, where the game takes several. `[own]`
  In the original look of the old game sky, own light and lamps together are at most 1 for each colour, before the picture; in its default look there is no such
  limit: own light 1 and a lamp of 0.34 gave 1.34 there. `[measured]` That this part has none is a choice.

**Bumps.** The bump picture says for each pixel which way it faces: half is nothing, red goes to the right in the picture on the
surface, green to the bottom of the picture, blue straight out. Of 415 bump pictures 403 have green down, 4 the other way, and 8 are
unclear `[measured]`. Only the direction counts. A bump can see the sun although the surface looks away. `[point]`

**The way to a light belongs to the corners.** Each corner measures it against its own right, up and facing, as they are, and makes
what comes out 1 long. `[tried]` In between it is spread and gets shorter. The spots of the bump picture are per pixel.

- **For the sun it is not made 1 long again,** or a rock with few corners is 10 % too bright. `[card]` In the middle between two corners that are
  turned outward by 20, 40 and 60 degrees, a sun straight above gives 0.94, 0.77 and 0.50. `[point]`
- **For a lamp it is a direction only.** How strong the lamp is comes from its distance and its light alone. A lamp 100 above the middle of a flat floor
  gives the same there, however far away the corners are, and also when they are turned outward. That holds for skin and for further
  lamps too. `[point]`

**Glow.** A second picture says where the thing gives light of its own, and a colour of the material how much. It comes on top of the
other light and takes the colour of the thing like that. `[point]` Own light without such a picture belongs in the light of the sky, and the
program puts it there. `[code]`

**Colour.** The light times the picture, times the corner colour if the thing says that it has those. `[point]`

## Shine

A bright spot where the eye sees a light mirrored: the cosine between the way a spot faces and the way in the middle between eye and
light, to a power that belongs to the material. `[point]`

- That middle way belongs to the corners as well. In between it **is** made 1 long again. `[tried]`
- Times the alpha of the bump picture, times the light, and at most 1 for each colour and each light. For a lamp the distance counts as for its
  light, before it is held at 1. `[point]`
- A thing says how much of its shine is left, 0 to 1. For the sun and for every lamp that makes the light weaker that shines, before the 1
  where it is held; the light itself stays. So a light of 2 with half left still gives all of its shine. `[point]`
- **How much is left** the program works out, once for a whole shape, by the way from the eye to the edge of the ball around it: all of it up to 750
  units, nothing from 1050 on, and a straight line in between. Those are the settings of the original pictures; with the default ones it is 1000 and 1300.
  `[measured]`
- **Which things shine:** those whose bump picture has an alpha: DXT3, DXT5 and plain pictures of 32 bits. Not with DXT1 or 24 bits. The colours that a
  material has for this, and the mark in a model that switches shine on or off, do nothing. `[measured]`
- **Glossiness 0** is a shine that is equally strong wherever the lamp reaches, as any number to the power 0 is 1. `[measured]`
- It comes on top: neither the picture nor the corner colour counts. Sky and glow give none. `[point]`
- Where the light goes down it ends: all of it up to about 73 degrees, half at 90, nothing from 120. The game has a step at 78; here
  it is smooth. `[point]` `[own]`

## All lamps at once

What mixes with the background, what the makers of the game marked for it, and what changes its shape get the same light, with one difference: the
ways to the lights and the eye are worked out at each pixel. `[card]`

- Right, up, facing and the place are spread between the corners. At the pixel right, up and facing are each made 1 long again, and so is every
  way that is measured against them. `[tried]` With the ways of the corners two of the six recorded draws are wrong, and without making the
  three 1 long again two as well.
- For other things it is the other way round: they keep the ways of the corners, or they get too bright. `[card]`
- The game takes at most three lamps; here it is eight. `[own]` The end of the shine and its most of 1 are those of a plain thing. `[own]`

## Stone with depth

Walls and paving whose holes seem deep. The alpha of the colour picture is a height: 1 is the front of the stone, 0 the bottom of a joint.

- Before all else the place in the pictures moves: (height - 0.5) x 0.04 of the picture, times how far the way to the eye points to the
  right of the surface, and up for the other direction. So never more than 2 hundredths, and nothing for the middle height. `[point]`
- Eye to the right: larger across. Eye to the up side: larger down. `[point]`
- The height is read once, where nothing has moved. `[card]` The way to the eye comes from the corners and is made 1 long again. `[card]`
- Colour, bumps, shine and glow are read at the moved place. `[point]` For glow that is our choice. `[own]`
- The corner has not moved: lamps, fog and shadows are those of the flat surface. `[point]`
- The height makes no holes and is no alpha: what comes out is "solid" alone. `[point]`
- All else is as for a plain thing, on bodies too. `[own]`

## Skin

A plain thing, with a soft light along its edges and two pictures that make each face its own. `[point]` Some of it shines. `[code]`

- **Light along the edge:** the sun, and every lamp by its distance, gives half of its light more times the third power of 1 less the cosine between the
  way a spot faces and the way to the eye. So 0.06 at 60 degrees, 0.14 at 70 and 0.5 at 90 and beyond. Bumps count. It does not matter
  where the light stands: a sun behind the person gives it too. The sky gives none. `[point]`
- **Face tone** is added to the colour, or taken away: twice the picture less 1. Nothing changes at 0.5, and no colour goes below 0. `[point]`
- **Face detail** multiplies: four times the picture. Nothing changes at 0.25. `[point]`
- The tone comes first, then the detail, the corner colour, the light and the fog. Alpha is that of the colour picture times "solid". `[point]`
- **Shine** is there when the program says so, as with any other thing: for a head when its bump picture has an alpha. It is that of a plain thing by
  all the rules under "Shine", from the sun and from every lamp. It comes on top of the finished skin: face tone, face detail, colour and corner
  colour do not count for it. The light along the edge stays as it is and gives none. Fog goes over all of it. `[code]`
- All lamps are in one draw with the colour, where the game lays down the light first and the colour in a later draw. `[own]`
- The ways of the light and to the eye come from the corners. At each pixel is as good. `[own]`

## Hair

A plain thing in the light of the sun, the sky and the lamps, with the ways of the light worked out at each pixel. `[code]`

- **Colour:** a layer lies over the colour picture, by the alpha of the layer. Then times two times the hair colour of the person: 0.5 changes nothing. `[point]`
- **The green of the corner colour** says how much a corner is hair: at 0 the hair colour does nothing, and there are no bands, as on a ribbon. Red and blue
  do not count. `[point]`
- **Bands of shine** come on top and do not take the colour. For them the hair is smoother than its bumps: the way the bump faces, with 2 added straight out,
  made 1 long again. `[point]` Two numbers count, never below 0: how much that way looks to the light, and how much to the middle between light and eye.
- **The sun gives two bands,** read from the alpha of a fixed picture of the game, the first number across and the second down. The first band is 0.7 of
  it, in the colour of the sun. The second faces 3 degrees further from the right, is all of it, and takes the hair colour as well. `[point]`
- **A lamp gives one:** 0.7 times the thirtieth power of 1 less the difference of the two numbers, in the colour of the lamp. `[point]`
- All bands go by how much the surface without bumps looks to the light, by the alpha of the bump picture and by the green of the corner. They are not held at 1. `[point]`
- **Alpha** is that of the colour picture times "solid", not that of the layer. Hair mixes. Fog goes over all of it. `[point]`

## Eyes

The eye itself is a plain thing. On top comes a draw that adds what it mirrors: two soft white dots.

- **The ball of the eye** faces from its middle to the spot, whatever the mesh says. All of it is worked out in the world, so the dots stay where they
  are when the head turns. `[point]`
- What is looked up in the mirror picture, a cube, is the way to the eye that looks, mirrored in the ball. `[point]`
- **Only where the eye looks at you:** all of it up to 18 degrees between those two ways, a half near 29, nothing from 37 on. `[point]`
- Times three, the light, a strength, the alpha of the picture of the eye, and the corner colour when it has one. No sky, lamps or fog. `[point]`
- How the ball faces, the way to the eye and what is left are worked out at the corners and spread; the way to the eye is made 1 long again at the
  pixel. `[card]`

## The shadow of tree crowns

For the old look only, and off unless the program asks for it. The two pictures, the sum and where they are read stand in
[ground/BEHAVIOUR.md](../ground/BEHAVIOUR.md#the-shadow-of-tree-crowns). For each colour some of the sun is left, and with that:

    colour = without the sun + what is left x (with the whole sun - without the sun)

- **All that comes from the sun gets less:** its light, its shine and, on skin, its light along the edge. `[point]` The shine is held at 1 first and gets less
  after that. `[code]` Fog comes over the result.
- **Nothing else does:** the sky, glow, and the light of lamps `[point]`; the shine of lamps, and what an eye or a thing mirrors `[code]`.
- **Where:** at the place in the world where the corner is drawn, for a body after its bones. `[point]` So a thing that moves goes through a
  pattern that lies still. For stone with depth it is the surface, and not where its picture is read. `[code]`
- **Not for** hair, nor indoors, nor in a world without trees. Eyes and clothes have it. `[code]`

In the old game a thing that is made larger or smaller has its shadow a little beside the true place, and larger or smaller. Here it lies right. `[own]`

## Fog

From its near to its far end the thing gives way to the colour of the fog, light, shine and glow alike. Alpha does not change. The distance
is taken after the camera, where the edges are pulled outward: at the edge of the picture there is more fog. Everything around does
the same, so a thing must too. `[point]` A thing says whether it takes fog.

## What a program hangs in

The sun's shadow takes light and shine; light of the sky by direction comes in place of the plain one; light from below is added. `[own]` As
in `foliage`, there is a call before everything else and one after it, and a shadow is told how much it can take. `[code]`

- **Light from below,** that of lava, does not notice bumps. It goes by the way the surface faces, on the side that is seen. `[code]`
- **The end** hears the sun's light after its shadow, all light, how much of the sun the shadow left, and how far away the pixel is. Glow counts
  in all light. `[code]`
- **The dark of corners** is taken off the light of the sky alone, so never off the glow. `[code]`
- **What counts once for a pixel,** the light of the sky, that from below and the end, is not in a draw that is added on top. `[code]`

## Holes, fading and backs

- **Alpha:** that of the picture times "solid", which is 1 for a normal thing and less while it fades. Neither changes the colour; the card
  mixes. The alpha of the corner colour does not count. `[point]`
- **Holes:** a pixel counts when the alpha of the picture times 255, rounded to the nearest whole number, is above the cut-off. `[point]` `[code]` "Solid" does not count for that, so a
  thing that fades keeps its holes as they are. In the game it does count, and a thing with a cut-off of 128 is gone at half. `[code]` `[own]`
- **The back** of a triangle is the side whose corners run with the clock, turned round for every second triangle of a strip. It is only
  drawn when the draw asks for it. `[card]`

## Bodies

Each corner goes along with four of at most 18 bones: three weights, and the rest for the fourth. Its right, up and facing turn along, and
only their direction counts: bones may be stretched. `[counted]` `[point]` Sun, lamps and eye are given as seen from the body.

## Every draw puts a corner on the same spot

Draws that come on top of a thing are tested for "the same depth", so the place of a corner is worked out in one way for all, to the last
bit. `[code]` As long as one draw of a thing is old, all of them must stay old.

## How good is good enough

The limits of the describing side `[own]`, as parts of the middle brightness; in brackets for pieces under 500 pixels:

| | Allowed |
|---|---:|
| Covered pixels that differ | 1 % (3 %), with holes 5 % |
| The colour of the whole | 3.5 % (5 %) |
| Blocks of 8 x 8 pixels | 4 % (7 %) |
| Single pixels | 10 % (12 %) |
| Corners | 0.01 pixel |
| Single points, of the brightest light | 2 %; 20 % where the shine ends |
