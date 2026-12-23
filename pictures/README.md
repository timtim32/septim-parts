# Pictures

Says what is in a picture file: its size, its format, and where each of its levels begins. It opens no files and talks to no
graphics card, has no dependencies, keeps no global state and starts no threads.

- [BEHAVIOUR.md](BEHAVIOUR.md): what the part must do.
- [QUESTIONS.md](QUESTIONS.md): what is open.

**State:** reads `.dds` files. Not built yet: making levels, `.bmp` and `.tga`, turning a level into 32 bits a point, and the
functions for loose points.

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

- **The answer points into the bytes of the file.** Keep those until you are done with it.
- **`width` and `fileWidth`:** the first is that of the first level you get, the second that of the file. They differ when
  the setting left levels out.
- **`note`** says what is wrong with a file that could be used all the same, for the log.
- **Formats:** [Format.h](include/septim/pictures/Format.h) has the name in Vulkan of each, and what red, green, blue and alpha
  are read from.
- **Reflections** are flat pictures here. Putting one on six sides is up to the caller.

## Checked

- All 20,153 pictures of the game: format, size, and the bytes of every level are the same as with the present reader.
- Every format, on files made in the tests, and 60,000 damaged files: always a picture inside the file or a reason.

`picture_info FILE...` says in a line of JSON what is in a picture.
