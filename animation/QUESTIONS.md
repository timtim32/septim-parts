# Questions about the animations

For the describing side, which answers by making [BEHAVIOUR.md](BEHAVIOUR.md) clearer. Each has the choice that the
code makes meanwhile, marked `[own]`.

1. **Keys that are not in order of time.** Does a file of a mod have them, and what does the present program do then?
   The part refuses the whole animation, with an error that names the track. `[own]`
2. **The `flags` of a path** (48 for the butterfly in the test set). What do they mean, and do they change anything?
   The part does not take them. `[own]`
3. **A share below 0 along a curve.** Chapter 2.5 says what happens beyond 1. The part starts again there too, from
   the other side; exactly 1, 2 and so on are the end of the curve. `[own]`
4. **A turn of length 0** in a key or a fixed value: the part takes it as no turn at all, 1 0 0 0. `[own]`
5. **A curve that stands upright.** Every level direction is as good then; the part takes y. `[own]`
6. **A turn by three angles with no keys on any axis:** the part says nothing about the turn, rather than a turn of 0.
   `[own]`
7. **A yes that was held back.** `NiBoolTimelineInterpolator` answers no once, because a no came and went, while it is
   yes at that moment. If it is no again at the next question, is the yes told or lost? The part tells it, because
   nothing should be missed. `[own]`
