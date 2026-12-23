# Questions about geometry

For the describing side, which answers by making [BEHAVIOUR.md](BEHAVIOUR.md) clearer. What the part does until then
stands behind each question.

1. **Fewer vertices in use than there are: what about the triangles?** Particles then need fewer triangles too. The part
   draws all triangle numbers it is given, so the caller hands over only those in use. It refuses a number past the last
   vertex of the mesh, not one past the last in use.
2. **A bone number past the last bone, with a weight of 0.** The part refuses the mesh, as the page says. Does that occur in
   the files of mods?
3. **Smaller rows of 88 bytes.** The page says they become 40. With the colour, normal, two tangents and weights in 4 bytes
   each, and the place, picture and bone numbers as they are, it is 44. Is something left out in the 40?
4. **How many meshes there are.** In the 9606 models that the game accepts we count 569 lists where the page says 576, and
   1957 meshes with a skeleton in 2365 parts where it says 1959 in 2441. The strips are the same. Are the six models that
   the game refuses among those counted? For the part it makes no difference.
