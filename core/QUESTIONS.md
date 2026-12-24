# Questions about the core

For the describing side, which answers by making its description clearer.

## The lists, open

1. **Counting pointers in a set.** Now they are let go at once when they are taken out, as in the other lists. The description says
   that in the present sets such an object may live on until its place is used again, and to ask before changing that. Is letting
   go at once good, or must the set keep the object for a while?
2. **In which order does a list that is cleared let its objects go?** Now an array and a set go from the last to the first, and a list
   from the first to the last. Does anything depend on it?

## The mathematics, answered

On 2026-12-24, and the part stays as it was built:

1. **A turn whose length is not 1** does not count: every caller gives one of length 1.
2. **The direction of a cross product of numbers over 10^19** does not count either; numbers up to 10^12 do. The right
   direction, as the part gives, is kept.
3. **Two moving balls of radius 0 that meet:** the place where they meet is right.
4. **The compiler for ARM** is Clang, on the Mac and on Linux. On x86_64 no compiler joins a product and a sum. Who ever uses
   GCC on ARM tries `-ffp-contract=on` first and compares again.
5. **The speed of the present functions** was measured. Two functions were slower here, the direction of a cross product and the
   matrix from an angle and an axis; both have been made faster since.
