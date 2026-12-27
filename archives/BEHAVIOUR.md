# What the archives part must do

From the order for this work, 2026-12-27; no description by the describing side.

- Open an archive of the game, find a file in it by name and give its bytes. Capitals in a name do not matter, and `/` is `\`.
- Every file comes out as it was packed, byte for byte. This is exact: all else in the game rests on it.
- An archive that is damaged or cut off is refused, with a reason and without a crash. Damage inside a packed file is found when that file is
  read, by its checksum; damage inside a file that is not packed cannot be seen.
- Several threads may read at once.
- It may use `common/files`. It opens no files itself.
- Not part of it: which archives there are, their order, and loose files. Writing archives.
