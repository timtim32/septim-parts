# Numbers of a draw: what the part must do

Written by the builder in own words, after the first version of the describing side (23 December 2026). Where the two differ,
that version counts.

Marks: `[code]` found in the present program by the describing side, `[counted]` counted in the running game, `[own]` our choice.

## In short

To draw something, the graphics card needs numbers: where the object stands, which light falls on it, how far the fog reaches. A
shader reads them from numbered places, its registers. The game sets most of them again for every draw, though most did not
change. This part keeps the numbers, puts them in the registers of each shader, and says which bytes are new. It does not talk
to a graphics card, keeps no global state and starts no threads. `[own]`

Not its work: the shaders themselves, working out light, fog, wind or bones, copying to the card, and pictures, blending and
depth settings.

## The rules

1. A register is four 32-bit floats, 16 bytes, in the order x, y, z, w. The vertex half and the pixel half of a shader each have
   their own. `[code]`
2. A matrix stands row by row: each register is one row, and its fourth number holds the move. "Object to screen" has 4 rows, a
   bone 3. `[code]`
3. A shader reads only some registers of a number; often row 2 of "object to screen" is left out. `[counted]` What is not read
   need not be set and never counts as a change. `[own]`
4. A number stays until it is set again, also for other shaders and in the next pass. `[code]` A shader may read a register that
   nobody set for this draw. It then gets the last value. `[own]`
5. One register can hold different numbers in different shaders. `[counted]` So values are kept by name and put in the registers
   for each shader. Where two shaders share a register and do not name the same number, rule 4 decides. `[own]`
6. "The same" means the same bytes. Minus zero is not zero, and what is not a number is copied as it is. `[own]`
7. No shader read whole numbers or switches in the places that were counted. `[counted]` The part has floats only.
8. Changed bytes are given as ranges. A range may hold unchanged bytes, but no changed byte is left out. `[own]`
9. The order of the draws stays as given. `[own]`

"Changed" is against the draw before with the same shader half.

How long a number stays the same (for a picture, a pass, a look, an object or one draw) is what was seen, and not a promise. The
bytes must also be right when a number that seldom changes does so halfway through a pass. `[own]`

## Good is

- Every register that a shader reads holds the right bytes, in all recorded draws.
- Not much more new bytes than the draws need: 90 to 220 a draw on average. The game writes 730 to 1,500 now. `[counted]`
- Fewer commands to the card save no time that can be measured, so simple and exact goes before clever.
