# Questions about leaves, trunks and flat trees

For the describing side, which answers by making its description clearer. The first five were answered on
24 December 2026, and what followed from them stands in [BEHAVIOUR.md](BEHAVIOUR.md) and [README.md](README.md).

6. **Open: how sharp are the pictures of flat trees read?** The page does not say. Next to the recordings, far trees were read 0.75 of a
   size sharper than a card does by itself, and tree cards 0.25: with those two numbers single pixels are 0.1 % off for far trees, and
   5.5 % without. Leaves and trunks have none of it. The shaders do so now. Is that always so, or does it follow from a setting of the game or from how far away the tree
   is? And does the sampler of the game do it? Then a program must not give that sampler to these shaders, or it counts twice.
