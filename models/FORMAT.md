# The model and animation files (.nif, .kf)

What the reader in this folder knows of the format, and how we know it. The layout of nearly every block comes from
[niflib](https://github.com/niftools/niflib); everything was then held against the game's own files: 9612 `.nif` and 2457
`.kf` in nine archives, 1,526.9 MB together. **Every file that the game accepts, 12,063 of 12,069, is read to the last byte
and is the same when it is written back.** The other six are refused, as in the game: five are too old, and one has a kind
that the game does not know.

**Held against the present reader** (measurements of the describing side): where every block begins, how long it is, and all
values that were measured, in 633,136 blocks. 12,024 files are the same in everything. In the other 45 the game changes
something itself after reading, in files of 10.1.0.106 and 4.2.1.0 and in a flag of the textures, or it counts tangents
together with the normals.

Source tags: `[code]` from the describing side, `[niflib]` its code at commit `e29166183e23c3477fb7e08d4523dd111440947e` (BSD), checked on the files where they
have it, `[file]` found in the files by us, `[own]` our own choice. **Guess** means: it fits, but nothing proves it.

The order of the values in each block is in [Fields.h](src/Fields.h), which can be read as a table. This page has what
does not show there.

## The build of a file

1. A line of text, such as `Gamebryo File Format, Version 20.0.0.5`, and a line feed. `[niflib]`
2. The version as a number, and from 20.0.0.4 a byte that is 1 for little-endian. From 10.1.0.0 a second number, the *user
   version*: 10 or 11 in files made for this game. The number of blocks. For user version 10 and up a third version
   number and three short texts about who made the file. `[niflib]`
3. From 10.0.1.0 the names of the kinds in this file, and for each block which of them it is. `[niflib]`
4. The blocks, one after another, **without their lengths**. Up to 4.2.2.0 each begins with the name of its kind, and from
   10.0.1.0 to 10.1.0.106 with four zero bytes. `[niflib]`
5. The links to the outermost blocks. One in all files but four. `[niflib]`, `[file]`

A link is the number of a block, or -1. A text is a length and that many letters. Nothing is aligned.

| Version | User version, third number | `.nif` | `.kf` |
|---|---|---|---|
| 20.0.0.5 | 11, 11 | 1680 | |
| 20.0.0.4 | 11, 11 | 5785 | 2008 |
| 20.0.0.4 | 10, 11 | 1497 | 440 |
| 10.2.0.0 | 10, 6 to 11 | 490 | 8 |
| 10.1.0.106 | 10, 5 | 82 | 1 |
| 10.1.0.101 | 10, 4 | 8 | |
| 10.0.1.2 | | 23 | |
| 10.0.1.0 | | 41 | |
| 4.2.1.0 | | 1 | |
| 4.0.0.2, 3.3.0.13: refused | | 5 | |

The reader takes every version from 4.2.1.0 to 4.2.2.0 and from 10.0.1.0 to 20.0.0.5, with a user version up to 11. `[code]`
Those that are not in the table follow niflib and were never seen. The words `File Format` must be in the first line; the
version is that of the number after it. `[code]` Big-endian files are refused. `[own]`

## Where the files differ from niflib

All `[file]`. The number is how many files show it.

| Where | What the files have | Files |
|---|---|---|
| After the end | 8 files in `landscape/lod` go on after their last value, with what looks like the end of a longer, older file. It is kept in `Model::rest` | 8 |
| `hkPackedNiTriStripsData`, `bhkPackedNiTriStripsShape` | The list of parts stands at the end of the data, not at the start of the shape, which is always 56 bytes. Where the shape follows its data, both readings take the same bytes `[code]` | 798 blocks |
| Controllers, 10.1.0.106 | One byte more after the target, and the interpolator is there already (niflib: from 10.2.0.0) | 15 |
| Blend interpolators, 10.1.0.106 | Another, longer content: a list with an entry of 17 bytes for each source, 24 bytes, and for a transform the value and 3 bytes | 13 |
| `NiControllerSequence`, 10.1.0.106 | The extra number stands after the frequency, not before it: the frequency is then 1 in every file | 14 |
| `NiPSysEmitterCtlr` | The second interpolator is there from 10.1.0.106 | 1 |
| `NiSkinInstance` | The link to the partition is there from 10.1.0.106 | 2 |
| `NiGeomMorpherController`, `NiMorphData` | 10.2.0.0 with third number 11 is as 20.0.0.4: a list of numbers more in the first, no extra number in the second. The reader makes the cut at 10; **guess** between 9 and 11 | 3 |
| `bhkBlendCollisionObject` | Two floats more with third number 6. The reader makes the cut at 9; **guess** between 6 and 11 | 1 |
| Collision blocks that begin with links to shapes, up to 10.0.1.2 | The four zero bytes stand after those links, not in front | 6 |
| `bhkRigidBody`, up to 10.0.1.2 | Without the copy of the filter, the 12 bytes after it, the highest speeds and the penetration | 6 |
| `bhkMoppBvTreeShape`, up to 10.0.1.2 | The origin and the scale are the first 16 bytes of the code, and 32 bytes more come before the real code. 10.0.1.0 has no material | 3 |
| `bhkNiTriStripsShape`, 10.0.1.2 | Without the scale and the number after it | 2 |
| `bhkMeshShape` | 8 numbers before the list, not 9 | 1 |
| `bhkConvexSweepShape` | Not in niflib: a shape, a material, a radius of 0.1, a number that looks like an address, and two floats, always 20 and 5 | 2 |

## What the values say

- **A matrix** is stored row by row, and is multiplied with a column: `x' = m0 x + m1 y + m2 z`. Shown with the skins: the
  place of a bone times its transform in the skin must be the same for all bones. That holds, within one unit, in 1779 of
  1885 skins this way and in 171 the other way. `[file]`
- **Links** lead to a kind that belongs there in every file, those to interpolators and their data too. The reader refuses
  a file where one does not. No node contains itself or stands under two others. `[file]`
- **Turns about three axes** (type 4): the number of keys in front is 1 in every file, and says how often the three lists
  follow. The reader refuses any other number. `[code]`, `[file]`
- **-3.4028235e38** in an interpolator says that the value is not given. Controllers that wait for a manager have the
  highest float as start and the lowest as stop. `[niflib]`, `[file]`
- **A turn** and the same with all signs turned round are equal. A key more than half a turn from the one before it is turned
  round, and its first number is kept between -1 and 1. The game does so too. `[code]`
- **Other keys** are kept as the file has them: time, value, and for the types 2 and 3 what shapes the curve. A quaternion has no
  tangents, whatever its type. The files use types 1 to 5; 5 only for single numbers and yes or no. `[niflib]`, `[file]`
- **Points of 16 bits** in `NiBSplineData`: value = bias + factor * point / 32767. `[niflib]`
- **A curve that is not there** has the offset 65535 in a packed interpolator: 35,076 places, 42,949 sizes and 697 turns in the 1,843 animation files. Then
  the fixed value of the interpolator counts. 0xffffffff does not occur, and is taken in the same way. `[file]`, `[own]`
- **The names in a sequence** (which node, which controller) stand in a `NiStringPalette` from 10.2.0.0. The reader looks
  them up. The longest has 41 letters; the reader stops at 1024. `[file]`, `[own]`
- **Collision** is in the units of the physics: 7 units of the model are 1 there. `[niflib]` More under
  [What stops things](#what-stops-things).
- Some raw values, mostly in collision blocks, are leftovers from the memory of the program that made the file. `[file]`

## Pictures and the way they lie

- **The two lists of `Tangent space (binormal & tangent vectors)`:** the second goes to where the places in the picture
  grow across, and the first to where they grow down. Measured on the 89 shapes with a picture of one room, against the
  corners: the mean cosine between the two is 0.74 or more in each shape, and with the ways exchanged 0.10 at most. `[measured]`
- **Green in a bump picture (`_n`) is the lean toward the bottom of the picture,** and red that to the right. The two must
  belong to one surface with heights, and that only fits one way: of 415 bump pictures of the game 403 say this, 4 the
  other way and 8 nothing clear. `[measured]`
- So red goes with the second list and green with the first, as they stand in the file.
- **`NiAlphaProperty`:** bit 0 of the flags says that it mixes, bits 1 to 4 and 5 to 8 are the factors of the new colour and
  of what is there, bit 9 the test, 10 to 12 how it compares, and bit 13 that it is not to be sorted. `[niflib]`, from memory and not looked
  up again. The 1,312 of the game's main archive have only factors and comparisons that exist. `[file]`
  - **Bits 0 and 9** follow from the pictures. Of the 188 shapes with bit 9 and without bit 0, 177 (12ec and 32ec) have pictures that are
    empty for a third to a half in the mean, and the 15 without both have solid ones, but for one. With bit 0 a fifth to a half
    of the picture is half there, and without it a tenth at most. `[file]`
  - **Comparison 4 keeps what is above the threshold:** those 177 have it, and what is empty in their pictures has to go. `[file]`
  - The factors one by one, the other comparisons and bit 13 are not proved.
- **`clamp` of a texture:** bit 1 repeats across and bit 0 down. `[niflib]`, in the same way. It is 3 in all but 78 of 35,084 shapes `[file]`.
  - **3 repeats both ways.** Three pictures of one room, held beside the game's: where repeating matters they are 0.3 to 1.8 of 255
    off with it, and 9 to 13 without it across, down or both. `[measured]`
  - Which of the two bits is which is not proved: one shape has 2, and it goes past the edge across only, which fits; none has 1. `[file]`

## What moves

Counted in the models and animation files of the game, of Knights of the Nine and of the horse armour. [moving-models](../moving-models) rests on it.

- **The flags of a controller:** bits 1 and 2 say what happens at the end: 0 starts again, 2 stays. Bit 3: it runs by the clock of the game. Bit 0, only seen
  without bit 3: it counts from the moment it is started. Bit 5: a named animation leads it. The values are 5, 8, 12, 37, 40 and 44, and no others.
  `[file]` That these are the ways to run is chapter 5 of `animation/BEHAVIOUR.md`; which bit is which was found by counting which controllers a
  named animation leads and which run alone. `[measured]`
- **The names in a sequence** say what a track steers. The node or shape has the first; the last two differ from kind to kind: `[file]`

  | Controller | First text | Second text |
  |---|---|---|
  | `NiMaterialColorController` | `AMB`, `SPEC` or `SELF_ILLUM`, for the values 0, 2 and 3 of `color`. 1 has no name in these files | |
  | `NiTextureTransformController` | `0-0-TT_TRANSLATE_U`: whether it is a shader's picture, the slot, and the operation. `TT_TRANSLATE_U`, `TT_TRANSLATE_V` and `TT_ROTATE` are 0, 1 and 2; 3 and 4 have no name here | |
  | `NiFlipController` | The slot, as a number | |
  | `NiPSysEmitterCtlr` | The name of the source | `BirthRate` or `EmitterActive` |
  | The others of particles | The name of the source or the rule | |
  | `NiGeomMorpherController` | | The name of the shape. The first is always `Base` |

- The numbers of `color` fit the colours of the material: where 2 is steered, the first key is its shine in 7 of 7. `[measured]`
- **Operations 3 and 4** of a picture are its size across and down. Their values are always 1, so which is which rests on the order only. `[own]`
- **The top node** has a track in 386 of the 430 models with named animations, and never moves. The sequence names it as its root in 806 of 807. `[file]`
- **A skin:** a corner goes to the sum of weight * (place of the bone * transform of the bone in the skin * corner). With the bones of the same file that is the
  place of the shape itself within 1 unit in 1,557 of 1,619 skins, and within 0.1 in 1,102. The transform of the whole skin has no part in it.
  All skins have a partition: 1,933 pieces of at most 18 bones, with four weights for each corner that add up to 1 within 0.01. `[measured]`

## What stops things

Counted in the 8,026 files of the game's main archive that are read: 8,784 bodies in 6,461 files. Where a file has one body, the box around
that is within a tenth of the size of the box around what is seen in 5,219 of 5,845 files, and all of the following had to be so for that. `[file]`

- **Only `bhkRigidBodyT` uses the place and the turn it has.** In `bhkRigidBody` they are left over from something else: they lead away from
  what is seen in 3,261 of the 3,299 where they are over 5 units, by 4,400 in the mean. `[file]`
- **`bhkNiTriStripsShape` is in the units of the model,** and all other shapes in those of the physics. Its scale is 1, but for two
  files with 0 0 0, whose shapes fit without it. So it does not count. `[file]` `bhkPackedNiTriStripsShape` is not in this archive: that it is in units of
  the physics is `[niflib]`.
- **The matrix of `bhkTransformShape` and `bhkConvexTransformShape`** stands column by column, with the move as its last one. The
  fourth number of each column is no part of it: the last is 1 in 137 of 369. `[file]`
- **The radius** of a box and a hull is a skin outside the size given: 0.1, which is 0.7 of the model, or 0.02. The box of a crate is as large
  as the crate without it. That of a capsule is the capsule's own, and equal to both others in all 1,167. `[file]`
- **The order of the corners** in strips says which side is the front: it agrees with the normals of 1,642,186 triangles and not with 2,316. The
  others have no normals to compare. `[file]`
- **`motion`** is 7 for what never moves, also for 40 parts of buildings and broken chests with a weight. It is 6 for 520 without a weight,
  most of layer 2, that an animation moves; and 2, 4 or 6 for the 2,828 with a weight. `[file]`
- Shapes stand up to four deep in each other. `[file]`

## Which kinds

The reader knows 193 kinds. The files that the game accepts have 126 of them, and every block of those was read. The other 67 can only be in
files of mods, and their layout rests on niflib alone: lights of other sorts, nodes that switch between children, pictures
inside the file, particle fields, lines, older controllers, and seven kinds of collision.

What niflib knows and this reader does not, because it belongs to other games or to versions that the game does not read:
everything with a version above 20.0.0.5, the particles of before 10.0.1.0, the parts for PhysX, and the kinds of consoles.
