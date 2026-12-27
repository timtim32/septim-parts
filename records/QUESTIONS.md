# Questions about records

For the describing side, which answers with a description. Each has a choice that works now.

1. **Things that only the editor shows,** such as `XMarker` and `NorthMarker`, have a model. How does the game know not to draw them? The part gives
   them like any other thing.
2. (Answered: yes, exactly when the other one is not, and in a row each looks at the one before it. Its own mark "off at the start" does not count
   then. `Thing::off` has the outcome.)
3. (Answered: with none. It is black, but for its lamps.)
4. (Answered: the fade of the sun, and the falloff and view of a lamp do nothing. The fade of a lamp is times its colour, and counts as 1 above 1. `XSCL`
   does not make its light reach further.)
5. (Answered: the mark for a missing model lies there, for six of them. The worn model, which the part gives, is a free choice and looks better.)
6. (Answered: the mark only takes away the button "Take". Whether a book is loose comes from the body in its model, so the part should not say that every
   book is loose. Not changed yet.)
7. (Answered: the whole record is replaced, also that of a room. What lies in the room is laid over it thing by thing.)
8. (Answered: the game takes them, whatever the number is. So does the part now.)
9. **A deleted record that does have fields,** for a number that exists: are they laid over the old ones? The part keeps the old ones, as `BEHAVIOUR.md` says; it was only tried with records without fields.
10. **A thing that follows one that is deleted, or one that does not exist:** is it there? In the part the mark "deleted" does not count here, and for one that does not exist its own flag decides.
11. **Two masters that have the same loose thing.** Which one counts when the player comes to the room? In the part the later one. Read literally, "made only when its number does not exist yet" makes it the
    one that is read first, and nothing says which that is.
12. **A part (flag 0x4000) of a field that stands more than once,** such as the spells of a race: do the new ones come instead of the old ones, or behind them? In the part instead. A part of a race with `INDX` in it cannot
    come out right that way.
13. **A magic effect with a known name and another number:** the part keeps the number of the first one, and the other number does not exist. Is that so?
14. **Two lands of one world at the same place,** from two plug-ins that each made a new one: the part gives the one that was read last. Is there one in the game, or two?
15. **Flag 0x1:** the page says that it is kept once a master gave it. In the main file no record has it, so the part gives it to every form that a master has. Is that how the list of the game has it?
16. **A file that builds on one that stays off** because of its version: the part stops the start, as when it is missing. And with more than 255 files it stops too: does the game leave some out?
17. **A number below 0 in a line of a chest or person** (`CNTO`), such as −5 pelts at a trader's: what does it do? 246 lines have one. The part gives 5.
