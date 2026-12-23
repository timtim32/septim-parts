#include "Check.h"
#include "septim/movie/Place.h"

#include <climits>

using namespace septim::movie;

namespace
{
void CheckRect(const Rect& r, int x, int y, int width, int height)
{
    CHECK_EQ(r.x, x);
    CHECK_EQ(r.y, y);
    CHECK_EQ(r.width, width);
    CHECK_EQ(r.height, height);
}
} // namespace

TEST_CASE("place: equal shapes fill the window both ways")
{
    CheckRect(Place(1280, 720, 1920, 1080, Fit::Inside), 0, 0, 1920, 1080);
    CheckRect(Place(1280, 720, 1920, 1080, Fit::Fill), 0, 0, 1920, 1080);
    CheckRect(Place(1280, 720, 640, 360, Fit::Inside), 0, 0, 640, 360);
}

TEST_CASE("place: a wide window")
{
    CheckRect(Place(1280, 720, 3440, 1440, Fit::Inside), 440, 0, 2560, 1440);
    CheckRect(Place(1280, 720, 3440, 1440, Fit::Fill), 0, -247, 3440, 1935);
}

TEST_CASE("place: a narrow window")
{
    CheckRect(Place(1280, 720, 1024, 768, Fit::Inside), 0, 96, 1024, 576);
    CheckRect(Place(1280, 720, 1024, 768, Fit::Fill), -170, 0, 1365, 768);
}

TEST_CASE("place: a narrow movie in a wide window")
{
    CheckRect(Place(640, 480, 1920, 1080, Fit::Inside), 240, 0, 1440, 1080);
    CheckRect(Place(640, 480, 1920, 1080, Fit::Fill), 0, -180, 1920, 1440);
}

TEST_CASE("place: the window is covered or never left, for every size")
{
    bool good = true;
    for (int w = 1; w < 200; w += 3)
        for (int h = 1; h < 200; h += 7)
        {
            const Rect in = Place(16, 9, w, h, Fit::Inside);
            good = good && in.x >= 0 && in.y >= 0 && in.x + in.width <= w && in.y + in.height <= h;
            const Rect fill = Place(16, 9, w, h, Fit::Fill);
            good = good && fill.x <= 0 && fill.y <= 0 && fill.x + fill.width >= w && fill.y + fill.height >= h;
        }
    CHECK(good);
}

TEST_CASE("place: impossible sizes")
{
    CheckRect(Place(0, 720, 100, 100, Fit::Inside), 0, 0, 0, 0);
    CheckRect(Place(1280, 720, 0, 100, Fit::Fill), 0, 0, 0, 0);
    CHECK_EQ(Place(1, INT_MAX, INT_MAX, 1, Fit::Fill).height, INT_MAX);
}
