# Questions about the animations

For the describing side, which answers by making [BEHAVIOUR.md](BEHAVIOUR.md) clearer. What is open has
the choice that the code makes meanwhile, marked `[own]`.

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

About the softer changes of chapter 11:

14. **The speed of a bone at a change** comes "from the last two shown poses". At 30 pictures a second those lie so far
    apart that the curve would be another one than at 144. The part works out both speeds over 1/60 s, whatever the
    number of pictures: the old one back from the change, the new one ahead of it. At 60 a second that is the same as
    the last two poses. `[own]`
15. **A start is as late as the next picture** (chapter 5). In that time a bone goes on at the speed it had, and the
    remainder is counted from there. What it moves away from the aim in that time is part of the 15 degrees or 5 units.
    `[own]`
16. **How long, when several things change at once?** The longest of the changes that have to do with the bone. `[own]`
17. **A bone that nothing moved, and a frozen pose is given** (6.4, the fourth way): no pose of it was shown before, so
    by 11.3 it would jump. The part takes the frozen pose as what was last shown, standing still. `[own]`
18. **A bone that only the old animation moved.** By 11.2 the aim says nothing about it from the change on, so it stops
    where it is; now it moves on until the change is over. Is that how it should be? The part follows 11.2. `[own]`
19. **Growing of a size:** at most 0.1. `[own]`
20. **The factor going from 0 to another number, or back, in the middle of a change:** the pose jumps once. `[own]`
21. **A change on other bones just before a `Hit`,** such as legs that stop walking during a blow: only the bones that
    the blow moves have nothing left at its `Hit`. The pose without the remainder is right for all of them. `[own]`

Answered on 2026-12-23, and the part stays as it was built:

8. **Capitals in the names of bones** do not count. In the game's files no name differs in capitals only.
9. **A fixed turn of the root** does not occur: no animation of the game has a turn on its root at all.
10. **The second root of a horse** is a bone like all others. Only the root that the file names counts.
11. **Marks that match only in part.** 22 of the 17,672 pairs of the game have marks in another order, all with
    `stagger` in them. Two marks at most come by during such a change, and at its begin both programs do the same.
12. **A key exactly at the moment of a step** belongs to that step, one rule for all. Nothing in the game depends on it.
13. **A controller that loops, exactly at its end,** is at its begin, and an animation at its end. Chapter 5
    now says so.
