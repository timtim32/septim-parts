// Damaged .egm, .egt, .tri and .ctl files, from the made-up ones in faces/tests/cases.
#include "../../faces/tests/CaseFiles.h"
#include "Reader.h"

#include <cmath>

namespace damage
{
namespace
{
using namespace septim::faces;

std::vector<Good> Files()
{
    std::vector<Good> files;
    for (const char* name :
         {"shape-small.egm", "shape-one-point.egm", "shape-no-points.egm", "shape-as-the-game.egm", "colour-small.egt",
          "colour-odd.egt", "colour-eight-wide.egt", "colour-as-the-game.egt", "moves-hair.tri", "moves-eye.tri",
          "moves-both.tri", "moves-everything.tri", "moves-place-per-point.tri", "moves-no-places.tri",
          "control-small.ctl", "longer-moves-both.tri"})
        files.push_back({name, Load(std::string("files/") + name)});
    return files;
}

template <class T> bool Take(T& file, const std::uint8_t* bytes, std::size_t size, Answer& answer)
{
    std::string error;
    const bool yes = Read(bytes, size, file, error);
    answer.Said(yes, error);
    return yes;
}

void Try(const std::string& name, const std::uint8_t* bytes, std::size_t size, Chance&, Answer& answer)
{
    std::vector<float> person(200, 0.5f);
    if (EndsWith(name, ".egm"))
    {
        ShapeFile file;
        if (!Take(file, bytes, size, answer) || file.points > 100000)
            return;
        std::vector<float> points(std::size_t{file.points} * 3);
        MoveToShape(&file, RowOf(person), RowOf(person), points.data(), file.points);
    }
    else if (EndsWith(name, ".egt"))
    {
        ColourFile file;
        if (!Take(file, bytes, size, answer) || file.scales.empty())
            return;
        std::vector<std::uint8_t> picture(std::size_t{file.rows} * file.columns * 4);
        MakeColours(&file, RowOf(person), 0, picture.data(), picture.size());
        MakeColours(&file, RowOf(person), 5, picture.data(), picture.size());
    }
    else if (EndsWith(name, ".tri"))
    {
        MovementFile file;
        if (!Take(file, bytes, size, answer))
            return;
        std::vector<float> points(file.places.begin(), file.places.begin() + file.points * std::ptrdiff_t{3});
        for (std::size_t i = 0; i <= file.differences.size(); ++i)
            AddDifference(file, i, 0.5f, points.data(), file.points);
        for (std::size_t i = 0; i <= file.positions.size(); ++i)
            AddPosition(file, i, 0.5f, file.places.data(), file.places.size() / 3, points.data(), file.points);
    }
    else
    {
        ControlFile file;
        if (!Take(file, bytes, size, answer))
            return;
        for (const Sliders* sliders : {&file.shape, &file.colour})
            for (std::size_t i = 0; i <= sliders->names.size(); ++i)
                SetSlider(*sliders, i, 1, person.data(), person.size());
        for (const Traits* traits : {&file.shapeTraits, &file.colourTraits})
            SetTraits(*traits, 40, 1, person.data(), person.size());
    }
}
} // namespace

// As in the tests of the part: a name takes 24 to 40 bytes in memory and as few as 4 in the file.
const Reader FACES{"faces", 1000, 12, Files, Try};
} // namespace damage
