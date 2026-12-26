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

22. **Case 11 of chapter 12,** "played, not stepped for 5 s, then stepped". The part takes it that the thing had its
    first step before those 5 s. Without that, the step after 5 s is the first one after the call, and then it stands
    at its begin, as 12.2 says. `[own]`
23. **Two that share a bone, of which one ends.** In the step of the end the part gives that bone the pose of the one
    that goes on, and not the mix of the two. `[own]`
24. **A thing saved in the middle of a change over a length.** The save does not hold the pose that it came from. The
    part takes the end of the last one to finish, and for other bones the pose that the caller gives. After a change
    from any other pose, the pose after loading is another one until the change is over. `[own]`

Answered on 2026-12-24, about the softer changes of chapter 11. Only 18 asked for something else than was built, and that is
done; the others stay:

14. **The speed of a bone at a change** is worked out over 1/60 s, whatever the number of pictures: the old one back from
    the change, the new one ahead of it.
15. **A start is as late as the next picture.** In that time a bone goes on at the speed it had, and what it moves away
    from the aim is part of the 15 degrees or 5 units.
16. **How long, when several things change at once?** The longest. Since draft 2 everything that still fades counts.
17. **A bone that nothing moved, and a frozen pose is given:** the frozen pose is what was last shown, standing still.
18. **A bone that only the old animation moved** comes to rest at the pose it has at the change, instead of halting
    there. No arm, leg or back of a person is ever such a bone.
19. **Growing of a size:** at most 0.1.
20. **The factor going from 0 to another number, or back, in the middle of a change:** the pose may jump once.
21. **A change on other bones just before a `Hit`:** only the bones that the blow moves have nothing left at its `Hit`.

Answered on 2026-12-23, and the part stays as it was built:

8. **Capitals in the names of bones** do not count. In the game's files no name differs in capitals only.
9. **A fixed turn of the root** does not occur: no animation of the game has a turn on its root at all.
10. **The second root of a horse** is a bone like all others. Only the root that the file names counts.
11. **Marks that match only in part.** 22 of the 17,672 pairs of the game have marks in another order, all with
    `stagger` in them. Two marks at most come by during such a change, and at its begin both programs do the same.
12. **A key exactly at the moment of a step** belongs to that step, one rule for all. Nothing in the game depends on it.
13. **A controller that loops, exactly at its end,** is at its begin, and an animation at its end. Chapter 5
    now says so.
