# Questions about the shadows

Two are open, about the shadow of a person; neither holds anything up:

1. **A lamp that hangs low, or a room whose light goes level.** Is the lowest height of 0.75 also kept there? The part does. In the inn that was measured it
   makes no more than 0.003.
2. **Who is larger than 256.** His lamp stays at 640. Does its reach stay 7.5 x s, or does it stop as well? The part takes 7.5 x s.

The describing side answered the first six about the maps of the sun on 24 December 2026, and [BEHAVIOUR.md](BEHAVIOUR.md) says
what came of it:

1. **An alpha between two whole steps** goes to the nearest one before it is compared. The part did not do so before,
   and let half a step more through with "above".
2. **An alpha of exactly the cut-off** can come from a file. It now lies half a step from the border, so no card decides
   otherwise.
3. **The other tests** can come from a file too. The part now has all eight.
4. **Things between the sun and the nearest depth of a map** are cut off, as they were.
5. **The same body in the next map.** The program can tell: the bones are the same in every map of a frame. A body can
   consist of several pieces, each with its own choice of the bones, so the program keeps one row number for each piece.
6. **A mesh that names more bones than it brings.** The program checks that once per mesh, and the shader does not look.
