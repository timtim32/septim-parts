// A pointer that counts who holds a thing. The last one that lets go ends it.
#ifndef SEPTIM_SCENE_HELD_H
#define SEPTIM_SCENE_HELD_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace septim
{
namespace scene
{
// Of one object: as with a plain pointer, one Held belongs to one thread at a time. Several of them may hold the same
// object from several threads.
template <typename T> class Held
{
public:
    Held() noexcept = default;
    Held(std::nullptr_t) noexcept {}
    explicit Held(T* to) noexcept : thing(to)
    {
        if (thing != nullptr)
            thing->Hold();
    }
    Held(const Held& other) noexcept : Held(other.thing) {}
    Held(Held&& other) noexcept : thing(other.thing) { other.thing = nullptr; }
    // To a base.
    template <typename Other> Held(const Held<Other>& other) noexcept
    {
        thing = other.Get();
        if (thing != nullptr)
            thing->Hold();
    }
    Held& operator=(Held other) noexcept
    {
        std::swap(thing, other.thing);
        return *this;
    }
    ~Held()
    {
        if (thing != nullptr)
            thing->LetGo();
    }

    T* Get() const noexcept { return thing; }
    // Without letting go: the caller holds it now.
    T* Release() noexcept
    {
        T* const r = thing;
        thing = nullptr;
        return r;
    }
    T* operator->() const noexcept { return thing; }
    T& operator*() const noexcept { return *thing; }
    explicit operator bool() const noexcept { return thing != nullptr; }
    bool operator==(const Held& other) const noexcept { return thing == other.thing; }
    bool operator!=(const Held& other) const noexcept { return thing != other.thing; }

private:
    T* thing = nullptr;
};

class Holders
{
public:
    void Add() noexcept { count.fetch_add(1, std::memory_order_relaxed); }
    // True for the last one. It then sees all that the others wrote before they let go.
    bool Drop() noexcept { return count.fetch_sub(1, std::memory_order_acq_rel) == 1; }
    std::uint32_t Count() const noexcept { return count.load(std::memory_order_relaxed); }

private:
    std::atomic<std::uint32_t> count{0};
};

// What several can hold, and ends by itself.
class Shared
{
public:
    Shared() = default;
    Shared(const Shared&) = delete;
    Shared& operator=(const Shared&) = delete;
    virtual ~Shared() = default;

    void Hold() const noexcept { holders.Add(); }
    void LetGo() const noexcept
    {
        if (holders.Drop())
            delete this;
    }

private:
    mutable Holders holders;
};
} // namespace scene
} // namespace septim

#endif
