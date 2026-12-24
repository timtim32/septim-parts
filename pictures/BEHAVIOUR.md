# Pictures: what the part must do

Written by the builder in own words, after draft 3 of the describing side (23 December 2026). Where the two differ, that
draft counts.

Marks: `[file]` counted in the game's files, `[seen]` measured with the present readers as a closed box, `[code]` found in the
present program by the describing side, `[own]` our choice.

## In short

Every surface of the game has a picture, in a `.dds` file. The part is given the bytes of such a file and says what is in
them: size, format, and where each level begins. A graphics card takes nearly every picture as it stands in the file, so
nothing is copied that can stay where it is. When a file has no smaller levels, the part makes them. It takes the place of two
readers, a quick one for nearly everything and a slow one for the rest.

## Who asks `[code]`

| Who | Hands over | Needs |
|---|---|---|
| Surfaces, menus, sky, water, distant land | a file and its name | all levels |
| Reflections, three flat files | the same | **only the levels in the file.** They must stay as sharp as they are |
| Still pictures between the first movies | the same | the first level |
| The picture in a saved game | points of 24 bits, red first, top row first | 32 bits a point, no levels |
| Faces | points of 32 bits, red first | all levels, packed as DXT5; and from DXT to 32 bits |
| Small pictures of the game itself | points of 24 or 32 bits | 32 bits a point, with or without levels |

So besides reading a file there are functions for loose points: change the bytes of a point, make levels, pack and unpack DXT.

## The game's pictures `[file]`

20,153 files, all `.dds`, all flat, all as long as their header says.

| Format | Files |
|---|---|
| DXT5, DXT1, DXT3 | 7556, 6131, 5863 |
| 8 bits grey | 479 |
| 32 bits with alpha, blue first | 75 |
| 16 bits, 4-4-4-4 and 5-6-5 | 48 and 1 |

Sides are powers of two, from 1 to 2048. 11,572 files have all levels down to 1x1, 2756 stop earlier, and 5825 have only the
first. Mods also have sides that are no power of two.

## Which files are read

**The first bytes say what a file is, not its name.** `DDS ` is a `.dds` and `BM` a `.bmp`. A `.tga` has no mark, so there the
name decides: `.tga` or `.targa`, in capitals or not. Everything else is refused, with a reason. `[seen]`

**A `.dds`:**

- The header says that it is 124 bytes long. The number of levels only counts with the flag for it (0x20000); otherwise there
  is one. No other flag there is looked at. `[code]`
- A side of 0 is 1. `[code]` A side over 16,384 is refused. `[own]`
- A cube has 0x200 in the second word of the capabilities; a volume has 0x200000 there and a depth over 1. `[code]`
- Formats: DXT1 to DXT5; 32 bits, red or blue first, with or without alpha; 24 bits, red or blue first; 5-6-5; 5-5-5 and 4-4-4
  with and without alpha; 8 bits grey, 8 bits alpha, both together, and 16 bits grey; two signed numbers of 8 bits; one, two or
  four numbers with a point, of 16 or 32 bits. `[seen]` Not with a palette, not four signed numbers, not `DX10` or `ATI2`.
- The present reader swaps red and blue in 24 bits with red first. The part does not. `[own]`

**`.bmp`:** 4 and 8 bits with a palette, 24 and 32 bits, either row first. **`.tga`:** 16, 24 and 32 bits, 8 bits grey, and with
a palette of 16, 24 or 32 bits a colour; plain or packed, where a packed run may go on in the next row; either row first.
`[seen]` and `[code]` They come out as 32 bits a point, top row first, with levels. `[own]`

- The fourth byte of 32 bits is the alpha, as it is. In a `.bmp` where all of them are 0 the picture is solid. `[own]`
- Everything else is solid, also 16 bits with their extra bit.

No correction for brightness anywhere: all formats are plain numbers from 0 to 1. `[code]`

## Levels

- Face after face, and in each face from large to small. Each level is half as wide and high, rounded down, and never less
  than 1. In a volume the depth is halved too. Rows are not padded, and a block of DXT counts whole.
- **A flat picture or a cube with one level gets the others made,** down to 1x1. The game does not draw a surface with only
  one. `[code]` The caller can ask for no made levels. `[own]` A picture with more than one level is given as it is.
- How they are made is free, as long as it is as good as now: the mean of four points, rounded to the nearest. `[code]`
  Letters and icons stay sharp, and holes in leaves neither close nor grow. `[own]`
- **Holes in DXT1:** now a point of a made level is a hole when three or four of the points under it are, and the black of the
  holes counts in the mean, which makes edges dark. `[code]` The part leaves that black out. `[own]` A block without holes does
  not get any.
- Speed counts: in one load the smaller levels of 269 pictures, 7.9 million points, took 55.6 ms on one thread. `[measured]`
  Half of that is the aim, with a result as good. `[own]`

**The texture setting:** "leave out N levels, keep at least M", for flat pictures. With L levels in the file N are left out when
L is over N + M, and otherwise as many as leaves M, which is at least 1. `[code]` This holds for every format. `[own]` When
one level is left, the others are made from it. A picture with one level in the file is never made smaller: those are the
menus.

## What comes out `[own]`

- Flat, cube or volume; width, height, depth, faces, levels, and the format.
- For each face and level where its bytes begin and how many they are, in the bytes of the file or in memory of the part. The
  part never writes in the file's bytes, and they may begin at any address.
- Which levels were made, how many were left out, and the size in the file: menus are placed by that. `[code]`
- The reason when a file was refused or was too short.
- Any level, or all of them, as 32 bits a point, red or blue first. What a format lacks: `[code]`

| Format | Red, green, blue | Alpha |
|---|---|---|
| Colours without alpha | as they are | 1 |
| Grey | three times the grey | 1, or its own |
| Only alpha | 0 | as it is |
| One number | red, then 1 and 1 | 1 |
| Two numbers | red and green, then 1 | 1 |

Fewer than 8 bits are stretched so that the largest is 255. Signed numbers and numbers with a point are cut off below 0 and
above 1. DXT2 and DXT4 are read as DXT3 and DXT5.

## Damaged files `[own]`

- A file that ends inside its first level is refused. One that ends later gives the levels that are whole. In a cube these
  are the levels that all six sides have. When only the first is left, the others are made.
- A cube whose header names fewer than six sides is refused.
- More levels than the size can have: see question 1 in [QUESTIONS.md](QUESTIONS.md).
- No file leads to a crash, or to more memory than the picture itself takes.

## Not part of this

The graphics card, finding and unpacking files, which pictures belong to a surface, making the points of faces and maps,
and writing files.
