#include "septim/controls/Strokes.h"

#include "Sums.h"

namespace septim::controls
{
namespace
{
constexpr double USUAL_HEIGHT = 1080; // Up to here one count is one point.
bool Repeats(std::uint8_t key)
{
    return key == KEY_BACKSPACE || key == KEY_DELETE || key == KEY_LEFT || key == KEY_RIGHT;
}
double Thousandths(float number) { return Held(number, 1, 1e9) / 1000; }
} // namespace

void Strokes::Add(Stroke stroke) noexcept
{
    if (stroke.down && Repeats(stroke.key))
    {
        repeats = stroke.key;
        begins = true;
    }
    else if (!stroke.down && stroke.key == repeats)
        repeats = 0;
    if (count < MOST)
        list[(first + count++) % MOST] = stroke;
}
void Strokes::Go(double seconds, const Settings& settings) noexcept
{
    if (repeats == 0)
        return;
    if (begins)
    {
        begins = false;
        wait = Thousandths(settings.repeatAfter);
        return;
    }
    wait -= Seconds(seconds);
    if (wait > 0)
        return;
    // Behind the time by several: only one comes.
    const double every = Thousandths(settings.repeatEvery);
    wait = every - std::fmod(-wait, every);
    if (count == 0)
        list[(first + count++) % MOST] = {repeats, true};
}
bool Strokes::Next(Stroke& stroke) noexcept
{
    if (count == 0)
        return false;
    stroke = list[first];
    first = (first + 1) % MOST;
    --count;
    return true;
}

MenuKey MenuKeyOf(Stroke stroke, bool shift, bool mouseMoves) noexcept
{
    if (!stroke.down)
        return MenuKey::None;
    switch (stroke.key)
    {
    case KEY_ENTER:
        return mouseMoves ? MenuKey::None : MenuKey::Yes;
    case KEY_UP:
        return MenuKey::Up;
    case KEY_DOWN:
        return MenuKey::Down;
    case KEY_LEFT:
        return shift ? MenuKey::PageLeft : MenuKey::Left;
    case KEY_RIGHT:
        return shift ? MenuKey::PageRight : MenuKey::Right;
    default:
        return MenuKey::None;
    }
}

bool MayType(std::uint8_t key, char32_t letter, const Settings& settings) noexcept
{
    return key != ConsoleKey(settings) && letter != U'|';
}

void Arrow::Go(float right, float down, double width, double height) noexcept
{
    const double times = height > USUAL_HEIGHT ? Held(height, 0, 1e6) / USUAL_HEIGHT : 1;
    const auto moved = [&](double at, float by, double size)
    {
        const double to = at + static_cast<double>(by) * times;
        return std::isnan(to) ? 0 : Held(to, 0, std::max(Held(size, 0, 1e6) - 1, 0.0));
    };
    x = moved(x, right, width);
    y = moved(y, down, height);
}
} // namespace septim::controls
