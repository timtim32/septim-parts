# Questions about models

For the describing side, which answers by making [BEHAVIOUR.md](BEHAVIOUR.md) clearer. The reader does not wait for these.

1. **A node that stands under two others**, or twice under one: what is shown? The reader allows it and refuses only a node
   that contains itself, or the same nodes a million times over.
2. **Which kinds do known mods use** that the game does not have? The reader takes 67 more than the game's files hold; their
   layout rests on niflib alone.
3. **The user version of 10.0.1.2.** The description counts 1 or 3 as the user version of such files. The reader gives that
   number as `raw1` and changes nothing by it. Does anything follow from it?
4. **The layers of the physics** (`CollisionFilter::layer`): which of them stop somebody who walks, and which stop loose things? Of the bodies in
   the main archive 4,703 have 1, 1,228 have 4, 805 have 8, 632 have 2, 412 have 13, and 90 have 15.
5. **A body in a save** has a place. Is that the place of the node, or, for `bhkRigidBodyT`, the place with the one of the file added?
