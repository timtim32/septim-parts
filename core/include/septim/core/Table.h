// From a key to a value. The order of a walk is part of what a table promises: saves depend on it.
#ifndef SEPTIM_CORE_TABLE_H
#define SEPTIM_CORE_TABLE_H

#include "septim/core/Slots.h"

#include <new>

namespace septim
{
namespace core
{
// What a key counts as for the order. A whole number counts as 32 bits without a sign; a shorter one is made longer
// first, with its sign.
template <typename K> std::uint32_t OrderOf(const K& key) { return static_cast<std::uint32_t>(key); }
// The order of pointers differs from run to run, so nobody can count on it.
template <typename T> std::uint32_t OrderOf(T* key)
{
    return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(key) >> 4);
}

// The rules of a table. A type of one's own can change any of them, and may hold data.
struct PlainRules
{
    template <typename K> std::uint32_t Order(const K& key) const { return OrderOf(key); }
    // Asked only for two keys whose orders have the same remainder.
    template <typename K> bool Equal(const K& a, const K& b) const { return a == b; }

    // A new item was made of these.
    template <typename K, typename V> void Added(K&, V&) const {}
    // The key is there already: the item gets this value.
    template <typename K, typename V> void Changed(K&, V& value, K&, V& newValue) const { std::swap(value, newValue); }
    // The item is out of the table and ends after this.
    template <typename K, typename V> void Goes(K&, V&) const {}
};

// A walk gives the items by the remainder of their order divided by `n`, small to large, and among the same remainder
// the newest key first. Items never move in memory.
template <typename K, typename V, typename Rules = PlainRules> class Table
{
public:
    class Item
    {
    public:
        V value;
        const K& Key() const { return key; } // Good until this item goes.

    private:
        friend class Table;
        Item(K&& k, V&& v, Item* after) : value(std::move(v)), key(std::move(k)), next(after) {}
        K key;
        Item* next;
    };

    // for (auto& item : table). Taking out the item that the walk has just given is safe, taking out another one is
    // not. What is added during a walk may or may not be seen.
    class Walk
    {
    public:
        Item& operator*() const { return *item; }
        Item* operator->() const { return item; }
        Walk& operator++()
        {
            item = coming;
            Look();
            return *this;
        }
        bool operator!=(const Walk& other) const { return item != other.item; }
        bool operator==(const Walk& other) const { return item == other.item; }

    private:
        friend class Table;
        Walk() = default;
        Walk(Item* const* from, Item* const* to) : row(from), end(to)
        {
            Look();
            item = coming;
            Look();
        }
        // The one after `item`.
        void Look()
        {
            coming = item != nullptr ? item->next : nullptr;
            while (coming == nullptr && row != end)
                coming = *row++;
        }
        Item *item = nullptr, *coming = nullptr;
        Item* const* row = nullptr;
        Item* const* end = nullptr;
    };

    // `number` decides the order and stays the same for good.
    explicit Table(std::uint32_t number = 37, Rules own = Rules()) noexcept
        : rules(std::move(own)), n(number > 0 ? number : 1)
    {
    }
    Table(const Table&) = delete;
    Table& operator=(const Table&) = delete;
    // The other one is empty after this, and keeps its number.
    Table(Table&& other) noexcept : Table(other.n, other.rules) { Swap(other); }
    Table& operator=(Table&& other) noexcept
    {
        Table mine(std::move(other));
        Swap(mine);
        return *this;
    }
    ~Table()
    {
        RemoveAll();
        if (rows != nullptr)
            std::allocator<Item*>().deallocate(rows, n);
    }
    void Swap(Table& other) noexcept
    {
        std::swap(rules, other.rules);
        std::swap(n, other.n);
        std::swap(count, other.count);
        std::swap(rows, other.rows);
        slots.Swap(other.slots);
    }

    std::uint32_t Count() const { return count; }
    std::uint32_t Number() const { return n; }
    Walk begin() const { return count > 0 ? Walk(rows, rows + n) : Walk(); }
    Walk end() const { return Walk(); }

    // Null when it is not there.
    Item* Find(const K& key) const { return count > 0 ? *PlaceOf(key) : nullptr; }

    // False when it is not there, and then `value` stays as it was.
    bool Get(const K& key, V& value) const
    {
        const Item* const item = Find(key);
        if (item != nullptr)
            value = item->value;
        return item != nullptr;
    }

    // A new item, or a new value for the key that is there, which stays in its place. True for a new one.
    bool Set(K key, V value) noexcept
    {
        if (rows == nullptr)
            MakeRows();
        Item** const row = &rows[rules.Order(key) % n];
        Item* const there = *InRow(row, key);
        if (there != nullptr)
        {
            rules.Changed(there->key, there->value, key, value);
            return false;
        }
        Item* const item = ::new (slots.Take()) Item(std::move(key), std::move(value), *row);
        *row = item;
        ++count;
        rules.Added(item->key, item->value);
        return true;
    }

    // False when it was not there.
    bool Remove(const K& key) noexcept
    {
        Item** const place = count > 0 ? PlaceOf(key) : nullptr;
        if (place == nullptr || *place == nullptr)
            return false;
        TakeOut(place);
        return true;
    }

    void RemoveAll() noexcept
    {
        for (std::uint32_t i = 0; i < n && count > 0; ++i)
            while (rows[i] != nullptr)
                TakeOut(&rows[i]);
        if (count == 0)
            slots.Clear();
    }

private:
    void MakeRows()
    {
        rows = std::allocator<Item*>().allocate(n);
        for (std::uint32_t i = 0; i < n; ++i)
            rows[i] = nullptr;
    }

    // Where the pointer to the item stands, or the null pointer at the end of its row.
    Item** PlaceOf(const K& key) const { return InRow(&rows[rules.Order(key) % n], key); }
    Item** InRow(Item** place, const K& key) const
    {
        while (*place != nullptr && !rules.Equal((*place)->key, key))
            place = &(*place)->next;
        return place;
    }

    // The table is right again before the item ends: letting go of it may lead back here.
    void TakeOut(Item** place)
    {
        Item* const item = *place;
        *place = item->next;
        --count;
        rules.Goes(item->key, item->value);
        item->~Item();
        slots.Give(item);
    }

    Rules rules;
    std::uint32_t n, count = 0;
    Item** rows = nullptr; // `n` of them, from the first item on.
    Slots<Item> slots;
};
} // namespace core
} // namespace septim

#endif
