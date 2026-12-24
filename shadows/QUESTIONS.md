# Questions about the shadows

None are open. The describing side answered the first six on 24 December 2026, and [BEHAVIOUR.md](BEHAVIOUR.md) says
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
