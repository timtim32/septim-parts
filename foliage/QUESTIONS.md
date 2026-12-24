# Questions about leaves and trunks

For the describing side, which answers by making its description clearer. The part does what stands behind "now".

1. **The shadow of a trunk.** The page of the shadows counts trunks as solid things, which do not move; the page of the picture
   wants one wind for trunk, leaves and both shadows. Do trunks stand still in today's shadow maps? Now there is a shader that
   bends them along with the leaves.
2. **Phases.** Do the phases of rocking and rustling stay small, or do they grow with the time of the game? Now they are used as
   they come. After hours a float could have too few steps left for a smooth swing; then the program must take off whole twos.
3. **Two cards in the same place.** They swing together now, as the phase follows from the place. Does any tree have those?
4. **What reads the sun's shadow** needs the place of a pixel in the world. Now it gets the place in the tree's own space, and
   `gl_FragCoord` is there too. Which of the two does it want, and does it also need the way the surface faces?
5. **The light of the sky by direction** on trunks. Now the opening gets the way the bark faces without its bumps, as one must not see
   bumps in sky light. Is that what it wants, and does it need the turn of the tree to get to directions in the world?
