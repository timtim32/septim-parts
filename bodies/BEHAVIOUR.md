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
- Things lie on the rounding of triangles as well as on their own: 1.4 above a bare triangle when both are 0.7, less 0.02 to 0.1. Everything in the
  world and in saves lies at that height, so it must not drop when it wakes.
- A place or speed that is not a number is refused, and the body stays where it was.
- The number and order of the bodies of a model never change: saves count on it.
- A trigger and the hit of a trap are told once for each touch.

The rest is feel: a player would call it the same as today.

## Falling asleep and waking

- A thing sleeps about a second after it came to rest, a dead body after half a second.
- It wakes when something moving touches it, when what it lies on is taken away, when the game pushes, holds or lets it go, and as long as the game
  gives it a share of gravity of its own.
- Put elsewhere, it goes on sleeping.
- What the hand, telekinesis or an animation lets go starts its time at rest anew. With nothing under it, it falls from that step on, however long it was held still.

## Feel

- Nearly everything has a friction and a bounce of 0.3; what differs is form and weight. Only how weights compare matters.
- Little bounce: what lands on an edge or on two points comes up 1 to 3 units after a fall of 100, now and then 17 when a rim hits just right. A ball that lands on its middle comes up more:
  with 0.30 of its speed for 0.3 on 0.3, as the root of the two bounces says. That is told at the end of the step in which it lands, and its speed before is the last one in the air with one step of gravity more.
- What lands slower than some 92 units a second does not bounce, however much bounce it has: a ball comes to rest in one to three steps. In the game it bounced in full at 98 and not at all at 85; between those
  nothing was measured.
- Friction holds on 12 degrees and not on 25.
- Two different frictions act as the root of the two multiplied, and so do two bounces: 0.6 on 0.3 is 0.42, and 0 on anything is 0. Friction goes up to 5
  and is not cut off at 1.
- Loose things made of triangles are the hull around their corners; no hollow matters. Nearly flat ones have their rounding as thickness.
- After a fall of 100 a plate or sword lies still in 1 to 2 seconds, dropped from the hand in half a second.
- A roll of cloth pushed at 80 rolls 415 far, at 150 it rolls 771; pushed along its length at 100 it slides 44, at 250 it slides 178.
- Floors are laid out of many boxes and sheets, level and over each other by some 9 units. What rolls or slides over a seam goes on as on one piece: no jump upwards of more than 30 units a second, and at most 5% of its
  speed lost. A real edge, such as one 3 higher, stops or lifts it.
- Slow things are braked: a roll that comes below 5.2 units and one radian a second loses 12% of both in every step: 3.5 after a tenth of a
  second, 1.4 after two, 0.55 after three, and then it lies still. Faster it loses 8% in a second.
- Nothing lands inside the floor, not even a sword that turns and lands on its point: in the game never more than a hair.
- A stack stays up and settles within half a second.
- Things at rest lie in each other by a tenth of a unit at most.
- The top spin in the files is 31.4 radians a second, and things pass it: up to 75 after a hit.

## What the game does to a body

- **A push at a point**: so much weight times speed. Beside the middle it also turns the body. A blow, an arrow, a spell, somebody who walks into it.
  Pushed ahead and into the floor, a thing goes the first step with nearly all its speed and without a spin, and the floor brakes it in the step after. Somebody who runs into a roll of cloth gives it 399
  ahead and 255 down. It goes 6.6 far in the first step, and after the second goes on at some 310 with a spin of 35. That is what brings it out of the way of whoever pushed it.
  It comes up at 23, which is 0.09 of its speed down. Here it comes up at 72, by the rule for two bounces above. That is accepted as it is.
- **A speed added**, whatever it weighs, and **a force for one step**: a blast, wind.
- **Held**: a point of the body is pulled softly to a place that moves. It hangs 0.7 units under it, a light thing like a heavy one. In a quarter turn in half a
  second it trails 23 to 25 units. It never goes faster than about 450 units a second. It does not go through a wall. Let go, it keeps its speed: that is how
  players throw.
- **Held by telekinesis**, at its middle, far away and more softly (`Grip::Far`): in the same quarter turn it trails 75 to 78 units, three times as far as in the hand.
  Lifted 124 in 0.4 second it trails 36. It goes up to 701 to 725 units a second, is within 3 of the place 0.32 second after a move, never goes past it, and hangs still
  a little under it (the game 1.9, here 1.4). It keeps the way it lay, and its weight makes no difference. 30, 60 and 144 frames a second give the same.
  - Thrown, it leaves with the speed that the game gives, 1,377 along the view, and loses only its damping. That is 23 in a step, and no wall, floor or person lets it through.
  - Let go, it stops and falls straight down from no speed: 9, 17, 26 and 34 units a second in the first four steps. It falls also when it hung still for long.
- **In water** the game gives a body its own share of gravity, and brakes for up and down, sideways and spin. The water may carry it beside its middle, and then
  it turns.
- **Driven** to a place, at the speed that takes, and nothing stops it. Then let go with that speed. Persons are driven too.
- **Another weight, top speed or size**, while it is there.

## What meets

- The game answers for each two bodies. The answer may change at any time.
- What never moves, and what is driven, do not stop each other. But a person against a driven trap is told.
- A zone stops nothing. It sees everything that the game lets it meet: people, loose things, limbs and driven things, awake or asleep, moving or not. Another
  answer of the game counts from the next step, also for who is in it already.
- People and animals are one upright driven body each, moved by the game between steps, a little or far. A ray finds them at the new place at once. They do not
  move loose things and do not wake them. A driven trap that touches one is told once, also when the trap stands still and he walks into it.
- Somebody may get another shape, small when he sits, and stays the same body: no zone or trap is left or entered by that unless he no longer reaches it.

## What the game is told

- **A touch, once**, when it begins: both bodies, which piece of each and its material, the point, the direction of the surface, how fast each went there, and how
  fast they came together. That is for the sound and for the harm that a trap does; a second time would hurt twice. Lying, sliding and rolling on are not new touches.
- **When it ends.** Falling asleep is no end.
- The same for coming into a zone and leaving it. Who is in it when it appears, moves or grows comes in, in the first step. Lying still or falling
  asleep in it is no going out; being taken out of the world is. What counts is where both are after a step.
- What came close and passed is not told.
- Always in the same order.
- **What a line hits first, or a shape moved along a line**: body, piece, material, point, direction of the surface. Zones are found only by who asks for them.
- **Triangles stop rays from their front only.** The game gives the front as a direction, which often leans and need not fit the order of the corners. Without
  one, rays are stopped from both sides, as everything else always is. The direction told is that of the triangle itself, towards where the ray came from.
- A ray that begins inside a box, ball, capsule, cylinder or hull does not meet that piece, and finds the next thing.
- A moved shape that touches something at its start is stopped by it only when it goes further in, not when it leaves or slides along.
- **Everything on the way** can be asked too, from near to far: each piece once, where it is met first.

## Arrows

The game flies an arrow itself and decides what a hit means: it sticks, or it bounces off. The part answers on the way, and moves the arrow once it is loose.

- **In flight** a ball of 0.7 goes from one frame to the next, up to 42 far. What it meets first may not depend on how long a frame is, and nothing thin is missed.
- **Where it goes in**: a ray against that one body. In somebody: the first limb on a ray, or else the limb nearest to a point.
- **While it sticks** it keeps its place in what it hit, also when that swings, falls or is moved by the game. It does not push it and is not pushed. A ray finds it, so that it can
  be taken.
- **In a thing that hangs** the game puts the middle of the weight of that thing where the arrow is, and puts it back when the arrow goes. The weight stays.
- **Its body** is a box of 3.5 x 45.8 x 0.5 with a rounding of 0.7, weight 0.5. It never goes through a floor and never ends behind the face that it hit.
- **After a bounce** (44 to 125 units a second, turning end over end at 7.5 radians a second) it makes a small hop, clatters, turns less than 10 degrees from the floor after 0.7 to
  1.7 seconds, and lies flat on its broad side within about 2.5. How far it hops is a guide and no goal.

## Traps

An animation holds the bodies of a trap still and lets them all go in the same step. From then on they are loose. What never lets go (blades on a rail, spikes) stays driven, and only
its touches count.

- **Held**, they are exactly where the animation wants them, joints and all.
- **Let go**, they start from standstill, without a jerk, also when they lie against each other or up to 13.5 units inside each other. Then they go apart while they fall, and none is
  faster than its fall.
- **None stays in the air.** In the game all 24 stones of a cave-in sometimes do, because the time in which they were held counts as rest.
- **A log or a mace on a chain** has a rhythm that the player learns. The log turns 2.5, 4.3, 6.5 and 8.7 seconds after it is let go, the mace after 2.3, 4.5, 6.8 and 8.9. The first
  way down is the fastest: 557 and 628 units a second. The times hold to a tenth of a second.
- **Stones and planks** fall freely, bounce little, roll apart and end as a loose heap: a cave-in lies still after 2 to 9 seconds, a bridge after 2.5 to 5, a plank after 1 to 2.5. Where
  each piece ends differs from run to run.

## Joints

All angles are in radians, as the files have them [measured: a shoulder with 1.0 stops at 57 degrees].

- **Hinge** (elbow, knee, chain link, trap arm): one axis, a lowest and a highest angle. The angle turns from the last direction of the other body to that of the one: 0
  is a straight knee, 2.09 a bent one.
- **Limb** (hip, shoulder, neck, spine): a point on a point. The two lengths open so far to all sides; the length of the one leaves the plane across the plane direction
  of the other so far to each side; and the one turns so far about its own length.
- **Ball, distance, slide, fixed**: a chain, a rope, a shaft, two that are one.
- Friction in a joint brakes every turning. A lamp swings once or twice and hangs still within 2 to 3 seconds.
- **Limits give way.** In 13 dead men a joint at rest stood up to 0.05 past its limit, and up to 0.3 in the middle of the fall. With hard limits a dead deer stays up on
  stiff legs. The points stay together within a hair, also in the wind.
- **No limit folds all the way over.** When the trunk of a dead deer falls on its neck, the joints of the neck open 34 to 101 degrees for a moment, and 21 to 34 at the
  end, though the files allow 5 to 10 [measured: 12 deer]. What was pushed far past its limit comes back quietly: it does not throw the head up.
- Two bodies that hang together do not touch each other, unless their joint says so.
- Joints can be made stiff as they stand, and free again: somebody who is paralysed.

## The dead

- They go limp from the pose they had, with the speed of that moment. From there they only fall.
- A man is down within a second and lies still after 2 to 2.5 seconds on the flat. From 25 degrees on he slides down a slope.
- They sleep half a second after they came to rest.
- A dead man hardly answers a blade, an arrow or a spell: the limb that is hit jerks, the body stays. Only a blast throws him.
- Held in the hand by one limb he drags along, and cannot be lifted. Trunk, head and foot come along about as far (26 to 48 units), though the one weighs over three times the
  other. A pull that is the same for each limb gives that; it is less than his whole weight.

## Saves

- For each body, in the order of the model: its place in game units, its turning as four numbers, whether it is awake, and if so its speed and spin. The files of the game have the
  speed in physics units: 6.99904 game units each. The game reads and writes them; the part takes and gives game units.
- What was saved asleep is asleep after loading and does not move first. What was awake goes on with its speed.
- Loading wakes nobody, and a place that is saved and loaded a hundred times stays where it is.
