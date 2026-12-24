# Bodies: what they must do

Loose things, traps, hanging things and the dead: how they fall, slide, roll, swing and lie down. The part may use Jolt Physics, and
nothing else.

Lengths are game units: 70 are a metre. Speeds are units a second, z is up. All numbers were measured in the running game or read from its
files [measured] [file]. The game decides what happens and how hard; the part carries it out.

## Exact

- Steps of 1/60 second, whatever the frame rate. The game asks for them. A picture between two steps shows a place in between.
- Gravity is 515 units a second squared.
- Nothing falls through a floor, also not a thin one, at any speed that the game can give. Triangles stop things from both sides: in the files half
  of them face down.
- What was just loaded sleeps and stays where it is, also when it hangs a little in the air or stands a little in something.
- A place or speed that is not a number is refused, and the body stays where it was.
- The number and order of the bodies of a model never change: saves count on it.
- A trigger and the hit of a trap are told once for each touch.

The rest is feel: a player would call it the same as today.

## Falling asleep and waking

- A thing sleeps about a second after it came to rest, a dead body after half a second.
- It wakes when something moving touches it, when what it lies on is taken away, when the game pushes, holds or lets it go, and as long as the game
  gives it a share of gravity of its own.
- Put elsewhere, it goes on sleeping.

## Feel

- Nearly everything has a friction and a bounce of 0.3; what differs is form and weight. Only how weights compare matters.
- Little bounce: 1 to 3 units after a fall of 100, now and then 17 when a rim hits just right.
- Friction holds on 12 degrees and not on 25.
- After a fall of 100 a plate or sword lies still in 1 to 2 seconds, dropped from the hand in half a second.
- A roll of cloth pushed at 80 rolls 415 far, at 150 it rolls 771; pushed along its length at 100 it slides 44, at 250 it slides 178.
- A stack stays up and settles within half a second.
- Things at rest lie in each other by a tenth of a unit at most.
- The top spin in the files is 31.4 radians a second, and things pass it: up to 75 after a hit.

## Still to be built, and described when it is

Pushes, holding in the hand, what may meet, triggers and hits; joints, ragdolls and traps; saves.
