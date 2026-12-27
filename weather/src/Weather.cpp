#include "septim/weather/Weather.h"

namespace septim::weather
{
namespace
{
template <class T> const T* FindIn(const std::vector<T>& all, Id id)
{
    if (id != 0)
        for (const T& one : all)
            if (one.id == id)
                return &one;
    return nullptr;
}
} // namespace

const Weather* Almanac::FindWeather(Id id) const noexcept { return FindIn(weathers, id); }
const Climate* Almanac::FindClimate(Id id) const noexcept { return FindIn(climates, id); }
const Region* Almanac::FindRegion(Id id) const noexcept { return FindIn(regions, id); }
} // namespace septim::weather
