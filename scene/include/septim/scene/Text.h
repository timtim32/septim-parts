// A name that several things may share: it never changes once it is made.
#ifndef SEPTIM_SCENE_TEXT_H
#define SEPTIM_SCENE_TEXT_H

#include "septim/scene/Held.h"

namespace septim
{
namespace scene
{
class Text final
{
public:
    // Null for no text and for an empty one: to the game that is the same.
    static Held<const Text> Make(const char* from);
    Text(const Text&) = delete;
    Text& operator=(const Text&) = delete;

    const char* Get() const noexcept { return reinterpret_cast<const char*>(this + 1); } // It ends in a zero.
    std::uint32_t Sum() const noexcept { return sum; }
    // Byte by byte, so capitals count.
    bool Is(const char* other, std::uint32_t itsSum) const noexcept;
    // Equal texts have the same one.
    static std::uint32_t SumOf(const char* text) noexcept;

    void Hold() const noexcept { holders.Add(); }
    void LetGo() const noexcept;

private:
    explicit Text(std::uint32_t s) noexcept : sum(s) {}
    ~Text() = default;

    mutable Holders holders;
    std::uint32_t sum; // The letters come behind this, in the same piece of memory.
};
} // namespace scene
} // namespace septim

#endif
