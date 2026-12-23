# Questions about the particles

For the describing side, which answers by making [BEHAVIOUR.md](BEHAVIOUR.md) clearer. What the part does until then
stands behind each question.

1. **On a face.** The page says evenly, but the old particles lie nearer to the second corner of the triangle: how far
   toward it is even from 0 to 1, and the other two corners share the rest. The cases with a mesh show it, and
   `effects-seflamesofagnonmloopsm`, whose mesh is two large triangles: the flames are on average at (19, -49); evenly
   they would be at (5, -55). The part does as measured. Should the page say so?
2. **Rounded down, always?** `effects-bloodspray` has a system with 224.99998 births a second for 0.13333334 s, so
   29.9999995. The old particles have 29.94 alive on average, so nearly always 30. The switch goes off long before the
   round ends there, unlike in the effects that round down. The part gives 29.
3. **Several meshes in one source.** The part gives every triangle of all of them the same chance.
4. **The carrier's speed for particles that move with the model.** The part gives them nothing extra.
5. **Rounds of a few steps.** `clutter-ms05dreamworldelementa` asks for 4 in each round of 1/30 s; the old particles get
   about 3.4. The part gives 4.
6. **A rectangle on which particles leave others.** Not built, as no file has it.
7. **The direction of a source of lines.** The page says that it is that of the emitter. The source of the fire ball leans
   over by 30 degrees, but its particles fly along the upward axis of the system. The part does as measured.
