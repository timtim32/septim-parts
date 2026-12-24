# Questions about the core

For the describing side, which answers by making its description clearer.

Nothing is open now.

## The lists, answered

On 2026-12-24:

1. **Counting pointers in a set** are let go at once when they are taken out or the set is cleared, as in the other lists.
2. **The order in which a cleared list lets its objects go:** nothing was found that depends on it. An array goes from the first to
   the last, also when it gets smaller, and so does a list. For a set it is free; here it goes from the last to the first.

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
