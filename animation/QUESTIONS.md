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
8. **Capitals in the names of bones.** The part finds a bone without regard to them, as with text keys. `[own]`
9. **The bone of the root.** The pose never says a place or a turn for it, because the caller gets both as the root's
   way. Is there an animation whose root has a fixed turn that should be seen? The part gives it nowhere. `[own]`
10. **A second root,** as a horse has: for the part it is a bone like all others. Should its way count too? `[own]`
11. **Marks that match only in part.** `CanMatch` asks that every mark of the old animation occurs in the new one. After
    the first step the marks are counted, not compared again, so two animations whose marks come in another order would
    drift apart in their feet. Does that occur? `[own]`
12. **A key exactly at the moment of a step** belongs to that step, also for models other than persons and creatures,
    where chapter 8 gives it to the next one. That way one rule serves both, and a key at the end of a clamped
    animation is told too. Does anything in the game depend on it? `[own]`
13. **A controller that loops, exactly at its end.** The test set has it at its begin there (8 times in `rare-path` and
    `flame`), while an animation is at its end. The part does both as measured. Chapter 5 says it is the same loop.
