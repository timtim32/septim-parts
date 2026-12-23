#include "septim/pictures/Picture.h"

#include "Dds.h"

#include <cstring>
#include <exception>

namespace septim::pictures
{
std::optional<Picture> Read(const std::uint8_t* file, std::size_t size, std::string_view, const Setting& setting,
                            std::string& error) noexcept
{
    try
    {
        error.clear();
        if (!file || size < 4)
            error = "the file is empty, or nearly so";
        else if (std::memcmp(file, "DDS ", 4) == 0)
            return detail::ReadDds(file, size, setting, error);
        else
            error = "not a kind of picture that can be read";
    }
    catch (const std::exception&)
    {
        error.assign("out of memory"); // Short enough to need none itself.
    }
    return std::nullopt;
}
} // namespace septim::pictures
