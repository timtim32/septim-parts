# Questions about the controls

For the describing side. Each has the choice that the code makes meanwhile, marked `[own]`.

**The game**

1. **The camera that goes round by itself:** how fast does it go up and down? It goes once up and once down in each
   round. `[own]` Which actions count as touching, beside those that the page names? All but these: always running,
   menus, waiting, saving, loading, Escape, console and picture.
2. **The first press of `Auto Move`** while he still holds forward: does walking on begin? Yes: only a *new* step ends
   it. `[own]`
3. **A kept press that he still holds** when the next strike begins: from when does the clock of 0.3 s run? From the
   beginning of that strike. `[own]`
4. **A press while the weapon is still coming out:** as the first one, it does not strike, and its clock runs once the
   weapon is out. `[own]`
5. **A press while an arrow flies off:** when he still holds as the bow is free, he draws at once. `[own]`
6. **The wheel back in his own eyes:** the camera stands at 30 plus the way of the wheel, but at 50 at least. `[own]`
7. **Getting up with the head turned to the side:** the body takes the turn over, so the picture does not jump. `[own]`
8. **Two keys to the side on a horse:** it does not turn; and from left to right the speed begins at 0 again. `[own]`
9. **Another window comes in front while a quick key is held,** or the bow drawn: what was held counts as let go, so the
   thing is used and the arrow flies. As the page has it; is that wanted?
10. **Letters:** `iLanguage` is read and given on. The part has no lists of letters, as the page has none; the system
    gives them. `[own]`
11. **Where does `iGFAttackOnPress` stand?** The part takes it by its name, and does not look for it in the `ini`.

**Our own additions**

12. **Keys and stick at once:** the keys go before. `[own]`
13. **Tilt of both axes together:** the length, so the root of the sum of the squares. `[own]`
14. **Quick keys on the cross:** the player cannot choose a direction of the cross that belongs to a quick key, as the
    quick key would get a button in exchange that he can never choose. `[own]`
15. **A button that a menu used** does nothing "in that same picture". The part keeps it off until it is let go, so that
    letting go does nothing either. `[own]`
16. **Both sticks clicked** open the console, but the first of the two also sneaks, and letting go changes the view. The
    part does not stop that. Should it?
17. **A key let go and pressed again between two pictures** gives "just let go" and "just pressed" in one picture.
    `[own]`
18. **Pad and mouse in one picture:** who led stays, so that hints do not flicker. `[own]`
19. **Repeating keys** never pile up: at few pictures a second there are fewer, not later ones. `[own]`
20. **With the mouse,** more than 3 counts means the length of the way, not each axis. `[own]`
