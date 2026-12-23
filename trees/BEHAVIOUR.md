# Trees: what the part must do

For whoever builds the tree part. This page describes behaviour only. Together with the game's own files and the
measurements that come with it, it is what you work from. Do not read Septim's or viblivion's source.

Source tags: `[code]` found in the present program by the describing side and written down as behaviour, `[measured]`
measured in the running game, `[file]` read from the game's files, `[own]` our own choice. A `[code]` fact becomes
`[measured]` once a measurement has confirmed it.

## In short

The game stores no tree models. It stores a description of each species in a `.spt` file, and a record that says which
file, which leaves, which size of distant picture and which seeds. From a file and a seed the part grows one tree:
trunk, branches and leaves, in several levels of detail, with what is needed to move it in the wind. The same input
gives the same tree, always and everywhere.

## The input

**The file.** 139 different ones: 113 in the game and 26 in the Shivering Isles, 5 to 9 KB each. `[file]` Mods add
more.

**The seed.** An unsigned 32-bit number. A record lists the seeds that may be used: 83 records have one, 57 have four
to seven, two have none and then get a random one. That makes 369 pairs of a record and a seed to check. `[file]`

**The size.** The file holds a size and a variation on it. The game multiplies both by 10 before the tree is grown,
and all results are in the units of the game, about 70 to a metre. `[code]`

**Settings from the record,** for each species: `[file]` for the values, `[code]` for the use

| Setting | In the game's records | Use |
|---|---|---|
| Smallest and largest leaf angle | 5 and 85 degrees everywhere | None that could be measured |
| Branch dimming | 0.2 to 0.5 | How dark branches get toward the inside of the tree |
| Leaf dimming | 0.5 to 0.7 | The same for leaves |
| Leaf curvature | 2.5 everywhere | Passed on to the shader, not used while growing |
| Rock and rustle speed | 1, and 1 to 1.4 | Passed on to the shader, not used while growing |
| Size of the distant picture | 130 to 3000 units | Drawn by the game. A good hint for how large the tree should be |

A dimming value or an angle outside its range (0 to 1, 0 to 90) means: use the one from the file.

## What comes out

### Branches and trunk

Levels of detail from full to coarse, as many as the file asks for. For each level a triangle list, and for each
point: position, normal, tangent, second tangent, texture coordinates, a brightness from the dimming, a wind weight
and a wind group. `[code]` for what each point holds, `[own]` for the triangle list.

A normal that cannot be computed points straight up. `[code]`

**How light the bark is.** The bare trunk, below the place where the crown begins, is in full light down to the foot. That is
what a player sees most, at eye height. Where the crown begins the bark is darkest, about as dark as the dimming allows,
and toward the top it gets lighter, up to full light. A branch is as dark at its start as the trunk is there, and in full
light at its end. `[seen]`, and `[own]` for the lowest ring of the trunk, which the present program makes dark.

### Leaves

Flat cards that turn toward the camera in the shader. Levels of detail of their own, each with its own set of leaves
and its own size factor. For each leaf: `[code]`

- the centre, a normal, a brightness, a wind weight and a wind group;
- which leaf kind it is. For each kind: the four corners of the card around its centre, and its texture coordinates;
- which half of the leaves it moves with. Species with at most three leaf pictures have two halves that move apart,
  others move as one.

A species has one to six leaf pictures; more are allowed but the game warns. Its leaf pictures lie together in one
texture that the record names, so the coordinates count within that texture. `[code]`

### Fronds

None of the 139 files has them, and the game would not draw them. `[measured]` The part leaves them out. A file that
does ask for them gives the rest of its tree and one line for the log. `[own]`

### Numbers about the tree

- Height and width of the whole tree, and the box around it.
- **Length and width of the trunk.** The game makes the trunk's collision from these two: an upright shape as long as
  the trunk and half its width as radius. It does so only for a trunk longer than 64 units. They therefore count as
  much as the look of the tree. `[code]`
- For some species the game has a collision of its own in a separate file. It then uses the trunk's two numbers only
  for trees that stand scaled. The part always gives them. `[code]`
- Shapes around the crown, from the file. All files of the game have one upright cylinder and one ball. `[file]` A
  cylinder has a radius and then a height, counted from its lowest point. Arrows and the camera use these shapes.
  `[code]`

### Names

The names of the bark and leaf pictures as the file holds them. The game puts its own folder in front. `[code]`

## Levels of detail and distance

- A tree is at its fullest closer than 2048 units and gone at 16,384; both follow the player's setting for trees.
  Between the two, one number runs from 1 to 0. `[code]`
- Branches show one level at a time. Leaves fade from one level to the next, so for a moment two levels are visible,
  each with its own strength. Near the far end the distant picture fades in while the branches fade out. `[code]`
- The part answers for one number between 0 and 1: which branch level, which one or two leaf levels, and how strong
  each of them and the picture is. That must be quick: it is asked for every visible tree in every frame. `[own]`

## Wind

The game moves the trees in its shaders. The part does nothing per frame; it only supplies weights when a tree is
grown. `[code]`

- There are four wind groups. The game turns each group a little, around the foot of the tree, by its own slow wave.
  The strength follows the weather and is zero indoors.
- A point's wind weight says how much of its group's turn it follows: 0 at the foot, more toward the ends of the
  branches.
- Leaves also rock and rustle around their own centre. The strength of both comes from the file.
- A branch and the leaves on it have the same group and nearly the same weight. Otherwise leaves come loose in a
  storm.

## Growing: what matters most

**The game must feel the same; it need not look exactly the same.** The new trees are the same species at the same places, about
as large, in woods as dense. They may differ in their branches. **As good as the original is
enough, better is welcome, worse is not allowed.** The freedom is there to make this part simpler to build.

- **Where the exact tree comes for free, take it.** The random numbers of the original are known (`GROWING.md`), so much may
  fall into place by itself. Do not chase the last hundredths: if an order of numbers or a detail stays hidden, choose what
  looks best and is simplest, and write that down as `[own]`.
- **Not required, welcome when it costs little:** rounder trunks and branches, bark that does not stretch, fuller crowns up
  close, and levels of detail that change without a jump. Cost no more than the present trees.
- **What would make them worse,** and so must not happen: gaps or folds at joints, leaves that float loose, bare or
  lopsided crowns, visible jumps, trees that stand stiff or shake in the wind.
- **The limits:** height within 10%, width within 15%. The radius of the trunk within 10%, and the trunk is where it is drawn,
  because the game makes its collision from the trunk's length and width. The crown's shapes come from the file.
- The game's distant pictures show the original trees. When a player walks up to one, the tree appears at the same place and
  about the same size, without a disturbing jump.
- The overlap of the outlines is information, not a limit.
- The same file, size and seed always give the same tree, on every platform. That stays exact: players in one game must see
  the same trees.
- Growing happens while the player walks, on a thread of its own. The part keeps no global state, so several trees can
  grow at once, and the result does not depend on how many.
- After growing, only the result is kept. The game keeps one tree per record and seed and places it many times, turned
  and scaled.

## What the values in a file do

[MEASURED.md](MEASURED.md) says it for nearly all of them, and which files the present program accepts. The meanings are not
looked up in the old library, because nothing from its source is passed on: they were found by changing one value at a time.
A value that is still unclear gets a question in `QUESTIONS.md`, and then a measurement.

## Damaged files

A file that is cut off, empty or no tree file gives an error with a reason for the log. A valid file with a species
the game never had, from a mod, gives a tree. Nothing in a file may lead to a crash, an endless loop or an
unreasonable amount of memory: at most 100,000 points per level. `[own]`

## Not part of the work

Drawing, shaders, textures, the distant pictures, shadows on the ground under a tree, and where trees stand.

## Coming

Measurements of all 369 trees: height, width, trunk, number of leaves, wind weights at some points and outlines from
eight directions. They come as numbers, without the trees themselves.
