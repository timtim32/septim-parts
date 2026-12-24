// lists_time: how long adding, finding, walking and taking out take, with 10, 1,000 and 100,000 items.
#include "septim/core/Array.h"
#include "septim/core/List.h"
#include "septim/core/Set.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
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

volatile std::uintptr_t keep; // So that no work is left out.

void Print(const char* what, std::uint32_t count, double add, double find, double walk, double out)
{
    std::printf("%-6s %7u items: add %6.2f, find %9.2f, walk %5.2f, take out %6.2f ns\n", what, count, add, find, walk,
                out);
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
                                             keep = sum;
                                         });
        const double arrayWalk = Fastest(all, nothing,
                                         [&]
                                         {
                                             std::uintptr_t sum = 0;
                                             for (const Array<int*>& a : arrays)
                                                 for (std::uint32_t i = 0; i < a.Size(); ++i)
                                                     if (a[i] != nullptr)
                                                         sum ^= reinterpret_cast<std::uintptr_t>(a[i]) + i;
                                             keep = sum;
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
                                           keep = sum;
                                       });
        const double setWalk = Fastest(all, nothing,
                                       [&]
                                       {
                                           std::uintptr_t sum = 0;
                                           for (const Set<int*>& s : sets)
                                               for (std::uint32_t i = 0; i < s.Size(); ++i)
                                                   sum ^= reinterpret_cast<std::uintptr_t>(s[i]) + i;
                                           keep = sum;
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
                                            keep = sum;
                                        });
        const double listWalk = Fastest(all, nothing,
                                        [&]
                                        {
                                            std::uintptr_t sum = 0;
                                            for (const List<int*>& l : rows)
                                                for (auto p = l.Front(); p != nullptr; p = p->Next())
                                                    sum += reinterpret_cast<std::uintptr_t>(p->value);
                                            keep = sum;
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
                keep = reinterpret_cast<std::uintptr_t>(row.RemoveFront());
            }
        });
    std::printf("list, add_end and remove_front in turn: %.2f ns\n", turn);
    return 0;
}
