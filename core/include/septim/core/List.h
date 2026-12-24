// A row in which a position stays good until its own item goes, whatever happens to the others. Items never move in
// memory.
#ifndef SEPTIM_CORE_LIST_H
#define SEPTIM_CORE_LIST_H

#include "septim/core/Slots.h"

#include <new>
#include <type_traits>

namespace septim
{
namespace core
{
template <typename T> class List
{
public:
    class Item
    {
    public:
        T value;
        Item* Next() const { return next; }
        Item* Previous() const { return previous; }

    private:
        friend class List;
        explicit Item(T&& v) : value(std::move(v)) {}
        Item *next = nullptr, *previous = nullptr;
    };
    // Points at one item, or is null: no position. for (auto p = list.Front(); p != nullptr; p = p->Next())
    using Position = Item*;

    List() = default;
    List(const List&) = delete; // The positions would point into the other one.
    List& operator=(const List&) = delete;
    List(List&& other) noexcept { Swap(other); }
    List& operator=(List&& other) noexcept
    {
        List mine(std::move(other));
        Swap(mine);
        return *this;
    }
    ~List() { RemoveAll(); }
    void Swap(List& other) noexcept
    {
        std::swap(front, other.front);
        std::swap(end, other.end);
        std::swap(size, other.size);
        slots.Swap(other.slots);
    }

    std::uint32_t Size() const { return size; }
    Position Front() const { return front; }
    Position End() const { return end; } // The last item.

    Position AddFront(T value) noexcept { return Link(Make(std::move(value)), nullptr, front); }
    Position AddEnd(T value) noexcept { return Link(Make(std::move(value)), end, nullptr); }
    // Before no position is at the end, and after it at the front.
    Position InsertBefore(Position at, T value) noexcept
    {
        return Link(Make(std::move(value)), at != nullptr ? at->previous : end, at);
    }
    Position InsertAfter(Position at, T value) noexcept
    {
        return Link(Make(std::move(value)), at, at != nullptr ? at->next : front);
    }

    // The first one that is equal, or null. FindFrom begins with the item at `from` itself.
    Position Find(const T& value) const { return FindFrom(front, value); }
    Position FindFrom(Position from, const T& value) const
    {
        while (from != nullptr && !(from->value == value))
            from = from->next;
        return from;
    }

    // Takes out the first one that is equal. False when there is none.
    bool Remove(const T& value) noexcept
    {
        const Position at = Find(value);
        if (at == nullptr)
            return false;
        RemovePosition(at);
        return true;
    }

    // Gives the position of the next one, or null after the last.
    Position RemovePosition(Position at) noexcept
    {
        Unlink(at);
        // Before the value goes, because letting go of it may lead back here.
        const Position next = at->next;
        at->~Item();
        slots.Give(at);
        return next;
    }

    // Give what was there; an empty value when the list is empty.
    T RemoveFront() noexcept { return TakeOut(front); }
    T RemoveEnd() noexcept { return TakeOut(end); }

    // Moves an item; its position stays good.
    void MoveToBefore(Position item, Position at) noexcept
    {
        if (item == at)
            return;
        Unlink(item);
        Link(item, at->previous, at);
    }
    void MoveToAfter(Position item, Position at) noexcept
    {
        if (item == at)
            return;
        Unlink(item);
        Link(item, at, at->next);
    }

    void RemoveAll() noexcept
    {
        EndAll(std::is_trivially_destructible<T>());
        front = end = nullptr;
        size = 0;
        slots.Clear();
    }

private:
    void EndAll(std::true_type) {} // Nothing to do for each: the memory goes at once.
    void EndAll(std::false_type)
    {
        while (front != nullptr)
            RemovePosition(front);
    }

    Position Make(T&& value) { return ::new (slots.Take()) Item(std::move(value)); }

    Position Link(Position item, Position before, Position after)
    {
        item->previous = before;
        item->next = after;
        (before != nullptr ? before->next : front) = item;
        (after != nullptr ? after->previous : end) = item;
        ++size;
        return item;
    }
    void Unlink(Position item)
    {
        (item->previous != nullptr ? item->previous->next : front) = item->next;
        (item->next != nullptr ? item->next->previous : end) = item->previous;
        --size;
    }
    T TakeOut(Position at)
    {
        if (at == nullptr)
            return T();
        T value = std::move(at->value);
        RemovePosition(at);
        return value;
    }

    Item *front = nullptr, *end = nullptr;
    std::uint32_t size = 0;
    Slots<Item> slots;
};
} // namespace core
} // namespace septim

#endif
