# Scene: what the part must do, and how it is made

Written by the builder in own words, after pages 1 and 2 of the describing side (26 December 2026). Where they differ from this one, they count.

Marks: `[code]` found in the present program by the describing side, `[own]` our choice. Without a mark: `[code]`. Nothing is measured yet.
How many things there are, how many move and what it may cost is not known yet.

Everything in the game world hangs in one tree: things under things. The part keeps the places and the balls right, and later says what a camera
sees. It draws nothing and has no global state. The mathematics is that of [core](../core).

**Built:** places, balls, children, names, finding, extra data, bent shapes, copies, sight. **Designed only:** looks, lights.

## A thing

One type for everything. `[own]` A group is a thing with children, a shape one with a ball of its own.

| Holds | New | Changed by |
|---|---|---|
| Its own place, under its parent: turn, move, size | none | anybody; a size is made positive |
| Its place in the world | none | the pass |
| Its ball in the world | radius 0 | the pass |
| Hidden | no | anybody |
| Children, with numbers | none | anybody |
| Movers, in order | none | anybody |
| A name | none | anybody; an empty one is none |
| What it draws: then it is a shape | nothing | anybody |
| Bones that bend it, and how much each pulls | none | anybody |
| A watcher, for its turn in the walk of sight | none | anybody |
| Extra data, by name; the first of a name stays `[own]` | none | anybody |

## Places

- Place in the world = that of the parent, with the own place under it. Without a parent it is the own place.
- It is worked out **in a pass only.** Who asks between a change and the pass gets the old one, and the game counts on that.
- What nobody moves keeps its world place and its ball to the bit.
- One in a million of the largest number is good enough.

A pass goes over a branch that the game picks, at a time that the game gives. For each thing:

1. its movers run, in order, unless the pass is one without movers;
2. its world place is worked out;
3. its movers hear that it is placed, also in a pass without movers. They may **replace** the world place, as a body of the physics does;
4. its children, by number;
5. its ball.

Then the balls of all above are made again where something changed. The world places above stay.

- A replaced place lasts until the next pass over that thing, which works it out anew and asks again.
- **A body of the physics** is held against the place that this pass has just worked out. When one number of the turn is more than 0.001 off, or
  one of the move more than 0.01, both are replaced. Otherwise both stay, so what rests does not shiver with its body. The size stays. A body
  may also change the own place; the next pass starts from there.
- A mover may take out children of its own thing at its turn, before the pass goes down to them. They then really end. Its own thing, and one
  above it, stay until the pass is over: refused.
- **The time** goes to the movers as it came: 0, twice the same, or back. Whether movers run is said apart from the time, also at 0.
- **A mover that stopped** is not asked again until somebody says that it goes on. That may come from another mover in a pass, and in a branch
  that does not hang yet. One that must look for itself whether there is work is asked in every pass.
- A mover may say "leave this branch out". It is not asked at time 0. What is left out keeps its ball, which still counts, and nothing that
  waited there is lost.
- Hidden changes nothing in a pass.

## Balls

- A thing without children: a ball of its own, placed in the world, for a shape also when its radius is 0. Or one that is given in the world, as for grass and particles.
- **A bent shape** has the balls of its bones joined, not one of its own. `[own]`, to be confirmed: for each bone the ball that the model file gives
  with it, placed by the world place of the bone, in the order of the bones, without those of radius 0. It is made again in every pass that
  comes by. A bone that comes later in the walk than the shape counts with its place of the pass before.
- A thing with children always has the balls of the children joined, by number. One that is set by hand lasts until the next pass.
  The first is copied. A child with radius 0 does not count, a hidden one does.
- When no child counts the radius is 0 and the middle stays as it was.
- A thing that shows one child has the ball of that child. Without a chosen child the ball stays as it was. Only the chosen child gets a pass.
- What turns to the camera: its middle is its own place, and it holds the ball of the children however they are turned.
- Hiding, hanging and taking out change no ball before the next pass.

## Children

- They have numbers from 0. Taking one out leaves a hole. The row gets one shorter when it was the last one.
- Hanging: at the end, in the first hole, or at a number. At a number, what was there is taken out. Past the end the row grows, with holes.
- Closing the holes changes the numbers.
- A hole, and a number past the end, give nothing.
- A thing that hangs somewhere is taken out there first.
- Under itself or under something below it: refused, and nothing changes. `[own]`

## Finding

- **By name:** the thing itself, then its children by number, each with all below it before the next. The first one wins. Every letter counts,
  capitals too. A thing without a name is never found. Hidden things are.
- **By a table** from names to things, for models with named animations: there the last one that was added wins. The two can give another
  thing for the same name, and the game needs both.
- **By a ray:** what is hidden is left out with all below it, then the balls. The part gives the shapes that are left, by number; who asks holds
  the ray against their triangles. Only the child that is shown takes part. `[own]`

## Sight

For one view, from a thing that the caller picks. For each thing:

1. hidden: stop, for all below too;
2. its ball against the planes of the view, as [core](../core) does it. Outside: stop. A plane that has the whole ball on its inner side is not
   looked at any more for what is below;
3. it draws nothing and its ball has radius 0: stop;
4. its watcher has its turn, and may say stop;
5. a shape goes at the end of the list, then its children by number.

Out comes the list of shapes **in the order of the walk**, with the places and balls of that moment as plain numbers. Who draws sorts them, and
never looks in the tree. That one also copies nothing: what is drawn has to live until it is drawn.

- A shape with radius 0 goes in the list when its middle is in sight. It does not count in the balls above it, so when those stand wholly on the
  inner side of a plane, it is not held against that plane.
- **A watcher** has the view in hand. It can:
  - let the branch fade; what is said above and below it is multiplied;
  - pick children, in an order of its own and each with its own fading: one by distance, two while one fades into the other, or
    two with a plane between them;
  - turn the thing, with all below it, until the next pass;
  - say that what comes from the branch keeps its order;
  - leave notes for the one who draws, before and after what is below.
- A picked child that the last pass did not come by, because another one was shown, is updated right there with the time of that pass.

## Copies

| The copy has its own | It shares |
|---|---|
| things, places, numbers, holes also at the end, which child is shown, what is hidden | names |
| movers and the watcher, in the state of those of the model | what is drawn |
| the list of bones, pointing at the bones of the **copy** | how much each bone pulls |
| extra data | extra data that says it is shared |

- It hangs nowhere, and has no place or ball in the world before its first pass.
- What pointed inside the model points inside the copy. What pointed out of it still points there.
- Nothing changes in the model, and it is never given away itself: everybody gets a copy.

## Life

- A thing lives as long as somebody holds it. Its parent does; a child does not hold its parent.
- It ends on the thread that lets go last, with all below it that nobody else holds.

# The design

All of this is `[own]`.

## In memory

Each thing is one object that never moves, and others hold it with `Held`, a pointer that counts. A child is held by the row of its parent and points
back without holding. Ending goes from one thing to the next without calls in calls, and so does a pass, so no depth of a tree can break the
stack.

Not chosen: rows of plain numbers for the whole world, with a number for each thing. A pass over them would be faster when much moves. But a
branch that was built elsewhere would have to be taken over thing by thing on the main thread, and most of the world stands still.

## How a pass finds its work

A thing **waits** when it has work: its place must be worked out, its ball must be made again, a mover wants another turn, or something below
it waits. Each thing has one bit for each of its children that says whether that child waits.

- A change sets the bit in the parent, then in the parent of that, and stops at the first bit that is set already.
- A pass goes only where a bit is set, in order of number. A tree that stands still costs one look at its top. One thing that moves among
  10,000 others in one group costs a look at 157 numbers of 64 bits, and the balls of its neighbours.
- When a world place comes out other than it was, all children wait. When it comes out the same, nothing below needs to know.
- When a ball comes out other than it was, the parent makes its ball again. Otherwise it stops there.
- What was not visited still waits, because the bit goes off only when the work is done.
- A mover says after each turn whether it wants another one. After it said no, somebody has to call `Wake`, for it or for all of the thing.
- **Never memory:** the bits grow when a child is hung, not in a pass.

What changes during a pass: a thing that comes later in the order is done in this pass, one that was done already in the next. What is just
being passed over cannot be taken out of its parent.

## Names and pointers

A name never changes once it is made, so a model and its copies share it. It carries a sum of its letters, and finding looks at that first.

A pointer from one thing to another that is not its parent or child is a `Link`. It holds nothing, and is empty when the thing has ended. Were it to
hold, a shape that hangs under its own bone would hold itself and never end.

## Threads

- A branch belongs to one thread at a time. There is no lock in it, and two branches that do not hang together share nothing but the count of
  their holders. That count may go up and down on several threads.
- **Handing over** is moving a `Held` through a queue with a lock. That lock also makes the other thread see all that was written.
- The one who builds a branch does well to give its top the place that it will have in the world, and to update it. When it is hung under a
  parent that stands at no place of its own, everything comes out the same, so the pass of the main thread works out the top alone.
- Several threads may read one branch that nobody changes.

## Copying

`Copy` only reads the model, so several threads can copy one at the same time, as long as nobody changes it. It goes over the model twice. The
first time it makes the things and asks each mover for one of its own. It writes down which is the copy of which. The second time it
points the bones inside the copy and calls `Follow` on each mover, with that list in hand. A mover must say how it is copied, or it does not
compile; so none is forgotten without anybody noticing.

## The walk of sight

The list belongs to the caller, who fills it again for each frame and each view. It asks for memory only when there is more to see than ever
before. The steps of the walk stand in it too, so there are no calls in calls. One watcher for a thing is enough: who wants two hangs one more
thing in between.

The walk may change the tree, by its watchers. So it runs on the thread that has the tree at that moment, and no two walk one tree at the same time.
