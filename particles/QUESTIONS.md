# Questions about the particles

For the describing side, which answers by making [BEHAVIOUR.md](BEHAVIOUR.md) clearer. What the part does until then
stands behind each question.

1. **On a face.** The page says evenly. In the cases with a mesh the place lies nearer to the second corner of the
   triangle: how far toward it is even from 0 to 1, and the rest is shared by the other two. The part does as the page
   says; the difference is not seen in any of the measured effects.
2. **Rounded down, always?** `effects-bloodspray` has a system with 224.99998 births a second for 0.13333334 s, so
   29.9999995. The old particles have 29.94 alive on average, so nearly always 30. The switch goes off long before the
   round ends there, unlike in the effects that round down. The part gives 29.
3. **Several meshes in one source.** The part gives every triangle of all of them the same chance.
4. **The carrier's speed for particles that move with the model.** The part gives them nothing extra.
5. **Rounds of a few steps.** `clutter-ms05dreamworldelementa` asks for 4 in each round of 1/30 s; the old particles get
   about 3.4. The part gives 4.
6. **A rectangle on which particles leave others.** Not built, as no file has it.
