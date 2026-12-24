# Draws: what the part must do

To draw something, a graphics card must know which shaders to use, how colours mix, whether depth counts and which pictures the
shader reads. The game says that piece by piece, and a setting stays until somebody changes it, so what a draw looks like
depends on all that came before. Here **a draw is one complete order**.

The part checks the order, gives every different set of settings a number, and says what the card must be told anew. It does not
talk to a card, keeps no global state and starts no threads. `[own]`

`[code]` is what the describing side found in the game, `[counted]` what it counted in the running game, `[card]` how graphics
cards work, `[own]` a choice.

## Words

- **New** is the colour that the shader gives, **there** the one already in the picture.
- **Place**: one of the 16 numbered spots where a shader looks for a picture.
- **Cut-out**: pixels whose alpha is too low are not drawn, as with leaves. The **cut-off** is that limit.
- **Pass**: draws into the same picture, depth picture and **window**, the part of them that is drawn into.

## A draw

- Nothing is left over from the draw before: the same order gives the same result at any place in the row. `[own]`
- Every place that the shader reads has a picture, or the order is refused with the number of the place. A picture at a place that
  is not read does not count. `[own]`
- The order of the draws stays as given, because mixing depends on it. A far thing that fades is drawn twice in a row, for
  its colour and for its alpha; both are needed. `[counted]`
- Settings that do the same are the same: `[own]`
  - without mixing its factors do not count;
  - without the depth test its comparison does not count, and no depth is written either `[card]`;
  - without cut-out its comparison and the cut-off do not count;
  - without stencil nothing of it counts;
  - how a channel mixes that is not written does not count.
- The cut-off is no part of the settings, because it differs so often. It is a number for the shader: a pixel is held to
  cut-off / 255, and its alpha is not rounded first. `[counted]`
- A draw that writes nothing at all is a good order. The game lets the card count its pixels, to know how much of the sun is
  seen. `[code]`

## Settings

- New times its factor is joined with there times its factor, and alpha can have factors of its own. The game only adds. `[counted]`
- Depth goes from 0 near to 1 far. The usual test is "nearer or same", because things are drawn twice in the same place. `[counted]`
- The front of a triangle is where its corners run against the clock on the screen. In a strip every second one turns round,
  which changes nothing. A mirrored object has its sides the other way round; the order says so. `[code]`
- Depth can be moved a little, by a fixed part of its range and by the slope of the triangle. Both can be below 0; both 0 is not moved.
  The game does it for one kind of draw: a surface that gets the shadow which a lamp throws of a person is drawn once more on top
  of itself, cut by the planes of the lamp, and has to win from the first time. `[code]`
- Lines and several samples per pixel are never used, and left out. `[counted]`

## Pictures

- A picture without smaller sizes is read without them, whatever the order asks. `[code]`
- A picture that is drawn into cannot be read by the same draw: refused. `[own]`

## Passes

- A new one starts when the picture, the depth picture or the window changes, or when something is cleared. `[code]` At its start
  the card must be told everything.
- What was there stays, unless it is cleared, or the order says that every pixel is drawn. `[own]`
- Each side of a lamp has its own window in one shared depth picture. Clearing touches only the window. `[counted]`
- The card needs every window half a pixel further to the right and down, or everything is a little blurred. `[code]`
- A cut is a rectangle in the picture, not in the window. Only the interface uses it. `[counted]`

## How fast

Under 0.2 microseconds a draw; a picture has up to 4,800. The card is told no more than what differs from the draw before. `[own]`
