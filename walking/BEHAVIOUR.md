# Walking: what it must do

How a person or an animal goes through the world. The part may use Jolt Physics, and nothing else.

Lengths are game units: 70 are a metre. Speeds are units a second, z is up, gravity is 515. All numbers here were measured in the running
game at 30, 60 and 144 frames a second [measured]. Where those three differ, anything between them is good.

## Exact

- Every place that can be reached today can be reached, and no other. The table of limits says how.
- He never falls through the world, gets stuck in it or ends inside something, at any length of frame up to a tenth of a second.
- Set down somewhere, he is there: at once and to the unit.
- On flat ground he goes as fast as asked, from the first frame, and stops in the frame in which nothing is asked.
- His place is 2.8 under the ground he stands on. Models and camera count on it.

Everything else is feel: near today's game is good, and calmer where that trembles or hops for no reason.

## The limits of a person

| | Always | Sometimes | Never |
|---|---|---|---|
| Goes through a gap of | 48 and more | 40 to 44 | 36 and less |
| Goes under something of | 136 and more | 134 | 132 and less |
| Takes a step without a jump | 28 and less | 29, 30 | 32 and more |
| Climbs a slope of | 47 degrees and less | | 48 degrees and more |
| Jumps onto a ledge, for a jump of 69, 114 and 164 | 92, 136, 184 | 96, 140, 188 to 192 | 100, 144, 196 |

Sneaking makes him no lower. Planning a way uses the same height of a step.

## In and out

Once a frame, with the time of that frame: the speed wanted in the world, and the height of a jump in one frame only. Later also a knock, and
whether he swims.

| Out | |
|---|---|
| Place and real speed | |
| State | ground, a jump begins, air. A jump shows "a jump begins" for one frame, then air, then ground. Each change from air to ground is heard as a landing, so the state must not go to and fro |
| May jump | not in the air, and not on ground of 48 degrees or more. **The last is still being measured** |
| Time in the air | since he left the ground |
| Fell hard | only in the frame of a landing: how many seconds he fell faster than 600, or what else the game set |
| Stands on | the body and the part of it |

What there is in the world, and who stops whom, the game says.

## Feel

- **Walls.** His middle stays 24 away. He slides along with the part of his speed that goes that way, less 1 or 2 in a hundred. In a corner he
  comes to rest. When a block ends right at his middle he goes round it by himself.
- **Steps.** He goes up in one flowing move that begins 5 to 20 before the edge. A stair costs him about a quarter of his speed.
- **Half on an edge** he rests, lower the further out: 3, 10, 16 and 22 under the top with his middle 4, 8, 12 and 16 past the edge. At 20 he falls.
- **Slopes.** The speed asked is along the slope. Down 20 degrees he stays on the ground; from 30 degrees on a runner flies off. Standing he
  stays, up to 47 degrees. From 48 to 70 he creeps down, 7 a second; on 80 degrees he falls.
- **Going over an edge** he is still "on the ground" until his middle is some 25 (running) to 30 (walking) past it, while he sinks already.
- **In the air** his speed goes towards what is asked: a third of the difference is left after 0.1 s, or after 0.8 s when he went over
  an edge without a jump. A ceiling stops the rising at once.
- When he comes near enough to the top of a ledge, he goes up it as up a step.
- A jump rises 0.965 of the height asked, and there is no top to the speed of a fall.

## Better than today

These need not be the same: the hop of 5 to 10 at the top of a step, and trembling in corners and under low ceilings.

## Not yet written here

Lifts, doors, water, persons, animals and knocks.
