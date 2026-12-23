# Trees: measured

What the present program does with a tree file, found by trying: one value in a file was changed, the tree was grown
with the same seed, and the results were compared. 9756 changes in a pine, a tree with full leaves, a dead tree and
seven more files, on 2026-12-23. Nothing here was looked up in the program's source. Tags are the numbers in
[FORMAT.md](FORMAT.md).

## Read this with care

- A change can shift every random number after it. The whole tree is then another one of its kind, and much changes
  that has nothing to do with the value.
- "Does nothing" holds for what the game gets out of a tree, in all 139 files.

## The tree as a whole

| Tag | What it changes |
|---|---|
| 2000 | The bark picture |
| 2005 | The seed. The game gives one of its own |
| 2006, 2007 | Size, and how much it may vary. The game multiplies both by 10 |
| 9007, 9011 | The number of levels of detail of the branches and of the leaves, in all files exactly these numbers |
| 9002, 9003, 9004 | At which nearness levels change, and how they fade |
| 9008 | How many branches are left in coarser levels |
| 9009, 9010, 9014 | Size and number of the leaves in coarser levels |
| 9012, 9013 | The branch mesh in finer or coarser steps, and where its picture lies |
| 16014 | How levels fade |
| 11002, 22000 | How strongly branches and leaves follow the wind |
| 21000, 21001 | The strength of rocking and of rustling of the leaves |
| 12002, 12003 | Crown shapes: a ball (centre, radius) and an upright cylinder (place, radius, height) |
| 12004 | A box (place, three sizes). No file of the game has one. A second ball is accepted too |

The files have 2 levels for branches (134 files), 3 (3 files) or 4 (2 files), and for leaves 1 (4), 2 (128), 3 (2) or
4 (5).

## Branches, for each branch level

| Tag | What it changes |
|---|---|
| 6000, 6001, 6007, 6017 | How branches bend and in which direction they grow: the points move, lengths and widths stay |
| 6002, 6003 | Only the wind weight: how it runs along a branch |
| 6004 | Length |
| 6005 | Radius at the foot |
| 6006 | How the radius runs along the length |
| 6008 | The number of points around a branch |
| 6009 | The number of rings along a branch |
| 6010, 6011 | From where to where along a branch its children stand, 0 to 1. In the trunk, 6010 also sets the height of the trunk that the game uses for collision |
| 6012 | The number of children |
| 6013 to 6016 | How the bark picture repeats and turns, across and along |
| 15002, 15003 | The same for the picture, along and across |
| 16002 to 16013 | Small changes in the shape: mostly the foot of the trunk, with its bulges |
| 13007 | A switch for the tree as a whole; another value gives another mesh |

Of the last branch level only 6004 and 6009 do anything, and only in the pine and the oak. Leaving the whole block out
gives another tree in all three.

## Leaves

| Tag | What it changes |
|---|---|
| 3001 | The direction leaves use for light |
| 3007, 3008 | How many leaves there are and where they stand |
| 3009, 3010 | How dark leaves get inside the tree; 3010 is hidden by the record's leaf dimming |
| 4000 | Which leaves carry which picture |
| 4001 | The shade of one leaf kind |
| 4002 | How much the light direction varies per leaf |
| 4003 | The leaf picture |
| 4004 | The middle of the card, across and up |
| 4005 | The width and height of the card |
| 10002 | Where each leaf kind lies in the shared texture: four corners |

## The four values of a record

- **Leaf angles** (5 and 85): changed nothing in any file.
- **Branch dimming** *d*: the darkest branch point has a shade of 1 - *d*. No value in the file does the same; without
  a record, branches are not darkened.
- **Leaf dimming** *d*: larger makes the inner leaves darker. It replaces 3010.

| Record's value | Darkest | Mean, in the pine |
|---|---|---|
| branch 0 / 0.5 / 0.6 / 1 | 1 / 0.498 / 0.396 / 0 | 1 / 0.759 / 0.711 / 0.519 |
| leaf 0 / 0.7 / 0.8 / 1 | 0.6 / 0.275 / 0.2 / 0.055 | 0.937 / 0.814 / 0.791 / 0.743 |

## Values that do nothing

3000, 3002 to 3006, 2001 to 2003, 4006, 4007, 5000 to 5006, 8002 to 8009, 10003, 10004, 13002 to 13006, 13009 to
13013, 14002 to 14008, 18002 to 18005, 19002 and 20002 to 20005 gave no effect in the first files. 3000 and 3002 do
matter in 7 others. 10004, 13003, 18005 and 19002 are 0 in every file and gave no tree with another value.

## Which files are accepted

- Tags may change places inside a section, except in 15000 and 16000, and so may the sections from 8000 on.
- An unknown tag inside a section: the file is refused, except in 19000. Between two of the larger sections it is
  read, but another tree grows.
- 46 tags cannot be left out: marks, counts and everything in 15000 and 16000. Most others can.

What we want: accept what the present program accepts, with the same tree where it gives the same tree.

## The random numbers

[measured/random-by-seed.csv](measured/random-by-seed.csv) holds what came out for the seeds 1 to 200. A pine was
reduced to a bare trunk, and one value at a time was allowed to vary. Each column shows where the result lay between
its least (0) and its greatest (1).

- A seed gives fixed numbers between 0 and 1, whatever else varies.
- The size (2007) and the length of the trunk (6004) use the same number. The radius at the foot (6005) and the
  direction in which the first point of the foot lies each have one of their own.
- So this table shows the first numbers of a sequence, for 200 seeds. The first task is to find which known method of
  making random numbers from a seed gives them.
