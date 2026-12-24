// For the tests of the lists: an object that knows how many are alive, and a pointer that counts.
#ifndef SEPTIM_CORE_TESTS_COUNTED_H
#define SEPTIM_CORE_TESTS_COUNTED_H

#include <functional>
#include <utility>

namespace counted
{
struct Thing
{
    explicit Thing(int& alive_, int number_ = 0) : alive(alive_), number(number_) { ++alive; }
    ~Thing()
    {
        --alive;
        if (atEnd)
            atEnd();
    }
    Thing(const Thing&) = delete;
    Thing& operator=(const Thing&) = delete;

    int& alive;
    int number;
    int users = 0;
    std::function<void()> atEnd;
};

class Pointer
{
public:
    Pointer() = default;
    Pointer(Thing* t) : thing(t) { Hold(); }
    Pointer(const Pointer& other) : thing(other.thing) { Hold(); }
    Pointer(Pointer&& other) noexcept : thing(other.thing) { other.thing = nullptr; }
    Pointer& operator=(Pointer other) noexcept
    {
        std::swap(thing, other.thing);
        return *this;
    }
    ~Pointer()
    {
        if (thing != nullptr && --thing->users == 0)
            delete thing;
    }
    Thing* operator->() const { return thing; }
    bool operator==(const Pointer& other) const { return thing == other.thing; }

private:
    void Hold()
    {
        if (thing != nullptr)
            ++thing->users;
    }
    Thing* thing = nullptr;
};
} // namespace counted

#endif
