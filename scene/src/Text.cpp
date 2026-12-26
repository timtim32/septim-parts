#include "septim/scene/Text.h"

#include <cstring>
#include <new>

namespace septim
{
namespace scene
{
std::uint32_t Text::SumOf(const char* text) noexcept
{
    std::uint32_t sum = 2166136261U; // FNV-1a.
    for (; *text != 0; ++text)
        sum = (sum ^ static_cast<unsigned char>(*text)) * 16777619U;
    return sum;
}

Held<const Text> Text::Make(const char* from)
{
    if (from == nullptr || *from == 0)
        return {};
    const std::size_t bytes = std::strlen(from) + 1;
    void* const memory = ::operator new(sizeof(Text) + bytes);
    std::memcpy(static_cast<char*>(memory) + sizeof(Text), from, bytes);
    return Held<const Text>(::new (memory) Text(SumOf(from)));
}

bool Text::Is(const char* other, std::uint32_t itsSum) const noexcept
{
    return sum == itsSum && std::strcmp(Get(), other) == 0;
}

void Text::LetGo() const noexcept
{
    if (!holders.Drop())
        return;
    this->~Text();
    ::operator delete(const_cast<Text*>(this));
}
} // namespace scene
} // namespace septim
