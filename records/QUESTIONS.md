# Questions about records

For the describing side, which answers with a description. Each has a choice that works now.

1. **Things that only the editor shows,** such as `XMarker` and `NorthMarker`, have a model. How does the game know not to draw them? The part gives
   them like any other thing.
2. **`XESP`:** is a thing with flag 0x1 there exactly when the other one is not? And with a row of them, does each look only at the one before it?
3. **A room inside without `XCLL`,** 85 of them: with which light is it drawn? The part says that it has none.
4. **The numbers of the light:** what do the fade of the sun, the falloff, the view and the fade of a lamp do to the picture, and does `XSCL` make the
   light of a lamp reach further?
5. **Clothes and armour without `MOD2`,** 5 of them: what lies on the ground? The part gives the model that is worn.
6. **Books that cannot be taken,** such as notes on a wall: the part says that every book is loose.
7. **Mods:** a record with the same number in a later file takes the place of the whole record. Is that so for rooms and what is in them too?
8. **Mods whose head promises more records than there are:** does the game take them? The part refuses them as cut off.
