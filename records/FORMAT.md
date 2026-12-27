# The layout of the data files

- `[file]`: seen in `Oblivion.esm` of 277,504,985 bytes, over all records of the kind.
- `[doc]`: the pages of the UESP wiki under [Mod File Format](https://en.uesp.net/wiki/Oblivion_Mod:Mod_File_Format). The wiki refuses to be read by a program, so
  these are its facts as a web search summed them up on 2026-12-27, and not the pages themselves. Each was held against the file.
- `[code]`: read by the describing side and told in words, not tried. The part must not guess more from it.
- `[own]`: a choice of this part.

What a file does to the records of another one is in [BEHAVIOUR.md](BEHAVIOUR.md).

Numbers have their lowest byte first. Texts end with a zero and are in code page 1252.

## Records and groups

- **A record** is a head of 20 bytes and its fields: four letters, the size without the head, flags, the number of the record, and 4 bytes that are not
  used here `[file]`. The first is `TES4`.
- **A group** is the letters `GRUP`, the size with its own 20 bytes, a label, a type and 4 bytes more, and then records and groups `[file]`. Type 0 has the
  records of one kind. Type 6 follows right behind a room, has its number as label, and holds the groups 8, 9 and 10 with what is in the room;
  8 has the things that are always there, which have flag 0x400 `[file]`. Groups go up to 6 deep `[file]`.
- **Flag 0x40000:** the fields are packed: their full size in 4 bytes, then what zlib made `[doc]`. All of `NPC_`, most of `LAND` and `PGRD` `[file]`.
- **A field** is four letters, a size of 2 bytes, and so many bytes. When that is too small, a field `XXXX` before it has the size in 4 bytes, and
  the 2 bytes do not count `[file]`: one record, a `WRLD`.
- **`HEDR`** in the head of the file: a version (1.0), how many records and groups there are without the head, and the next free number `[doc]`. That count
  is right in the main file `[file]`, and the game does not look at it `[measured]`. One `MAST` names each file that this one builds on, with a `DATA` of 8 bytes behind it that mean
  nothing `[file]`. The main file has none.

## A room, `CELL`

| Field | |
|---|---|
| `EDID`, `FULL` | The name in the editor, the name for the player `[file]` |
| `DATA` | 1 byte of flags. 0x1 is inside: set in all 1,855 rooms of the group `CELL`, and never in a world `[file]`. 0x2 has water `[doc]`. 0x80 is inside, but behaves as outside `[code]` |
| `XCLC` | 8 bytes: the place of a land, x and y in whole numbers; times 4096 is its south-west corner `[file]`. The room that keeps the things of a world that are always there, flag 0x400, has it in some worlds; in 11 a real land has the same place `[file]` |
| `XCLW`, `XCWT` | Height and kind of the water |
| `XCCM`, `XCMT` | Climate, and music in 1 byte |
| `XCLR` | Regions, 4 bytes each, all in one field |
| `XOWN`, `XRNK`, `XGLB` | Who owns it, from which rank up, or which global number says so |
| `XCLL` | 36 bytes, the light; in 1,770 of the 1,855 rooms inside and never outside `[file]` |

`XCLL`: three colours of 4 bytes (ambient, sun, fog; the fourth byte is 0), where fog begins and ends, two whole numbers with the direction of the sun, how much
the sun fades, and where fog cuts everything off. The order is that of a later game's page `[doc]`; it fits the values here: the whole numbers go up to 330
and 355, the fade is 0 to 1, and the last is mostly the end of the fog `[file]`. Of 1,770 rooms 1,643 have no sun `[file]`.

## A thing, `REFR`, `ACHR` for a person, `ACRE` for a creature

| Field | |
|---|---|
| `NAME` | The number of its base; all exist in the file `[file]` |
| `DATA` | Six floats: the place, and angles in radians around x, y and z. Around z first, then y, then x, and they turn the other way round `[doc]` |
| `XSCL` | Its size, when that is not 1 `[doc]`; 0.01 to 10 `[file]` |
| `XTEL` | On a door: the door on the other side, the place where one arrives and the angles then `[doc]`. All 4,397 are on a `DOOR` and lead to one, and all but one lead back; the place is near the *other* door, 115 units from it in the middle case `[file]` |
| `XLOC` | 12 or 16 bytes. The first byte is the level, 100 needs the key; bytes 5 to 8 are the key; in the last four 0x4 is a lock that goes with the player's level `[doc]`. The other bytes are left over from something else `[file]` |
| `XESP` | Another thing, and a flag `[doc]`. It is there when the other one is there, with 0x1 when that is not. Only the lowest byte means something, and it is 0 or 1; the others hold anything `[file]`. What the flag does: `BEHAVIOUR.md` |
| `XOWN`, `XRNK`, `XGLB` | Whose it is: a person or a group, 4 bytes; from which rank up, 4 bytes; a global number that lets the player use it, 4 bytes `[file]` `[code]`. At 2,802, 115 and 3 things |
| `XCNT` | A heap of so many, 4 bytes `[file]`: 38 things, 2 to 100. Less than 1 counts as 1 `[own]` |
| `ONAM` | No bytes: this door is open at the start `[code]`. 111 things, and `XACT` stands beside it there `[file]` |

Flag 0x800: not there when the game begins. In houses that the player can buy, the furniture has it: 44 of 55 things in one, 62 of 72 in
another `[file]`.

## What a thing is

- **`MODL`** is the model, below `meshes\` `[file]`. `ARMO` and `CLOT` have there what is worn, and in `MOD2` what lies on the ground `[doc]`; most of those
  names end in `gnd.nif` `[file]`.
- **`LIGH`, `DATA`:** seconds that it burns, -1 for ever; radius; colour; flags; then falloff and view, and value and weight. In the form of 24 bytes falloff and view are missing and are
  1 and 90 `[doc]`. `FNAM` is the fade `[doc]`, 0 to 10; 66 of 1,625 have none `[file]`, and get 1 `[own]`.
- **Flags of a lamp** `[doc]`: 0x1 moves, 0x2 can be carried, 0x4 takes light away, 0x8 flickers, 0x20 starts off, 0x40 flickers slowly, 0x80 pulses, 0x100 pulses slowly,
  0x200 a spot, 0x400 a spot with shadow. In the file 31 of 35 lamps with "flicker" in their name have 0x8, and of 22 with "pulse" 14 have 0x80 and 7 have 0x100.
- **`DOOR`, `FNAM`:** 0x1 a gate to Oblivion, 0x2 opens by itself, 0x4 hidden, 0x8 little used `[doc]`.
- **`ALCH` and `INGR`, `ENIT`:** 8 bytes. In the fifth, 0x2 is something to eat or drink: exactly the bread, meat, fruit, wine and beer have it, and no plant, bone or potion `[file]`.
- **What can be picked up:** `ALCH`, `AMMO`, `APPA`, `ARMO`, `BOOK`, `CLOT`, `INGR`, `KEYM`, `MISC`, `SGST`, `SLGM`, `WEAP`, and lamps that can be carried `[own]`. Not a book with 0x2 in the first byte of `DATA`: that one can only be read `[measured]`; 9 of the 887 in the main file `[file]`.
- **Whether a thing lies loose** stands nowhere in the record. The body in its model says it: whether that is one that moves by itself. Its weight does not: four book models have a body that stays still, and
  three of these have a weight `[file]`, `[measured]`.

## The other kinds that are read

Sizes and counts are `[file]`; what a value means is `[code]` unless it says otherwise.

**Attributes** `[file]`: 0 strength, 1 intelligence, 2 willpower, 3 agility, 4 speed, 5 endurance, 6 personality, 7 luck. **Skills** `[file]`: 12 armorer to 32 speechcraft, as in
`Kinds.h`. **Ways:** 0 combat, 1 magic, 2 stealth.

- **`GMST`** (382): `EDID`, then `DATA`. The first letter of the name says what that is: `f` a number with a point, `i` a whole one, `s` a text `[file]`.
- **`GLOB`** (94): `FNAM` one letter, `s`, `l` or `f`; `FLTV` the value, with a point for all three.
- **`CLAS`** (111): `DATA` has two attributes, the way, seven skills, flags (0x1 the player can choose it, 0x2 guard), what such a person sells and does, and then the skill that is taught, up to
  which level, and 2 bytes without a meaning. In 31 of them the last 4 bytes are missing.
- **`CONT`** (956): `CNTO` 8 bytes, one for each line: a thing or a list, and how many. `DATA` 5 bytes: flags, 0x2 is filled anew after some days (454 of them), and the weight. No chest has two lines of one kind
  `[file]`. `NPC_` and `CREA` have the same `CNTO`. In 46 lines of chests and 200 of persons the number is below 0 `[file]`; what that means is not known, and the part gives it without the minus `[own]`.
- **`SKIL`** (21): `DATA` has the skill, its attribute, its way, and how much it grows by two ways of use. `ANAM`, `JNAM`, `ENAM`, `MNAM` are the texts of the ranks.
- **`BSGN`** (13): `SPLO`, one for each spell.
- **`LTEX`** (229): `ICON` below `textures\landscape\`; `HNAM` material, rough, bounce (2, 30, 30 without it); `SNAM` shine (30 without it); `GNAM` one for each grass.

**`RACE`** (15). `SPLO` spells; `XNAM` whom it likes and how much; `DATA` 36 bytes: seven pairs of a skill (FF: none) and a bonus, 2 bytes 0, height of a man and a woman, weight of both, flags (0x1 playable);
`ATTR` 8 attributes of a man and 8 of a woman; `VNAM` whose voice, 0 or a field of 4 bytes is their own; `DNAM` and `CNAM` the hair to begin with and its colour; `PNAM`, `UNAM` how far a face may go, 5 and 3 where they
stand `[file]`; `HNAM`, `ENAM` hairs and eyes to choose from, all in one field; `FGGS`, `FGGA`, `FGTS` the middle face. After `NAM0` come parts of the face, after `NAM1` those of the body, there `MNAM` begins the man
and `FNAM` the woman; `INDX` says which part, and `MODL` and `ICON` behind it are its own. So here the order of the fields counts.

**`LAND`** (31,823). 33 by 33 points, 128 apart; rows run from west to east, the first is the south `[file]`.

- `VHGT` (1096 bytes): a number with a point, 33 × 33 steps of one byte with a sign, and 3 bytes without a meaning. The first step of a row goes on from the first of the row before, the others from their
  neighbour to the west. Times 8 is the height; all are whole, from −8,192 to 52,648 `[file]`.
- `VNML`: where each point faces, three bytes with a sign. `VCLR`: its colour, 255 is 1.
- `BTXT`: the `LTEX` under all in one of the four parts (0 south-west, 1 south-east, 2 north-west, 3 north-east), 0 is the default ground. `ATXT`: a layer over it, with its number in the last 2 bytes. `VTXT`
  behind it: for each point 0 to 288 of the 17 by 17 of that part, how much of the layer. 18 of 17 million are above 1 `[file]` and count as 1; the old game divides them by 100 the first time and not later, which is a fault `[code]`. Points that are not named have none.
- `DATA` says which are there: 1 the heights, 2 the colours, 4 the kinds. No field stands there without its flag `[file]`, so this part does not look at it.
- 1,034 have no heights `[file]`. `VTEX` in 29 old ones is not used.

**`WATR`** (23). `TNAM` picture, `ANAM` how much it covers (75 without it), `FNAM` flags (0x1 hurts, 0x2 mirrors), `MNAM` a word such as `lava`, `SNAM` sound, `GNAM` three other waters: by day, by night, from
below. `DATA` is 100 bytes of values, which `ReadWaterData` has in their order, and the harm in 2. It has five sizes `[file]`. In a short one the missing values are as in a new one and the harm is 0; its last
2 bytes are left out `[own]`: in the game they spoil the value that begins there.

**`WRLD`** (84). `WNAM` the world around it, `CNAM` climate, `NAM2` water, `SNAM` music, `ICON` and `MNAM` the map: its size in points, and the lands at its north-west and south-east corner. `DATA` flags: 0x1 small, 0x2 nobody
travels away by the map, 0x4 a world of Oblivion, 0x10 no water far away. `NAM0`, `NAM9` the south-west and the north-east corner. `OFST`: where each land stands in the file; this part makes its own list.

## Weathers, climates and regions

What the fields are comes from a page of the describing side, which saw them in the main file `[file]`. Each was held against the eleven files: 40 weathers, 19 climates, 212 regions. What a value does
stands in [weather/BEHAVIOUR.md](../weather/BEHAVIOUR.md).

**`WTHR`.** `CNAM`, `DNAM` pictures of the lower and the upper clouds; `MODL` the model of what falls; `NAM0` 160 bytes, 10 colours × 4 times × red, green, blue and a byte that is always 0; `FNAM` four numbers of the
fog: begin and end by day, begin and end by night; `HNAM` 14 numbers for the eye, the ninth is 1.1 when it is missing `[code]`; `SNAM` a sound and its sort, one field for each. `DATA`, 15 bytes: wind, speed of the lower and of the upper
clouds, length of the change, glare, harm of the sun, begin and end of the rain, begin and end of the thunder, how rare it is, kind, and the colour of the lightning. An older one has 12, and its lightning is white `[code]`.

**`CLMT`.** `WLST` pairs of a weather and its chance, one of the 19 has none; `FNAM`, `GNAM` pictures of the sun and its glare; `MODL` the stars; `TNAM` 6 bytes: four hours in steps of 10 minutes, how changeable it is, and the moons: 0x80 the large
one, 0x40 the small one, the other bits are the days of a phase.

**`REGN`.** `WNAM` its world; `RPLD` one outline, pairs of x and y, and 380 of them in 212 regions. An `RDAT` of 8 bytes stands before each part: what it is about (3 is weather), the mark "goes before others", the priority,
and 2 bytes that are 0. `RDWT` behind it has pairs like `WLST`. Of the 58 regions with such a list 31 have the mark. The parts about other things are counted and not read.
