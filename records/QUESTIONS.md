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
6. (Answered: the mark only takes away the button "Take", and `Base::canBeTaken` says so. Whether a book is loose comes from the body in its model, never from the record or the weight.)
7. (Answered: the whole record is replaced, also that of a room. What lies in the room is laid over it thing by thing.)
8. (Answered: the game takes them, whatever the number is. So does the part now.)
9. (Answered: of a thing in a room no field is looked at. For all other kinds they are laid over the old ones.)
10. (Answered: a deleted one is still followed, by the flag of its last record. For one that does not exist its own flag decides.)
11. (Answered: the later one. The game then loses what only the earlier master has loose in that room. The part does not, on purpose.)
12. (Answered: they are added, and not twice.)
13. (Answered: the effect gets the new number, and the old one is no form any more.)
14. (Answered: there is one, the first, and all that lies in the other goes with it.)
15. (Answered: yes.)
16. (Answered: such a file stops the start, and so do more than 254. The game says nothing then; the part gives the reason, on purpose.)
17. **A number below 0 in a line of a chest or person** (`CNTO`), such as −5 pelts at a trader's: what does it do? 246 lines have one. The part gives 5.
18. **A new land of a plug-in where a master already has one,** with another number: which of the two is the first? The lands of a master are only read when the player comes there. In the part the master's, as its file is
    the first.
19. **Which other fields repeat** in a part: the lines of a list by level (`LVLO`), effects of a spell, conditions? Here a field counts as such when the old record or the part has it more than once, so a single one is replaced by
    a single one.
20. **Something that is added twice with another value:** a part has a group that a race knows already, with another number of points, or 5 arrows where 10 are. Here both lines stand there then.
