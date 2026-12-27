# Questions about moving models

For the describing side. What is open has the choice that the code makes meanwhile, marked `[own]`. The numbers are
counted in the game's files, see [README.md](README.md).

1. **A controller with neither bit 0 nor bit 3 in its flags.** The game's files have only 5, 8, 12, 37, 40 and 44. The
   part leaves it still until `Movers::Start`. `[own]`
2. **Bit 4 and those above 5 in the flags.** They never occur in the game's files. Do those of a mod have them, and what
   do they do? The part goes by the bits that it knows, and counts such a controller as not taken whole. `[own]`
3. **To and fro.** The value 1 in bits 1 and 2 of the flags does not occur in the game's files. The part takes it as in
   a sequence, where 1 is to and fro. `[own]`
4. **The top of a model.** 386 of the 430 models with named animations have a track for their top node. It never moves,
   but in 68 it gives no turn where the model at rest has one. Which of the two does the game show? The part keeps the
   one of the model. `[own]`
5. **A second track for the same thing** in one animation does not occur. The part takes the first and counts the other.
   `[own]`
6. **A name that several nodes have.** The list of names in the file says which one is meant. Without the list the part
   takes the first, and capitals do not count. `[own]`
7. **A mover and a named animation on one node.** The named one counts, as long as it has a value for the node. `[own]`
