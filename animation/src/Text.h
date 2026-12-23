// Comparing the names and texts of the files, in which capitals do not matter.
#ifndef SEPTIM_ANIMATION_TEXT_H
#define SEPTIM_ANIMATION_TEXT_H

#include <cstddef>
#include <string>
#include <string_view>

namespace septim::animation::detail
{
// Only the letters of ASCII, so that the language of the computer does not matter.
inline char Lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

inline bool SameText(std::string_view a, std::string_view b)
{
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (Lower(a[i]) != Lower(b[i]))
            return false;
    return true;
}
inline bool BeginsWith(std::string_view text, std::string_view with)
{
    return text.size() >= with.size() && SameText(text.substr(0, with.size()), with);
}
inline std::string Lowered(std::string_view text)
{
    std::string lowered(text);
    for (char& c : lowered)
        c = Lower(c);
    return lowered;
}
} // namespace septim::animation::detail

#endif
