# The layout of an archive

Version 103. `[doc]` is the page [BSA File Format](https://en.uesp.net/wiki/Oblivion_Mod:BSA_File_Format) as `tools/bsa.py` took it over earlier; `[file]` was
seen in the five archives `Oblivion - Meshes`, `Oblivion - Textures - Compressed`, `Oblivion - Misc`, `Knights` and `DLCHorseArmor`. Numbers have
their lowest byte first.

**The head,** nine numbers of 4 bytes `[doc]`: `BSA` and a zero; version 103; where the lists begin, 36; flags; how many folders; how many files;
bytes of folder names; bytes of file names; what kinds of file are in it, which the part does not use.

| Flag | |
|---|---|
| 0x1, 0x2 | There are names of folders, of files `[doc]`. Both are set in all five `[file]`; without them the part refuses |
| 0x4 | Files are packed, unless they say otherwise `[doc]` |
| 0x40 | Highest byte first, for another machine `[doc]`; refused |
| 0x80, 0x100, 0x200, 0x400 | Set in some or all of the five `[file]`; they make no difference to reading `[measured]` |

**Then, one after another without gaps** `[file]`:

1. For each folder 16 bytes: a number of 8 bytes made from the name, how many files, and a place `[doc]`. That place is where the folder's
   block in 2 begins, plus the bytes of file names `[file]`. The part uses only the count.
2. For each folder a block: a byte with the length of the name, the name with a zero, which the length counts, and for each file 16 bytes: a
   number made from its name (8), the size (4) and the place in the archive (4) `[doc]`. The bytes of folder names in the head count
   the zeros but not the bytes with the length `[file]`.
3. The names of all files, each with a zero behind it `[doc]`.
4. The files, without gaps or bytes behind the last one `[file]`.

**The size of a file** is its lowest 30 bits, as packed. Bit 30 turns the packing round for this file `[doc]`; 225 files have it `[file]`.

**A packed file** has its full size in 4 bytes and then what zlib made `[doc]`, with a right checksum in all of them `[measured]`. An empty one has
the size 0 and nothing behind it, which is no whole zlib stream: 35 files `[file]`.

**Names** are in small letters, without bytes above 127, and none is twice in an archive `[file]`. If one is, the part takes the first `[own]`. One
name is in two of the five archives `[file]`.

The numbers made from names are for looking up quickly. The part sorts the names instead `[own]`, so it needs no rule for them.
