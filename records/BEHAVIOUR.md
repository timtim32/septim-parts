# What the records part must do

Reads all data files of a player (`.esm`, `.esp`) and lays them over each other, so that it holds the same forms as the running game. From
the orders for this work and the page of the describing side, "Which file counts, and which record wins", 2026-12-27.

- `[measured]`: the running game wrote a list of all its forms, and that was held against the files.
- `[code]`: only read by the describing side, and not tried.
- `[file]`, `[own]`: as in [FORMAT.md](FORMAT.md), which has the layout and the fields.

A "form" is one numbered thing in memory, a "record" what one file says about it. Numbers of forms are in hex.

- Places, turns, sizes and numbers are exact, as the files have them. Records and fields of an unknown kind are kept as bytes. Nothing is guessed.
- Every file is walked to its end. One that is damaged or cut off gives a reason, never a crash.
- It may use `common/files`. It opens no files itself.
- Not part of it: rules for persons, magic and fights, drawing the ground, and what a saved game holds.

## Which files, and in which order

- All masters first, then all plug-ins; in each group the one that was last written longest ago comes first. The last one wins `[measured]`.
- With exactly the same time the names run backwards: C before B before A `[measured]`. Here on every system, and capitals do not count `[own]`.
- A master is told by flag 0x1 in its head, not by its name. A master that another master needs comes before it `[code]`. For plug-ins that is not done `[measured]`.
- On are the names in `Plugins.txt`, one on a line; a line with `#` in front and a name that is not there do not count `[code]`. Their order there means nothing `[measured]`.
  A file that is on switches on all that it builds on `[measured]`. When none is on, the main file is `[code]`. Empty files do not count `[code]`.
- A file on which another one builds and that is missing stops the start `[code]`. One made for a version above 1.0 stays off, with a message `[code]`; one that builds on that stops
  the start `[code]`.
- At most 254 files, the main one too `[code]`. **Other than the game, on purpose:** more of them are refused with a reason, as is a missing file. The game stops there too, but version 1.2 without a word `[code]`.
- How many records the head of a file promises does not count `[measured]`.

## The first byte of a number

- Each file that is on has a number, its place in the order, from 0. In the file the first byte is a place in its own row of `MAST`, and becomes the number of the file that stands there. When it is as long as that row or longer, the
  number is the file's own `[measured]`.
- A number of its own below 800 belongs to the game and gets 00 `[measured]`, unless its first byte is FF `[code]`.
- Numbers in fields go the same way, but 1 to 7FF stay as they are `[code]`.
- When two files clash on a number that no master has, that is one form, and the later file decides `[measured]`. It must not get a new number: saves would go wrong.

## Which record wins

Files are read in their order, each from front to back.

| The record | |
|---|---|
| has a new number | a new form `[measured]` |
| has the number of a form of the same kind | takes the place of the whole record `[measured]` |
| has the number of a form of another kind | is passed over `[measured]` |
| flag 0x20, deleted | the form stays with what it said, and gets the mark. With a new number it is made, with the mark `[measured]`. Fields that the record has are laid over the old ones like a part; of a thing in a room nobody looks at them `[code]` |
| flag 0x4000, a part | its fields are laid over the old ones, and the flag is not kept. Without a form under it: passed over `[measured]` |
| flag 0x1000, skipped | as if it was not there `[measured]` |

- **Flags** are those of the last record. 0x1 stays once a master had the form, and every room and land has it `[measured]`.
- **The row of files:** a master stands alone in it, and each plug-in that has the form goes behind `[measured]`.
- **A field that is left out** goes back to the value of a new form `[code]`. Kept are the value of a `GLOB` `[measured]`, the regions of a room and the base of a thing `[code]`. The corners of a world only grow
  `[code]`.
- **Which fields a part takes:** a field that stands there once is replaced. One that repeats is added behind the old ones `[code]`. What is there already is not added twice: so for spells (`SPLO`) `[code]`, and here
  also for likings (`XNAM`), groups of persons (`SNAM`) and what is in a chest (`CNTO`) `[own]`. Each number means what it means in its own file: the old game looks them all up by the last file, which is not
  copied. The pictures and models of a race are a row whose order counts, so they go behind as they stand `[own]`. Any other field counts as one that repeats when the old record or the part has it more than
  once `[own]`.
- **`GMST`** goes by its name and is no form. A name that the game does not know is passed over `[measured]`. The game knows 2,304 names and only 382 stand in the main file `[measured]`: the program hands the
  list in. Without one all names are taken `[own]`.
- **`MGEF`** goes by its name of four letters. It gets the values and also the number of the last record; the numbers before that are no forms any more `[measured]`.
- **`SKIL`** with another number than 3D to 51 is passed over `[code]`.
- **Two forms with one name:** the one that was read later has it `[code]`. Only `RACE`, `GLOB`, `WRLD`, `CELL`, `SOUN`, `QUST` and `DIAL` can be asked by name `[measured]`.

## Where a record belongs, and when it is there

- Things, ground and paths belong to the last `CELL` before them, and lands to the last `WRLD` `[file]`; without one to Tamriel, 3C `[code]`. A thing that a later file has in another room moves there `[code]`.
- A thing whose base is not there is not in the room `[code]`.
- **At the start** the game has everything of the plug-ins, and of the masters all but the loose things, ground and paths of a room (group 9) and the lands with all in them (groups 4 and 5)
  `[measured]`. Those come with the room or land, and only when their number does not exist yet `[code]`. So the plug-in wins there too, and what it deletes stays an empty form with the mark `[measured]`.
- **Two masters with one room. Other than the game, on purpose:** what both have loose in it is laid over each other, and the later one wins. In the game it is the later one too, but what only the earlier one has there
  is not there at all; that is a fault `[measured]`.
- **Two new lands at one place in a world:** the first one that is read stays. The other is refused with all that lies in it `[measured]`. So is a second room for what is always there in a world `[code]`. The first is here the first in the
  order of the files, also when that is a master `[own]`. Another record of the same number is no new land.
- **Things that are always there** hang in one room of their whole world, outside, and belong to the land that they stand on when that is read `[measured]`.
- **Is a thing there at the start?** With `XESP` exactly when the other one is, or with 0x1 when that one is not; in a row each looks at the one before it, as that came out. Its own flag 0x800 counts only
  without `XESP` `[measured]`. A row that comes back to itself, or that ends at a thing that is not there, ends with the flag `[measured]` for the last. One that is
  deleted is still followed: the flag 0x800 of its last record counts `[measured]`, and what it followed itself does not `[code]`.

## Rooms, lands and water

- A room inside without a light is black, but for its lamps `[measured]`.
- Inside there is water with flag 0x2 of `DATA`, also when a height is given without it `[file]`. Outside there is always water, where the ground is lower `[code]`.
- Its kind is that of the land, else of the world, else 18 `[code]`.
- **A world inside another one** has the ground and the water of that one, at the same place, also when it has a `LAND` itself `[code]`.
- A land without `LAND`, or with one that has no heights, is flat `[code]`, at −2048 `[code]`.
- Of a `LAND` the last file counts, whole: heights of one and colours of another do not mix `[code]`.

## The cases

The tests have these, on files that they make themselves. G is the main file, A and B are plug-ins on it.

| # | | Expected | |
|---|---|---|---|
| 1 | A changes a `GLOB` of G and its name | new value and name, files G A | `[measured]` |
| 2 | A changes it without `FLTV` | the old value | `[measured]` |
| 3, 4 | A and B change it | the younger one | `[measured]` |
| 5 | A and B with the same time | A, which is read last | `[measured]` |
| 6 | A has a `MISC` with the number of a `GLOB` | still the `GLOB`, files G | `[measured]` |
| 7 | A deletes a `GLOB` of G | there, flag 0x20, old value, files G A | `[measured]` |
| 8 | A has a new one, deleted | there, flag 0x20, its value | `[measured]` |
| 9 | A has a part with only `FLTV` | new value, old name, no flag 0x4000 | `[measured]` |
| 10 | A has a part with a new number | not there | `[measured]` |
| 11 | A has it with flag 0x1000 | the old value, files G | `[measured]` |
| 12 | A has 01000800, 05000801, 01000700 | nn000800, nn000801, 00000700 | `[measured]` |
| 13 | B has `MAST` A, G and 00…, 01…, 02… | of A, of G, its own | `[measured]` |
| 14 | the same, B older than A | A wins; files B A | `[measured]` |
| 15 | the same, only B in `Plugins.txt` | A is on too | `[measured]` |
| 16, 17 | A has a `GMST` with a known name, and with an unknown one | the setting changes, no form; nothing | `[measured]` |
| 18 | A promises 50 records and has 3 | all 3 | `[code]` |
| 19 | A deletes a loose thing of a master | the number is there, with the mark and without a base; never in the room | `[measured]`, `[code]` |
| 20 | A moves a loose thing of a master | it stands once, where A says | `[measured]` |
| 21 | A puts a thing of room 1 under room 2 | only in room 2 | `[code]` |
| 22 | 1 has flag 0x800, 2 follows 1, 3 is there against 2 | not there, not there, there | `[measured]` |
| 23 | 1 is there, 2 has flag 0x800 and follows 1 | both there | `[measured]` |
| 24 | A changes a room without `XCLW` | the height of its water is 0 | `[code]` |
| 25 | A has only heights, over a `LAND` with colours | heights of A, no colours | `[code]` |
| 26 | `VHGT` begins with 10; rows 1 2 0…, 5 0… | 88 104 104…; 128 128… | `[code]`, `[file]` |
| 27 | `WATR` with `DATA` of 2 bytes | no harm, all else as in a new one | `[code]` |
| 28 | `CLAS` with `DATA` of 48 bytes | teaches nothing | `[code]` |
| 29 | B deletes a thing that others follow, with and without flag 0x800 | they go by that flag, also when it followed another | `[measured]` without the flag, `[code]` |
| 30 | A and B have a part of a `BSGN` with spells | all, none twice; 01000903 of B is of A | `[code]` |
| 31 | A deletes a `GLOB` with `FLTV`, and a thing with fields | the new value and the mark; of the thing nothing new | `[measured]`, `[code]` |
| 32 | A and B each have a new land at one place | that of A, and nothing of the other | `[measured]` |
| 33 | A has an `MGEF` with a known name and another number | the new number is there, the old one not | `[measured]` |
