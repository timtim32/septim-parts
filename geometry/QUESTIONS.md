# Questions about geometry

For the describing side, which answers by making [BEHAVIOUR.md](BEHAVIOUR.md) clearer.

Nothing is open now. Answered on 2026-12-23:

1. **Fewer vertices in use than there are: what about the triangles?** As the part does it: the caller hands over only the
   triangles in use, and they may name any vertex of the mesh. See rule 9.
2. **A bone number past the last bone, with a weight of 0.** The game lets it through and nothing of it is seen, so the part
   must take the mesh too, with a 0 in the row. With another weight it stays refused. See rule 5. **The part does not do
   this yet:** it refuses both. Whether it occurs in the files of mods is not known.
3. **Smaller rows of 88 bytes** become 44, as the part has it. The 40 on the page was a mistake.
4. **How many meshes there are.** The page counts all 9612 files, also the six that the game refuses. See "How much there is".
