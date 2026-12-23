# The tree file format (.spt)

What the reader in this folder knows of the format, and how we know it. Everything here was found in the game's own files:
113 in `Oblivion - Meshes.bsa` and 26 in `DLCShiveringIsles - Meshes.bsa`, 919,129 bytes together. All 139 are read to
the last byte, and written back they are the same, byte for byte.

Source tags: `[file]` read from the files by us, `[byro]` found by ByroRedux in the files (see below) and checked by us on
all 139, `[doc]` public documentation, `[own]` our own choice. **Guess** means: it fits, but nothing proves it.

`[byro]` is `crates/spt/docs/format-notes.md` and `crates/spt/src/tag.rs` of
[ByroRedux](https://github.com/matiaszanolli/ByroRedux), MIT, at commit `9bbc76bc88a1bee7d68e27569f40b5f1b87b4d4a` of
2026-11-18. **Do not use a later one:** from 2026-11-28 its notes also rest on those of a project under the GPL.

## The build of a file

- A file is a row of values. Each starts with a tag, a 32-bit number that says what follows. The size follows from the
  tag; the file does not give it. `[byro]`
- All numbers are little-endian, and nothing is aligned. `[byro]`
- The first value is tag 1000, the text `__IdvSpt_02_`. `[byro]`
- The order of the tags is the same in all 139 files. Only the number of repeated blocks differs, section 12000 is in 9
  files, and the last three values are missing in 2 (`shrubdeadbush`, `treekvatchburnt`). `[file]`
- There is no mesh in a file, only what is needed to grow one. `[byro]`

| Kind | Bytes after the tag | Source |
|---|---|---|
| mark | none; begins or ends a section | `[byro]` |
| byte | 1, always 0 or 1 | `[byro]` |
| uint32, float | 4 | `[byro]` for the size, `[file]` for which of the two |
| 3, 8 or 13 floats | 12, 32 or 52 | `[byro]`, tag 20005 `[file]` |
| text | a uint32 with the length, then the letters, without a zero at the end | `[byro]` |
| corners | a uint32 with the number, then 8 floats for each | `[byro]` |
| curve | a text, see below | `[byro]` |

Everything from tag 14000 on is `[file]`: the ByroRedux notes stop there. In three places our files say something else
than those notes: tag 13001 is a mark and no text, 13005 is always a curve and never a mark, and 13008 has 4 bytes and
not 11. With that, no tag needs a guess about its size. `[file]`

## The order

`( ... )` is a section between two marks, `*` a repeated block. `[file]`

    1000
    1002 ( 2000 2001 2002 2003 2005 2006 2007
           1014 = number of branch levels, then for each 1016 ( 6000 to 6017 ) 1017
           1015 ) 1003
    1004 ( 3000 3001 3002 3003 3004 3009 3010 3005 3006 3007 3008
           1009 ( 1006 = number of leaf kinds, then for each 1007 ( 4000 to 4007 ) 1008 ) 1010 ) 1005
    1011 ( 5000 to 5006 ) 1012
    1001
    8000 ( 8002 to 8009 ) 8001
    9000 ( 9002 9003 9004 9009 9005 ( 9007 9008 9010 9011 9012 9013 9014 ) 9006 ) 9001
    11000 ( 11002 ) 11001
    10000 ( 10002 10003 10004 ) 10001
    12000 ( 12003 12002 ) 12001                         in 9 files only
    13000 ( 13002 13003 13004 13005 13006 13007 13009 13010 13011 13012 13013 14007 14008
            13008 = number of frond kinds, then for each 14000 ( 14002 to 14006 ) 14001 ) 13001
    15000 ( 15002 15003 )* 15001                        once for each branch level
    16000 ( 16002 to 16012 )* 16001                     once for each branch level
    16013 16014
    18000 ( 18002 to 18005 ) 18001
    19000 ( 19002 ) 19001
    20000 ( 20002 to 20005 ) 20001
    21000 21001 22000                                   not in 2 files

## Curves

    BezierSpline <low>\t<high>\t<variation>\n{\n\n\t<number of points>\n
    \t<x> <y> <direction x> <direction y> <weight>\n      once for each point
    \n}\n

- The text has this form in all 4,999 curves, with 2 to 6 points. `[byro]` for the form, `[file]` for the numbers
- `x` rises from exactly 0 to exactly 1. The direction has length 1. `y` is mostly between 0 and 1, but goes outside it in
  324 of the 4,860 curves of the branch levels. The weight goes up to 3.6. `[file]`
- `low` is not above `high`, except for the radius (6005) in 75 blocks. `[file]`
- **Guess:** the value at `x` is `low + y * (high - low)`, plus or minus something of `variation`. How the direction and
  the weight bend the line is not known.
- Numbers have at most six digits, and an exponent has three, as in `-1.2e-008`. `[file]`

## Values with a meaning

| Tag | Name in the reader | What it is, and why we think so |
|---|---|---|
| 2000 | `barkPicture` | A path on the maker's computer; "bark" is in the name in 138 of 139 files. `[byro]` |
| 2005 | `seed` | In 130 of the game's 142 tree records it is one of the seeds the record lists. `[file]`, `[doc]` for the record |
| 2006 | `size` | See "Length and size" below. `[file]` |
| 2007 | `sizeVariation` | Follows the size, 0 to 20, never larger than the size. BEHAVIOUR.md says that the file holds a size and a variation. `[file]` |
| 1014, 1006, 13008 | the length of a list | Equal to the number of blocks that follow, always. `[file]` |
| 6004 | `length` | See "Length and size" below. `[file]` |
| 6005 | `radius` | **Not certain.** 0.004 to 0.045 in nine of ten trunks. Size times this value for the trunk follows the size of the distant picture better (correlation 0.85) than the size alone (0.53). `[file]` |
| 6008 | `sides` | A whole number, never below 3, highest in the trunk of most trees. `[file]` |
| 6009 | `segments` | **Not certain.** A whole number, never below 1, 1 to 30. `[file]` |
| 6012 | `children` | 0 in the last block always. Besides that only 0 in block 2 of five trees: the burnt one of Kvatch, and `dtree01`, `02`, `04` and `10`, which each have a second file with `leaves` in its name. So on block 2 the leaves grow. `[file]` |
| 4003 | `picture` | A path on the maker's computer to a leaf picture. `[byro]` |
| 4005, 4006 | `relativeSize`, `size` | Width, height and 0. For 263 of 465 leaf kinds the second is exactly the first times the size of the tree. Which one counts is not known. `[file]` |
| 10002 | `texturePlaces.leaves` | Four corners for each leaf kind, in the order of the kinds, or none at all (12 files). For a straight picture: right top, left top, left bottom, right bottom. The height counts from below. `[file]` |
| 10003 | `texturePlaces.fronds` | The same for the frond picture: one in 39 files, none in 100. `[file]` |
| 12002 | `balls` | Centre and radius. BEHAVIOUR.md names a ball as a possible shape. `[file]` |
| 12003 | `cylinders` | Position, radius and height. **Guess** for the order of the last two: 2.3 and 14 for the same shrubs. `[file]` |
| 14002 | `fronds.kinds[].picture` | Name of a frond picture, `DefaultFrond.tga` in 30 files. `[file]` |
| 20002 | `leafTexture` | Name without extension; not empty in 24 files. In 8 it is the leaf texture that the game's record names, in most others the same with another season. `[file]` |

### Length and size

The size times ten, times the `high` of `length` in blocks 0 and 1 together, follows the largest side of the distant
picture in the game's record (`BNAM` `[doc]`) over all 142 records: correlation 0.95, and the picture is 0.92 times as
large in the middle case. So lengths are a part of the tree's size, and the factor of 10 in BEHAVIOUR.md fits. `[file]`

### The order of the branch levels

Block 0 is the trunk, block 1 its branches, and so on. `length` in block 0 is the largest of all in 74 of the 97 trees,
and at most a tenth of the size in 34 of the 42 shrubs and bushes. Block 1 is at least as long as block 2 in 130 of 139
files. The numbers of children fit the same order. `[file]`

The last block has no children: it describes the twigs under the leaves (GROWING.md). All its values are the same in every file or one of two
variants, except for `length`, with 40 variants, and 6014, with 3. `[file]`

## Values without a meaning yet

What is known of how they are used in growing is in [GROWING.md](GROWING.md). The reader keeps most of them under the
name `raw` and the tag. "Seen" is what the 139 files hold; larger numbers are rounded.
A value that is 0 in every file is called uint32, but could be a float.

| Tag | Kind | Seen | Remarks |
|---|---|---|---|
| 2001 | float | 300 to 1100 | Always larger than 2003. |
| 2002 | byte | 0 |  |
| 2003 | float | 75 to 100 | 75 or 100, not exactly. |
| 3000 | float | 0.1 to 0.9 | `blossomsFrom`, see [GROWING.md](GROWING.md) |
| 3001 | uint32 | 0, 1 | `lightFrom`, see [GROWING.md](GROWING.md) |
| 3002 | float | 0.1 to 0.9 | `blossomChance`, see [GROWING.md](GROWING.md) |
| 3003 | byte | 0, 1 | 1 in the same 11 files as 3004 = 0.8, 3005 = 0.3, 3006 = 1, 5000 and 5003 not zero. |
| 3004 | float | -1, 0.8 |  |
| 3005 | float | -1, 0.3 |  |
| 3006 | byte | 0, 1 |  |
| 3007 | float | 0 to 0.6 | `spacing`, see [GROWING.md](GROWING.md) |
| 3008 | uint32 | 1, 2 | `spacingWithin`, see [GROWING.md](GROWING.md) |
| 3009 | byte | 1 | `darkened`, see [GROWING.md](GROWING.md) |
| 3010 | float | 0 to 1 | `dimming`, see [GROWING.md](GROWING.md) |
| 4000 | byte | 0, 1 | `blossom`, see [GROWING.md](GROWING.md) |
| 4001 | 3 floats | 1 1 1 | `colour`, see [GROWING.md](GROWING.md) |
| 4002 | float | 0 to 0.65 | `lightVariation`, see [GROWING.md](GROWING.md) |
| 4004 | 3 floats | 0 to 1 | `middle`, see [GROWING.md](GROWING.md) |
| 4007 | float | 0.332 to 5.565 | Mostly a whole number of 1/256. Guess: from the size of a picture. |
| 5000 | 3 floats | 0 0 0 or 1 0 0 |  |
| 5001 | 3 floats | 0 0 0 |  |
| 5002 | 3 floats | -33.75 to 33.75 |  |
| 5003 | 3 floats | 0 0 0 or 0.5 0.5 0 |  |
| 5004 | 3 floats | 0 to 1.6 |  |
| 5005 | float | 0, 0.05, 0.1, 0.15, 0.25 |  |
| 5006 | byte | 1 |  |
| 6000 | curve | low 0 to 0, high 1 to 100, variation 0 to 90 | `bend`, see [GROWING.md](GROWING.md) |
| 6001 | curve | low 0 to 90, high 0 to 90, variation 0 to 1 | `straightenStrength`, see [GROWING.md](GROWING.md) |
| 6002 | curve | low 0 to 3.5, high 0 to 3.5, variation 0 to 0.15 | `wind`, see [GROWING.md](GROWING.md) |
| 6003 | curve | low 0 to 0, high 1 to 1, variation 0 to 0.06 | `windAlong`, see [GROWING.md](GROWING.md) |
| 6006 | curve | low 0 to 0, high 1 to 1, variation 0 to 0.01 | `radiusAlong`, see [GROWING.md](GROWING.md) |
| 6007 | curve | low -90 to 90, high -90 to 225, variation 0 to 15 | `startAngle`, see [GROWING.md](GROWING.md) |
| 6010 | float | 0 to 0.9 | `childrenFrom`, see [GROWING.md](GROWING.md) |
| 6011 | float | 0 to 1 | `childrenTo`, see [GROWING.md](GROWING.md) |
| 6013 | float | 0.1 to 8 | `repeatAcross`, see [GROWING.md](GROWING.md) |
| 6014 | float | 0.1 to 40 | `repeatAlong`, see [GROWING.md](GROWING.md) |
| 6015 | byte | 0, 1 | 0 in 3 blocks only. |
| 6016 | byte | 0, 1 | `repeatAlongWhole`, see [GROWING.md](GROWING.md) |
| 6017 | curve | low 0 to 0, high 1 to 1, variation 0 to 0.4 | `straighten`, see [GROWING.md](GROWING.md) |
| 8002 | uint32 | 0 |  |
| 8003 | 13 floats | 5 different sets | See "Three surfaces" below. |
| 8004 | uint32 | 0, 1 |  |
| 8005 | 13 floats | 7 different sets | See "Three surfaces" below. |
| 8006 | float | 0, 0.5, 1 |  |
| 8007 | uint32 | 0, 1, 2, 3 |  |
| 8008 | uint32 | 0, 1 |  |
| 8009 | 13 floats | 2 different sets | See "Three surfaces" below. |
| 9002 | uint32 | 1, 2 |  |
| 9003 | float | 0.05, 0.07, 0.1 | `fade`, see [GROWING.md](GROWING.md) |
| 9004 | float | 0.7 to 3 |  |
| 9007 | uint32 | 2, 3, 4 | `branchLevels`, see [GROWING.md](GROWING.md) |
| 9008 | float | 0 to 0.95 | `coarseBranches`, see [GROWING.md](GROWING.md) |
| 9009 | float | 0.1 to 1 | `leafGrowth`, see [GROWING.md](GROWING.md) |
| 9010 | float | 0 to 0.7 | `fewerLeaves`, see [GROWING.md](GROWING.md) |
| 9011 | uint32 | 1, 2, 3, 4 | `leafLevels`, see [GROWING.md](GROWING.md) |
| 9012 | float | 0.2 to 1 | `fineBranches`, see [GROWING.md](GROWING.md) |
| 9013 | float | 0, 0.1 |  |
| 9014 | float | 0 to 0.8 |  |
| 10004 | corners | always empty | |
| 11002 | uint32 | 0, 1, 2 | `windLevel`, see [GROWING.md](GROWING.md) |
| 13002 | uint32 | 1, 2 |  |
| 13003 | uint32 | 0, 1 | 1 in the same 19 files as 13006 = 2 and 14007 = 1. |
| 13004 | uint32 | 1, 2 |  |
| 13005 | curve | low 0 to 0, high 1 to 1, variation 0 to 0 |  |
| 13006 | uint32 | 2, 6 |  |
| 13007 | byte | 0 |  |
| 13009 | uint32 | 2, 3, 4 |  |
| 13010 | float | 1 |  |
| 13011 | uint32 | 0 |  |
| 13012 | uint32 | 0 |  |
| 13013 | float | 0, 0.05, 0.5, 0.9 |  |
| 14003 | float | 0.5, 1, 1.399, 1.438, 1.707 |  |
| 14004 | float | 0.6, 1, 1.1 |  |
| 14005 | float | 0, 45 | Guess: an angle in degrees. Not zero in 15 files. |
| 14006 | float | 0, 45, 90 | Guess: an angle in degrees. |
| 14007 | uint32 | 1, 3 | 1 or 3, together with 13006 = 2 or 6. |
| 14008 | uint32 | 1 |  |
| 15002 | byte | 0, 1 | `shiftAlong`, see [GROWING.md](GROWING.md) |
| 15003 | float | 0 to 6 | `twist`, see [GROWING.md](GROWING.md) |
| 16002 | float | 0 to 4 | `ringPower`, see [GROWING.md](GROWING.md) |
| 16003 | uint32 | 0 to 38 | `bulges`, see [GROWING.md](GROWING.md) |
| 16004 | float | 0.7 to 4 | `bulgeSpread`, see [GROWING.md](GROWING.md) |
| 16005 | float | 20 to 60 | `bulgeWidth`, see [GROWING.md](GROWING.md) |
| 16006 | float | 0, 2, 5, 10, 20 | `bulgeWidthVariation`, see [GROWING.md](GROWING.md) |
| 16007 | float | 0.15 to 3 | `bulgeRoundness`, see [GROWING.md](GROWING.md) |
| 16008 | float | 0.3 to 3.5 | `bulgeHeight`, see [GROWING.md](GROWING.md) |
| 16009 | float | 0, 0.1, 0.2, 0.25, 0.5 | `bulgeHeightVariation`, see [GROWING.md](GROWING.md) |
| 16010 | float | 0.03 to 8 | `bulgeLength`, see [GROWING.md](GROWING.md) |
| 16011 | float | 0 to 9 | `bulgeLengthVariation`, see [GROWING.md](GROWING.md) |
| 16012 | float | 1 to 15 | `bulgeSlope`, see [GROWING.md](GROWING.md) |
| 16013 | uint32 | 444 to 32510 | `bulgeSeed`, see [GROWING.md](GROWING.md) |
| 16014 | float | 0.05 to 0.5 |  |
| 18002 | 3 floats | 0 0 0 |  |
| 18003 | 3 floats | 0 0 0 |  |
| 18004 | 3 floats | 0 0 0 |  |
| 18005 | text | always empty | |
| 19002 | text | always empty | `crownText`, see below |
| 20003 | byte | 0, 1 | 1 in the two redwoods only. |
| 20004 | byte | 0, 1 | 1 in the two redwoods only. |
| 20005 | 8 floats | 1 1 0 1 0 0 1 0 | The four corners of a whole picture. |
| 21000 | float | 0.25, 1 | `rock`, see [GROWING.md](GROWING.md) |
| 21001 | float | 0.25 to 1 | `rustle`, see [GROWING.md](GROWING.md) |
| 22000 | byte | 0, 1 | `branchesMove`, see [GROWING.md](GROWING.md) |

**Three surfaces.** 8003, 8005 and 8009 are 13 floats: four times three equal numbers from 0 to 1, then one
number from 0 to 128. **Guess:** four colours and a strength of the shine, for branches, leaves and fronds.

## Damaged files

`[own]`, unless said otherwise.

- The order above is required. An unknown tag has an unknown size, so nothing after it can be read: it gives an error.
- An error says at which byte it went wrong and what was expected there.
- A list or a text must fit in the rest of the file before memory is taken for it.
- A float must be a number: no infinity and no NaN.
- The sections 15000 and 16000 must have as many blocks as there are branch levels. `[file]`: true in all 139.
- White space in a curve may differ from the form above.
- A file that is cut off right before tag 21000 is not noticed, because two of the game's files end there too.
- Not checked, because it says something about the tree and not about the file: whether a size or a number of children is
  reasonable, whether `x` rises in a curve, and whether there are as many corners as leaf kinds.

## Still unknown

- The meaning of the values in the table above.
- How a file looks that has a box, or several balls. No file of the game has them.
- Whether files from mods have tags that the game's files do not have. We had none to try.

Questions for the describing side are in [QUESTIONS.md](QUESTIONS.md).

## Look for yourself

    python3 -I tools/bsa.py unpack "<game>/Data/Oblivion - Meshes.bsa" <a folder outside this repository>
    build/trees/tree_info <that folder>              a summary of all files
    build/trees/tree_info <that folder>/trees/<name>.spt    everything in one file

## Files from mods

What the old game makes of files that differ from its own was measured by the describing side with 41 made-up files. `[code,
seen]` The reader follows it:

- After tag 1000 come the sections 1002, 1004 and 1011, in any order, and then 1001. After that the other sections, in any order.
  Within a section the values may stand in any order too. Of two, the last one counts; of the shapes in 12000 all do.
- What is missing after 1001 has the value that the game takes:

| Tags | Value |
|---|---|
| 9002, 9003, 9004, 9009 | 1, 0.07, 0.7, 0.5 |
| 9007, 9008, 9010, 9011, 9012, 9013, 9014 | 6, 0.5, 0.3, 4, 1, 0, 0.05 |
| 11002 | 1 |
| 15002, 15003 | 0, 0 |
| 16002 to 16012 | 1, 0, 1, 30, 10, 1, 0.5, 0.25, 0.3, 0.1, 1 |
| 16013, 16014 | 444, 0 |
| 21000, 21001, 22000 | 1, 1, 0 |

- A tag that nobody knows ends the reading, without an error, when it stands between the sections after 1001. In 19000 it is
  passed over. Anywhere else the file is refused.
- Tags that the game's files do not have: 2004 (uint32), 10005 (text), 10006 and 10007 (a byte each) change nothing, and
  12004 is a **box**: x, y, z of the middle of its bottom, then its size along x, along y and in height.
- **19002** is a text. `~CF` and a digit in it say how often the crown throws aside what touches it: the digit times 25% of the
  time, instead of 50%.
- In a curve only the points count: the spaces between the numbers may be any, and after the last point anything may follow.

Three things are our own: `[own]`

- A section with nothing in it is no reason to refuse a tree, as it is in the old game.
- A value that is missing before 1001 refuses the file, because nobody knows what it should be. So does a file that ends
  inside a section, where the old game reads on in other memory.
- With 13007 = 1 the old game draws no branches from some level on, and the leaves hang in the air. We draw them.
