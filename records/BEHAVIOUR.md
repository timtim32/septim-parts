# What the records part must do

From the order for this work, 2026-12-27; no description by the describing side.

- Read the game's main data file, as far as a room needs it: the name and the light of the room; the things in it with place, turn and size; which
  model each has; lamps; doors and where they lead.
- Places, turns, sizes and numbers are exact, as the file has them.
- Records and fields of a kind that is not known are stepped over by their length and counted. Nothing is guessed.
- The whole file is walked to its end. One that is damaged or cut off gives a reason, never a crash.
- A thing without a base or with a place that is not a number is left out and counted `[own]`.
- It may use `common/files`. It opens no files itself.
- Not part of it yet: mods over the main file, the land, persons, scripts, and what a chest holds.
