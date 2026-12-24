// lists_time: how long adding, finding, walking and taking out take, with 10, 1,000 and 100,000 items.
#include "septim/core/Array.h"
#include "septim/core/List.h"
#include "septim/core/Pool.h"
#include "septim/core/Set.h"
#include "septim/core/TextTable.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

using namespace septim::core;

namespace
{
double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// Nanoseconds for one of `each`: the fastest of many rounds. `prepare` is not timed.
template <typename Prepare, typename Work> double Fastest(std::uint32_t each, Prepare prepare, Work work)
{
    double best = 1e9;
    const double until = Now() + 0.15;
    for (int round = 0; round < 3 || Now() < until; ++round)
    {
        prepare();
        const double begin = Now();
        work();
        best = std::min(best, Now() - begin);
    }
    return best * 1e9 / each;
}

volatile std::uintptr_t used; // So that no work is left out.

void Print(const char* what, std::uint32_t count, double add, double find, double walk, double out)
{
    std::printf("%-6s %7u items: add %6.2f, find %9.2f, walk %5.2f, take out %6.2f ns\n", what, count, add, find, walk,
                out);
}

// `keys` are all different.
template <typename AnyTable, typename Key>
void TimeTable(const char* what, std::uint32_t number, const std::vector<Key>& keys)
{
    const std::uint32_t count = static_cast<std::uint32_t>(keys.size());
    const std::uint32_t tables = std::max(1U, 10000 / count), all = tables * count;
    // Not in the order in which they were added.
    std::vector<Key> mixed;
    for (std::uint32_t i = 0; i < count; ++i)
        mixed.push_back(keys[static_cast<std::uint32_t>(std::uint64_t{i} * 7919 % count)]);

    std::vector<AnyTable> t;
    const auto none = [&]
    {
        t.clear();
        for (std::uint32_t i = 0; i < tables; ++i)
            t.emplace_back(number);
    };
    const auto fill = [&]
    {
        for (AnyTable& one : t)
            for (std::uint32_t i = 0; i < count; ++i)
                one.Set(keys[i], i);
    };
    const auto anew = [&]
    {
        none();
        fill();
    };
    const auto nothing = [] {};
    const double add = Fastest(all, none, fill);
    const double find = Fastest(all, nothing,
                                [&]
                                {
                                    std::uint32_t sum = 0;
                                    for (const AnyTable& one : t)
                                        for (std::uint32_t i = 0; i < count; ++i)
                                            one.Get(mixed[i], sum);
                                    used = sum;
                                });
    const double walk = Fastest(all, nothing,
                                [&]
                                {
                                    std::uint32_t sum = 0;
                                    for (const AnyTable& one : t)
                                        for (const auto& item : one)
                                            sum += item.value;
                                    used = sum;
                                });
    const double turn = Fastest(all, nothing,
                                [&]
                                {
                                    for (AnyTable& one : t)
                                        for (std::uint32_t i = 0; i < count; ++i)
                                        {
                                            one.Remove(mixed[i]);
                                            one.Set(mixed[i], i);
                                        }
                                });
    const double out = Fastest(all, anew,
                               [&]
                               {
                                   for (AnyTable& one : t)
                                       for (std::uint32_t i = 0; i < count; ++i)
                                           one.Remove(mixed[i]);
                               });
    std::printf("%-6s %4u, %6u items: add %7.2f, find %7.2f, walk %5.2f, take out %7.2f, take out and add %7.2f ns\n",
                what, number, count, add, find, walk, out, turn);
}
} // namespace

int main()
{
    // Pointers, as nearly everywhere in the game. They are never followed.
    const auto pointer = [](std::uint32_t i) { return reinterpret_cast<int*>(std::uintptr_t{i + 1} * 64); };
    std::printf("add and take out: for one item, a new list each time. find: one search, over all places in turn.\n");
    for (const std::uint32_t count : {10U, 1000U, 100000U})
    {
        // Small lists many times over, so that the clock can see them.
        const std::uint32_t lists = std::max(1U, 10000 / count), all = lists * count;
        const std::uint32_t finds = count > 1000 ? 20 : 200;
        const auto sought = [&](std::uint32_t i)
        { return pointer(static_cast<std::uint32_t>(std::uint64_t{i} * count / finds)); };

        std::vector<Array<int*>> arrays;
        const auto noArrays = [&]
        {
            arrays.clear();
            arrays.resize(lists);
        };
        const auto fillArrays = [&]
        {
            for (Array<int*>& a : arrays)
                for (std::uint32_t i = 0; i < count; ++i)
                    a.Add(pointer(i));
        };
        const auto newArrays = [&]
        {
            noArrays();
            fillArrays();
        };
        const double arrayAdd = Fastest(all, noArrays, fillArrays);
        const auto nothing = [] {};
        const double arrayFind = Fastest(finds, nothing,
                                         [&]
                                         {
                                             std::uintptr_t sum = 0;
                                             for (std::uint32_t i = 0; i < finds; ++i)
                                                 sum += arrays[0].Find(sought(i));
                                             used = sum;
                                         });
        const double arrayWalk = Fastest(all, nothing,
                                         [&]
                                         {
                                             std::uintptr_t sum = 0;
                                             for (const Array<int*>& a : arrays)
                                                 for (std::uint32_t i = 0; i < a.Size(); ++i)
                                                     if (a[i] != nullptr)
                                                         sum ^= reinterpret_cast<std::uintptr_t>(a[i]) + i;
                                             used = sum;
                                         });
        const double arrayOut = Fastest(all, newArrays,
                                        [&]
                                        {
                                            for (Array<int*>& a : arrays)
                                                for (std::uint32_t i = 0; i < count; ++i)
                                                    a.RemoveAt(i);
                                        });
        Print("array", count, arrayAdd, arrayFind, arrayWalk, arrayOut);

        std::vector<Set<int*>> sets;
        const auto noSets = [&]
        {
            sets.clear();
            sets.resize(lists);
        };
        const auto fillSets = [&]
        {
            for (Set<int*>& s : sets)
                for (std::uint32_t i = 0; i < count; ++i)
                    s.Add(pointer(i));
        };
        const auto newSets = [&]
        {
            noSets();
            fillSets();
        };
        const double setAdd = Fastest(all, noSets, fillSets);
        const double setFind = Fastest(finds, nothing,
                                       [&]
                                       {
                                           std::uintptr_t sum = 0;
                                           for (std::uint32_t i = 0; i < finds; ++i)
                                               sum += sets[0].Find(sought(i));
                                           used = sum;
                                       });
        const double setWalk = Fastest(all, nothing,
                                       [&]
                                       {
                                           std::uintptr_t sum = 0;
                                           for (const Set<int*>& s : sets)
                                               for (std::uint32_t i = 0; i < s.Size(); ++i)
                                                   sum ^= reinterpret_cast<std::uintptr_t>(s[i]) + i;
                                           used = sum;
                                       });
        const double setOut = Fastest(all, newSets,
                                      [&]
                                      {
                                          for (Set<int*>& s : sets)
                                              while (s.Size() > 0)
                                                  s.RemoveAt(s.Size() / 2);
                                      });
        Print("set", count, setAdd, setFind, setWalk, setOut);

        std::vector<List<int*>> rows;
        const auto noRows = [&]
        {
            rows.clear();
            rows.resize(lists);
        };
        const auto fillRows = [&]
        {
            for (List<int*>& l : rows)
                for (std::uint32_t i = 0; i < count; ++i)
                    l.AddEnd(pointer(i));
        };
        const auto newRows = [&]
        {
            noRows();
            fillRows();
        };
        const double listAdd = Fastest(all, noRows, fillRows);
        const double listFind = Fastest(finds, nothing,
                                        [&]
                                        {
                                            std::uintptr_t sum = 0;
                                            for (std::uint32_t i = 0; i < finds; ++i)
                                                sum += reinterpret_cast<std::uintptr_t>(rows[0].Find(sought(i)));
                                            used = sum;
                                        });
        const double listWalk = Fastest(all, nothing,
                                        [&]
                                        {
                                            std::uintptr_t sum = 0;
                                            for (const List<int*>& l : rows)
                                                for (auto p = l.Front(); p != nullptr; p = p->Next())
                                                    sum += reinterpret_cast<std::uintptr_t>(p->value);
                                            used = sum;
                                        });
        const double listOut = Fastest(all, newRows,
                                       [&]
                                       {
                                           for (List<int*>& l : rows)
                                               while (l.Size() > 0)
                                                   l.RemoveFront();
                                       });
        Print("list", count, listAdd, listFind, listWalk, listOut);
    }

    // As the describing side timed it: a list that is never empty for long.
    List<int*> row;
    const double turn = Fastest(
        10000, [] {},
        [&]
        {
            for (std::uint32_t i = 0; i < 10000; ++i)
            {
                row.AddEnd(pointer(i));
                used = reinterpret_cast<std::uintptr_t>(row.RemoveFront());
            }
        });
    std::printf("list, add_end and remove_front in turn: %.2f ns\n", turn);

    // The numbers of the tables in the game.
    const std::uint32_t kinds[][2] = {{37, 10}, {37, 20}, {37, 1000}, {5039, 1000}, {5039, 10000}, {5039, 100000}};
    for (const auto& kind : kinds)
    {
        std::vector<std::uint32_t> keys;
        for (std::uint32_t i = 0; i < kind[1]; ++i)
            keys.push_back(i * 0x9E3779B1U); // Spread over all numbers, and never twice the same.
        TimeTable<Table<std::uint32_t, std::uint32_t>>("table", kind[0], keys);
    }
    for (const auto& kind : kinds)
    {
        std::vector<std::string> texts;
        for (std::uint32_t i = 0; i < kind[1]; ++i)
            texts.push_back("Bip01 Object " + std::to_string(i));
        std::vector<const char*> keys;
        for (const std::string& text : texts)
            keys.push_back(text.c_str());
        TimeTable<TextTable<std::uint32_t>>("text", kind[0], keys);
    }

    Pool<int> pool;
    std::vector<int*> objects(1000);
    const double pooled = Fastest(
        1000, [] {},
        [&]
        {
            for (int*& object : objects)
                object = pool.Take();
            for (int* const object : objects)
                pool.GiveBack(object);
        });
    std::printf("pool, take and give back: %.2f ns\n", pooled);
    return 0;
}
