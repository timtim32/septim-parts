#include "septim/pictures/Picture.h"

#include "Dds.h"
#include "Levels.h"
#include "Others.h"

#include <algorithm>
#include <cstring>
#include <exception>

namespace septim::pictures
{
namespace
{
bool EndsWith(std::string_view name, std::string_view ending)
{
    const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
    return name.size() >= ending.size() &&
           std::equal(ending.begin(), ending.end(), name.end() - static_cast<std::ptrdiff_t>(ending.size()),
                      [&](char a, char b) { return a == low(b); });
}
} // namespace

std::optional<Picture> Read(const std::uint8_t* file, std::size_t size, std::string_view name, const Setting& setting,
                            std::string& error) noexcept
{
    try
    {
        error.clear();
        std::optional<Picture> picture;
        if (!file || size < 4)
            error = "the file is empty, or nearly so";
        else if (std::memcmp(file, "DDS ", 4) == 0)
            picture = detail::ReadDds(file, size, setting, error);
        else if (std::memcmp(file, "BM", 2) == 0)
            picture = detail::ReadBmp(file, size, error);
        else if (EndsWith(name, ".tga") || EndsWith(name, ".targa"))
            picture = detail::ReadTga(file, size, error);
        else
            error = "not a kind of picture that can be read";
        if (picture && setting.makeLevels && picture->levels == 1 && picture->shape != Shape::Volume &&
            std::max(picture->width, picture->height) > 1)
            detail::AddLevels(*picture);
        return picture;
    }
    catch (const std::exception&)
    {
        error.assign("out of memory"); // Short enough to need none itself.
        return std::nullopt;
    }
}
} // namespace septim::pictures
