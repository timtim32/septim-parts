# The layout of the main data file

- `[file]`: seen in `Oblivion.esm` of 277,504,985 bytes, over all records of the kind.
- `[doc]`: the pages of the UESP wiki under [Mod File Format](https://en.uesp.net/wiki/Oblivion_Mod:Mod_File_Format). The wiki refuses to be read by a program, so
  these are its facts as a web search summed them up on 2026-12-27, and not the pages themselves. Each was held against the file.
- `[own]`: a choice of this part.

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
  is right in the main file `[file]`, and the game does not look at it `[measured]`. The main file builds on no other. In a mod `MAST` should name such a file; no file here has it, so that
  is not checked `[own]`.

## A room, `CELL`

| Field | |
|---|---|
| `EDID`, `FULL` | The name in the editor, the name for the player `[file]` |
| `DATA` | 1 byte of flags. 0x1 is inside: set in all 1,855 rooms of the group `CELL`, and never in a world `[file]`. 0x2 has water `[doc]` |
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
| `XESP` | Another thing, and a flag `[doc]`. It is there when the other one is there, with 0x1 when that is not. Only the lowest byte means something, and it is 0 or 1; the others hold anything `[file]`. What the flag does is not in what was read of the page: `QUESTIONS.md` |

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
- **What can be picked up:** `ALCH`, `AMMO`, `APPA`, `ARMO`, `BOOK`, `CLOT`, `INGR`, `KEYM`, `MISC`, `SGST`, `SLGM`, `WEAP`, and lamps that can be carried `[own]`.
