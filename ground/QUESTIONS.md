# Questions about ground

For the describing side, which answers by making its description clearer.

## What does a weight above 1 do?

The description says that a weight is 0 to 1. The recorded draw `ground-crowns-layers` has four corners where the fourth layer weighs more: 1.02 to 1.265.
None of the other recorded draws has any. In the triangles around them, 396 of 8032 pixels, the game is much darker than this part, in the middle of
the spot 0.11 red instead of 0.57. It has nothing to do with the shadow of tree crowns: the mask is 0 in the middle of the spot. Without those
triangles the draw is 0.05 % off, and with them 1.8 %.

- **What the part does now:** it takes the weight as it is, so the layer comes out up to 1.265 times as bright as it should. It did that before too.
- **What a program can do now:** hold the weights at 1 when it writes the rows. Weights of one byte do that by themselves.
- **Asked:** does the game's mesh really have such weights, or do they come from the recording? And should the part draw the dark spot, or hold the weight at 1?
  Holding it in the shader changes the compiled shaders of all ground, so that is not done together with the shadow.
