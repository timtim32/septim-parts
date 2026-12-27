# Pictures

Says what is in a picture file: its size, its format, and where each of its levels begins. It opens no files and talks to no
graphics card, has no dependencies, keeps no global state and starts no threads.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

Reads `.dds`, `.bmp` and `.tga`, makes the smaller levels when a file has none, and packs and unpacks DXT.

## Use

```cpp
#include "septim/pictures/Picture.h"

using namespace septim::pictures;

std::string error;
const Setting setting{1, 4}; // The player's: leave out the largest level, but keep at least four.
const std::optional<Picture> picture = Read(bytes.data(), bytes.size(), "textures\\clutter\\bowl.dds", setting, error);
if (!picture)
    Log(error); // "the file ends inside its first level"
for (std::uint32_t face = 0; face < picture->faces; ++face)
    for (std::uint32_t level = 0; level < picture->levels; ++level)
        Upload(face, level, picture->At(level, face)); // bytes, size, width, height, depth
```

- **The answer points into the bytes of the file.** Keep those until you are done with it. What was made here, and the points
  of a `.bmp` or `.tga`, is in `own`, which a copy of the picture shares.
- **Levels are made by itself** for a flat picture or a cube with only one; `made` says how many. Set `makeLevels` to false
  for reflections, which must stay as sharp as they are, and for a picture of which you need only the first level.
- **`width` and `fileWidth`:** the first is that of the first level you get, the second that of the file. They differ when
  the setting left levels out.
- **`note`** says what is wrong with a file that could be used all the same, for the log.
- **Formats:** [Format.h](include/septim/pictures/Format.h) has the name in Vulkan of each, and what red, green, blue and alpha
  are read from; `ForCard` gives both as the numbers that Vulkan wants. `HasAlpha` says whether the alpha can tell anything: a
  bump picture without one has nothing to say about shine.
- **Reflections** are flat pictures here. Putting one on six sides is up to the caller.

[Points.h](include/septim/pictures/Points.h) is for points that do not come from a file, and for cards that lack a format:

```cpp
#include "septim/pictures/Points.h"

// A face: packed as DXT5, with all levels.
const auto face = FromPoints({Format::Rgba8, points.data(), points.size(), 256, 256}, Format::Dxt5, true, error);
// The picture in a saved game: from 24 to 32 bits.
const auto shot = FromPoints({Format::Rgb8, points.data(), points.size(), width, height}, Format::Bgra8, false, error);
// Any picture as 32 bits a point.
const auto plain = ToPoints(*picture, Order::RedFirst, error);
```

## Design

- **A level is the mean of what lies under each point,** worked out from the level above it before that is packed. So the
  small losses of packing do not add up. On a side with an odd number of points each point covers a little more than two,
  so nothing at the edge is lost.
- **Holes in DXT1.** The black of a hole does not count in the mean, so edges stay green. From which alpha on a point is
  solid is chosen for each level, so that as large a part is solid as in the first one. Points with the same alpha are
  solid together or not at all.
- **Packing DXT** is our own: the line along which the colours of a block differ most, and then the ends that fit best by
  least squares. A block of one colour takes its ends from a table.
- Calculating is in whole numbers of 16 bits, and in floats for the formats with a sign or a point.

## Checked

- All 20,153 pictures of the game: format, size, and the bytes of every level are the same as with the present reader.
- Every format, on files made in the tests, and 100,000 damaged files: always a picture or a reason.
- Colours: 11 formats of plain points give the same as the present slow reader. Pictures of the game in DXT1, DXT3 and
  DXT5 differ by at most 1 of 255 from what macOS makes of them, by way of a `.bmp` and a `.tga`.
- Made levels of the 5,822 pictures of the game that have only one:

| | Pictures | Off from the exact mean, of 255 | The same with a simple packer |
|---|---|---|---|
| DXT1 | 51 | 5.1 | 6.3 |
| DXT3 | 4474 | 4.2, alpha 1.5 | 5.3 |
| DXT5 | 1199 | 4.8, alpha 1.7 | 6.0 |
| 32 bits | 50 | 0.2 | |
| 16 bits | 48 | 2.1 | |

These are square means over the made levels. The simple packer takes the two corners of the box around the colours. In the
three pictures with holes the solid part of a level is 1.0% off on average and 4.2% at most; with the rule "a hole when
three of the four are" that is 1.5% and 4.6%. How the present levels themselves look was not measured.

The table is from before the packer became faster. The present one is as good on the pictures below.

**Time, on one thread of an Apple M5 Pro,** for all smaller levels of pictures that have only the first. "Old" is this
part before 24 December 2026; both were measured side by side, each picture 15 times, and the quickest counts.

| | Old | Now | Off from the exact mean, old | Now |
|---|---|---|---|---|
| Made up: 3 of DXT1, 512 x 512 | 6.1 ms | 2.9 ms | 5.16 | 5.14 |
| 3 of DXT3 | 6.2 ms | 3.0 ms | 5.16, alpha 3.46 | 5.14, alpha 3.46 |
| 3 of DXT5 | 7.0 ms | 3.1 ms | 5.16, alpha 2.29 | 5.14, alpha 2.29 |
| Of the game: 6 of DXT3 | 2.3 ms | 1.0 ms | 3.96, alpha 2.66 | 3.94, alpha 2.66 |
| 2 of DXT5 | 2.8 ms | 1.3 ms | 3.63, alpha 2.46 | 3.61, alpha 2.46 |

So a point takes 2.9 to 4.0 nanoseconds, where it took 6.6 to 8.9. Not measured: the 269 pictures of the load that gave
the reason for this, a processor of another make, and other compilers than Apple's.

**On 26 December 2026 the ends came to cost less,** and the packer tries once more. All levels of made-up pictures on one thread of a Windows PC, with
MSVC; the middle of five turns, each the middle of 10 rounds or more. The distance is the square mean from the exact mean.

| | Before | Now | Off, before | Now |
|---|---|---|---|---|
| DXT1, 1024 x 1024 | 23.3 ms | 20.0 ms | 5.173 | 5.173 |
| DXT1, 256 x 256 | 1.54 ms | 1.32 ms | 5.015 | 5.015 |
| DXT3, 1024 x 1024 | 23.8 ms | 20.3 ms | the same | |
| DXT3, 256 x 256 | 1.56 ms | 1.35 ms | the same | |
| DXT5, 1024 x 1024 | 26.1 ms | 22.5 ms | the same | |
| DXT5, 256 x 256 | 1.72 ms | 1.48 ms | the same | |

- **The ends are a straight line through the colours,** counted from their mean, with the steps as the places along it. That takes five sums, where it took nine.
- **The first smaller level comes straight from the blocks,** when both sides are multiples of four and there are no
  holes. That gives the same numbers as unpacking first; a test compares them.
- **The packer finds the place of a point on the line between the two ends,** instead of its distance to every colour.
- **No code for one kind of processor.** The loops are plain, and the compiler makes them wide.

`pictures_time [FILE.dds...]` measures the time and the error; without files it makes up its own pictures.

`picture_info FILE...` says in a line of JSON what is in a picture.
