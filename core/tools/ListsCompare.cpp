// lists_compare FOLDER: does all steps of the cases of the describing side with the lists here. FOLDER holds array.csv,
// large_array.csv, set.csv, set_with_memory_choice.csv, list.csv, table.csv, table_of_text.csv,
// table_of_borrowed_text.csv and pool.csv.
#include "septim/core/Array.h"
#include "septim/core/List.h"
#include "septim/core/Pool.h"
#include "septim/core/Set.h"
#include "septim/core/TextTable.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace septim::core;

namespace
{
// An action: its name and its numbers. `known` is false for one that is not known here.
struct Step
{
    std::string name;
    std::vector<int> n;
    std::string text;   // The text between quotes, when there is one: then it is not among the numbers.
    std::string file;   // The answer in the file; only for the pool, which may give another object.
    std::string answer; // What it gives back, as text.
    bool known = true;

    std::uint32_t Place(std::size_t i) const { return static_cast<std::uint32_t>(n[i]); }
};

std::string Number(std::uint32_t place) { return place == NOWHERE ? "-1" : std::to_string(place); }

struct ArrayRunner
{
    Array<int> a;

    void Make(const Step& s) { a = s.n.empty() ? Array<int>() : Array<int>(s.Place(0), s.Place(1)); }
    void Do(Step& s)
    {
        if (s.name == "add")
            s.answer = Number(a.Add(s.n[0]));
        else if (s.name == "set_at")
            a.SetAt(s.Place(0), s.n[1]);
        else if (s.name == "set_at_grow")
            s.answer = Number(a.SetAtGrow(s.Place(0), s.n[1]));
        else if (s.name == "add_first_empty")
            s.answer = Number(a.AddFirstEmpty(s.n[0]));
        else if (s.name == "remove")
            s.answer = Number(a.Remove(s.n[0]));
        else if (s.name == "remove_at")
            s.answer = std::to_string(a.RemoveAt(s.Place(0)));
        else if (s.name == "remove_at_and_fill")
            s.answer = std::to_string(a.RemoveAtAndFill(s.Place(0)));
        else if (s.name == "remove_end")
            s.answer = std::to_string(a.RemoveEnd());
        else if (s.name == "remove_all")
            a.RemoveAll();
        else if (s.name == "set_size")
            a.SetRoom(s.Place(0));
        else if (s.name == "set_grow_by")
            a.SetStep(s.Place(0));
        else if (s.name == "drop_empty_end")
            a.DropEmptyEnd();
        else if (s.name == "compact")
            a.Compact();
        else
            s.known = false;
    }
    std::string Holds() const
    {
        std::string t =
            std::to_string(a.Size()) + " " + std::to_string(a.Filled()) + " " + std::to_string(a.Room()) + ":";
        for (const int v : a)
            t += v == 0 ? " ." : " " + std::to_string(v);
        return t;
    }
};

struct SetRunner
{
    Set<int> set;

    void Make(const Step& s) { set = Set<int>(s.n.empty() ? 0 : s.Place(0)); }
    void Do(Step& s)
    {
        if (s.name == "add")
            set.Add(s.n[0]);
        else if (s.name == "add_unique")
            set.AddUnique(s.n[0]);
        else if (s.name == "remove_at")
            set.RemoveAt(s.Place(0));
        else if (s.name == "remove_at_in_order")
            set.RemoveAtInOrder(s.Place(0));
        else if (s.name == "replace_at")
            set.ReplaceAt(s.Place(0), s.n[1]);
        else if (s.name == "find")
            s.answer = Number(set.Find(s.n[0]));
        else if (s.name == "remove_all")
            set.RemoveAll();
        else
            s.known = s.name == "trim"; // Gives memory back; nobody uses it, so it is not here.
    }
    std::string Holds() const
    {
        std::string t = std::to_string(set.Size()) + ":";
        for (const int v : set)
            t += " " + std::to_string(v);
        return t;
    }
};

struct ListRunner
{
    List<int> list;

    List<int>::Position At(int place) const
    {
        auto p = place < 0 ? nullptr : list.Front();
        while (p != nullptr && place-- > 0)
            p = p->Next();
        return p;
    }
    std::string PlaceOf(List<int>::Position p) const
    {
        int place = 0;
        for (auto i = list.Front(); i != nullptr; i = i->Next(), ++place)
            if (i == p)
                return std::to_string(place);
        return "-1";
    }

    void Make(const Step&) { list = List<int>(); }
    void Do(Step& s)
    {
        if (s.name == "add_front")
            list.AddFront(s.n[0]);
        else if (s.name == "add_end")
            list.AddEnd(s.n[0]);
        else if (s.name == "insert_before")
            s.answer = PlaceOf(list.InsertBefore(At(s.n[0]), s.n[1]));
        else if (s.name == "insert_after")
            s.answer = PlaceOf(list.InsertAfter(At(s.n[0]), s.n[1]));
        else if (s.name == "find")
            s.answer = PlaceOf(list.Find(s.n[0]));
        else if (s.name == "find_from")
            s.answer = PlaceOf(list.FindFrom(At(s.n[0]), s.n[1]));
        else if (s.name == "remove")
        {
            list.Remove(s.n[0]);
            s.answer = std::to_string(s.n[0]); // Also when it was not there: that is for whoever connects this.
        }
        else if (s.name == "remove_position")
            s.answer = PlaceOf(list.RemovePosition(At(s.n[0])));
        else if (s.name == "remove_front")
            s.answer = std::to_string(list.RemoveFront());
        else if (s.name == "remove_end")
            s.answer = std::to_string(list.RemoveEnd());
        else if (s.name == "move_to_before")
            list.MoveToBefore(At(s.n[0]), At(s.n[1]));
        else if (s.name == "move_to_after")
            list.MoveToAfter(At(s.n[0]), At(s.n[1]));
        else if (s.name == "remove_all")
            list.RemoveAll();
        else
            s.known = false;
    }
    std::string Holds() const
    {
        std::string t = std::to_string(list.Size()) + ":";
        for (auto p = list.Front(); p != nullptr; p = p->Next())
            t += " " + std::to_string(p->value);
        return t;
    }
};

// A key as it stands in the files: a byte above 127 as \xE9.
std::string FromFile(const std::string& text)
{
    std::string t;
    for (std::size_t i = 0; i < text.size(); ++i)
        if (text.compare(i, 2, "\\x") == 0 && i + 3 < text.size())
        {
            t += static_cast<char>(std::strtol(text.substr(i + 2, 2).c_str(), nullptr, 16));
            i += 3;
        }
        else
            t += text[i];
    return t;
}
std::string ToFile(const char* key)
{
    std::string t = "'";
    for (; *key != 0; ++key)
    {
        char hex[8];
        std::snprintf(hex, sizeof hex, "\\x%02X", static_cast<unsigned>(static_cast<unsigned char>(*key)));
        t += static_cast<signed char>(*key) < 0 ? std::string(hex) : std::string(1, *key);
    }
    return t + "'";
}
std::string ToFile(std::uint32_t key) { return std::to_string(key); }

template <typename AnyTable, typename Key> struct TableRunner
{
    AnyTable table;
    std::set<std::string> texts; // For the table that keeps the texts of the caller.

    std::uint32_t KeyOf(const Step& s, std::uint32_t) { return s.Place(0); }
    const char* KeyOf(const Step& s, const char*) { return texts.insert(FromFile(s.text)).first->c_str(); }

    void Make(const Step& s) { table = AnyTable(s.n.empty() ? 37 : s.Place(0)); }
    void Do(Step& s)
    {
        if (s.name == "walk_and_remove_even")
        {
            int seen = 0;
            for (auto& item : table)
            {
                ++seen;
                if (item.value % 2 == 0)
                    table.Remove(item.Key());
            }
            s.answer = std::to_string(seen);
        }
        else if (s.name == "remove_all")
            table.RemoveAll();
        else if (s.name == "set")
            table.Set(KeyOf(s, Key()), s.n.back());
        else if (s.name == "get")
        {
            int value = 777;
            table.Get(KeyOf(s, Key()), value);
            s.answer = std::to_string(value);
        }
        else if (s.name == "remove")
            s.answer = table.Remove(KeyOf(s, Key())) ? "1" : "0";
        else
            s.known = false;
    }
    std::string Holds() const
    {
        std::string t = std::to_string(table.Count()) + ":";
        for (const auto& item : table)
            t += " " + ToFile(item.Key()) + "=" + std::to_string(item.value);
        return t;
    }
};

// Which object comes is free, so this holds the rules: never one that is out, and it keeps what it held.
struct PoolRunner
{
    std::unique_ptr<Pool<int>> pool;
    std::map<int, int*> out;       // By the number in the file.
    std::map<const int*, int> all; // What each object holds.

    void Make(const Step& s)
    {
        out.clear();
        all.clear();
        pool.reset(new Pool<int>(s.Place(0)));
    }
    void Do(Step& s)
    {
        if (s.name == "take")
        {
            int* const object = pool->Take();
            const auto known = all.find(object);
            bool good = known == all.end() || *object == known->second;
            for (const auto& o : out)
                good = good && o.second != object;
            if (known == all.end())
                *object = all[object] = static_cast<int>(all.size()) + 1000;
            out[std::atoi(s.file.c_str())] = object;
            s.answer = good ? s.file : "one that is out, or that lost what it held";
        }
        else if (s.name == "give_back" || s.name == "give_back_twice")
        {
            int* const object = out[s.n[0]];
            pool->GiveBack(object);
            if (s.name == "give_back_twice")
                pool->GiveBack(object);
            out.erase(s.n[0]);
        }
        else
            s.known = false;
    }
    std::string Holds() const { return std::to_string(pool->Out()); }
};

struct Total
{
    int steps = 0, wrong = 0;
};

template <typename Runner> void Compare(const std::string& folder, const std::string& name, Total& total)
{
    std::ifstream file(folder + "/" + name + ".csv");
    std::string line;
    std::getline(file, line);
    Runner runner;
    int steps = 0, cases = 0, wrong = 0;
    while (std::getline(file, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        // case,action,answer,holds: none of the first three has a comma of its own.
        std::string part[4];
        std::size_t from = 0;
        for (int i = 0; i < 4; ++i)
        {
            const std::size_t to = i < 3 ? line.find(',', from) : line.size();
            part[i] = line.substr(from, to - from);
            from = to + 1;
        }
        Step step;
        step.file = part[2];
        const std::size_t quote = part[1].find('\''), last = part[1].rfind('\'');
        std::string numbers = part[1];
        if (quote != std::string::npos)
        {
            step.text = part[1].substr(quote + 1, last - quote - 1);
            numbers.erase(quote, last + 1 - quote);
        }
        // "get 5", and what is left of "set 'Torch'=5" is "set =5".
        std::size_t space = numbers.find(' ');
        step.name = numbers.substr(0, space);
        while (space != std::string::npos && space + 1 < numbers.size())
        {
            const std::size_t next = numbers.find_first_of(" =", space + 1);
            if (next != space + 1)
                step.n.push_back(static_cast<int>(std::strtoll(numbers.c_str() + space + 1, nullptr, 10)));
            space = next;
        }
        if (step.name == "make")
        {
            runner.Make(step);
            ++cases;
        }
        else
            runner.Do(step);
        ++steps;
        const std::string holds = runner.Holds();
        if (step.known && step.answer == part[2] && holds == part[3])
            continue;
        if (++wrong <= 5)
            std::printf("  %s\n    gives %s | %s%s\n", line.c_str(), step.answer.c_str(), holds.c_str(),
                        step.known ? "" : " (not known here)");
    }
    std::printf("%-24s %3d cases, %4d steps, %d wrong\n", name.c_str(), cases, steps, wrong);
    total.steps += steps;
    total.wrong += wrong + (steps == 0 ? 1 : 0);
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        std::fprintf(stderr, "lists_compare FOLDER\n");
        return 2;
    }
    const std::string folder = argv[1];
    Total total;
    Compare<ArrayRunner>(folder, "array", total);
    Compare<ArrayRunner>(folder, "large_array", total);
    Compare<SetRunner>(folder, "set", total);
    Compare<SetRunner>(folder, "set_with_memory_choice", total);
    Compare<ListRunner>(folder, "list", total);
    Compare<TableRunner<Table<std::uint32_t, int>, std::uint32_t>>(folder, "table", total);
    Compare<TableRunner<TextTable<int>, const char*>>(folder, "table_of_text", total);
    Compare<TableRunner<BorrowedTextTable<int>, const char*>>(folder, "table_of_borrowed_text", total);
    Compare<PoolRunner>(folder, "pool", total);
    std::printf("%d steps, %d wrong\n", total.steps, total.wrong);
    return total.wrong == 0 ? 0 : 1;
}
