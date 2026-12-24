# Questions about the shadows

For the describing side, which answers by making its description clearer. The part does what stands behind "now".

1. **An alpha between two whole steps.** Smooth reading gives alphas such as 84.5. Now "above 84" lets that through, "at
   or above 85" does not, and "the same as 84" means less than half a step away. Do the seven rare draws look right with
   that?
2. **An alpha of exactly the cut-off.** Now the number for the shader lies 1/64 of a step above it, or below it for "at
   or above", so that rounding on one card or another does not decide. The recordings cannot show a difference this
   small. Is there an object with one flat alpha that equals its cut-off?
3. **The other tests**, such as "below" and "never". Now they are not there, because they were not seen. Can a player's
   own file bring them into a shadow?
4. **Things between the sun and the nearest depth of a map.** Now they are cut off, as in the recordings with lamps,
   where the far side does so. Does any big thing stand that near to the sun?
5. **The same body in the next map.** Its bones need to be put in memory only once per frame, but the page says that
   they come again with nearly every draw. Can the program tell that it is the same body? If not, they are put there
   once per map, which is also right but takes up to four times the memory.
6. **A body whose mesh names more bones than it brings.** Now that is the work of `geometry`, which refuses such a mesh.
   The shader itself does not look.
