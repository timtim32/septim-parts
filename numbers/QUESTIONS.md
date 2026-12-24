# Questions about the numbers

For the describing side, which answers by making its description clearer. The part does what stands behind "now".

1. **What does a register hold before anyone sets it?** Now: four zeros. In the recorded draws many registers without a name hold
   (0, 0, 0, 1). Is that the beginning, or does the game put it there? `SetRegisters` can do either.
2. **What counts as changed?** The page asks for the difference with the draw before *with the same shader half*, and the part does
   that. The rows list the difference with the last draw *that read that register*. Those are not the same: when another shader
   puts something else in a register and the first one then puts its own back, the row lists a change, but nothing is new for
   that shader. Is it right that the part leaves that out? It does not happen in the 600 recorded draws.
3. **Keeping numbers per picture, pass, look and object.** Now there is one kind of keeping: the last value that was set counts,
   whoever set it. That follows from rule 4 and always gives the same bytes. Is there a case where a number of a picture must
   come back after an object had its own?
4. **Registers that a shader names but does not read.** Now they are not touched. If the game does set them, a later shader that
   reads such a register without a name gets something else here. Does that happen?
5. **"Lighting group"** in the data holds registers without a name of their own. Does the shader reach them by counting on from
   another register? Then they must stay beside each other, which they do in both ways of packing.
6. **Two draws of `rows.json`** (Vilverin, shader 2) read 84 registers, but only 82 of them are named. Which are the other two?
