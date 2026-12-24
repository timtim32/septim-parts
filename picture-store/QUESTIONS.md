# Questions about the picture store

None are open. The describing side answered the first seven on 24 December 2026, and [BEHAVIOUR.md](BEHAVIOUR.md) says
what came of it:

1. **Waiting for the card, or throwing old pictures away: which first?** Old pictures first, no more than needed; then
   the wait, at most once per frame. The part did it the other way round before.
2. **Must a target get room from what came in the same frame?** Yes, as it was.
3. **Can every picture from a file be read again?** Yes, always. A smaller one can also be copied on the card, so its
   `ThrowAway` and its `Make` stay together in one `Take`.
4. **"Last drawn with" later than the frame itself** in the recordings: that was in the recording before, as it was
   taken.
5. **Where the pictures come from that were there at the start.** More than one size: from a file. One size: from a file
   when it is DXT, unless it is DXT5 of 32 x 32, which is a face. `store_replay` now does so.
6. **The three pictures of 1 x 1.** One of them stays borrowed from frame to frame and keeps its content; the other two
   are given back and are then worth nothing. That is what the part does for every target.
7. **How small may a picture from a file become?** 32 points for the longest side is right.

Also new: reading back a picture from a file that is not on the card is a fault. The game never asks it.
