# Questions about the particles

For the describing side, which answers by making [BEHAVIOUR.md](BEHAVIOUR.md) clearer. What the part does until then
stands behind each question.

1. **A burst that fills in 0.2 s.** "Birth" and "What we do otherwise" seem to say two things about rates of 100,000 and
   more: fill up at once, or fill in 0.2 s at every frame rate. The part fills at once.
2. **Scaling one copy.** The game scales speed, speed variation, size and life of one copy. Are the variations of size
   and life really left alone? The part leaves them, so a life that is halved keeps its whole variation.
3. **A reset while a burst is still running.** Births that repeat begin again and a burst that has finished stays silent.
   A burst that is halfway begins again in the part.
4. **The clock goes back.** The part takes a step below 0 as that: a reset. Does the game notice it by itself and could
   it ask for a reset instead?
5. **How long is a life, when a gap is longer?** The part takes the longest that the source can give at that moment. A step
   of up to a quarter of a second is never a gap, so that a slow computer does not hold short flames still.
6. **Which scale counts?** When the system, its source and the node of a pull have different scales, the part uses that of
   the system for the size, the speed at birth, the pull and its decay, and that of the source only for the place in its
   shape.
7. **A turning or growing rule that is switched off while particles live.** The part stops the turning where it is, and
   shows the full size.
