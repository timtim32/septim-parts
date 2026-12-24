#include "Check.h"
#include "Counted.h"
#include "septim/core/Pool.h"
#include "septim/core/TextTable.h"

#include <algorithm>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace septim::core;
using counted::Pointer;
using counted::Thing;

namespace
{
std::string AsText(int key) { return std::to_string(key); }
std::string AsText(const char* key) { return key; }

// "key=value " for each, in the order of a walk.
template <typename AnyTable> std::string Text(const AnyTable& table)
{
    std::string s;
    std::uint32_t count = 0;
    for (const auto& item : table)
    {
        s += AsText(item.Key()) + "=" + std::to_string(item.value) + " ";
        ++count;
    }
    return count == table.Count() ? s : "the count is wrong";
}
} // namespace

TEST_CASE("table: the order of a walk")
{
    Table<int, int> t(5);
    CHECK(Text(t).empty() && t.Find(1) == nullptr && !t.Remove(1));
    for (const int key : {7, 1, 12, 5, 2, 6})
        CHECK(t.Set(key, key * 10));
    // By the remainder, and the newest first among the same.
    CHECK_EQ(Text(t), std::string("5=50 6=60 1=10 2=20 12=120 7=70 "));
    CHECK(!t.Set(7, 1)); // Stays in its place.
    CHECK_EQ(Text(t), std::string("5=50 6=60 1=10 2=20 12=120 7=1 "));
    CHECK(t.Remove(7) && !t.Remove(7) && t.Set(7, 2)); // Taken out first, it is the newest.
    CHECK_EQ(Text(t), std::string("5=50 6=60 1=10 7=2 2=20 12=120 "));
    int value = 777;
    CHECK(!t.Get(3, value) && value == 777);
    CHECK(t.Get(12, value) && value == 120);
    t.RemoveAll();
    CHECK(t.Count() == 0 && Text(t).empty() && t.Number() == 5);
    t.Set(3, 3);
    CHECK_EQ(Text(t), std::string("3=3 "));

    // -1 counts as 4294967295, whose remainder by 37 is 6; a short one is made longer first.
    Table<int, int> whole;
    Table<short, int> brief;
    for (const int key : {7, 6, -1, 5})
    {
        whole.Set(key, 0);
        brief.Set(static_cast<short>(key), 0);
    }
    CHECK_EQ(Text(whole), std::string("5=0 -1=0 6=0 7=0 "));
    CHECK_EQ(Text(brief), Text(whole));
}

TEST_CASE("table: taking out, adding and a second walk during a walk")
{
    Table<int, int> t(7);
    for (int i = 0; i < 100; ++i)
        t.Set(i, i);
    int seen = 0, inside = 0;
    for (auto& item : t)
    {
        ++seen;
        for (const auto& other : t)
            inside += other.value >= 0 ? 1 : 0;
        if (item.value % 2 == 0)
            t.Remove(item.Key()); // With the key that lies in the item itself.
    }
    CHECK_EQ(seen, 100);
    CHECK_EQ(t.Count(), 50U);
    CHECK(inside > 5000 && inside < 10000);

    // What was there is seen once, whatever is added.
    std::vector<int> times(100);
    int added = 1000;
    for (auto& item : t)
    {
        if (item.Key() < 100)
            ++times[static_cast<std::size_t>(item.Key())];
        if (added < 1200)
            t.Set(added++, 0);
        item.value = -1;
    }
    int wrong = 0;
    for (std::size_t i = 0; i < 100; ++i)
        wrong += times[i] != static_cast<int>(i % 2);
    CHECK_EQ(wrong, 0);

    Table<int, int> other = std::move(t);
    CHECK(t.Count() == 0 && other.Count() > 50 && t.Set(1, 1));
    t = std::move(other);
    CHECK(t.Count() > 50 && t.Number() == 7);
}

TEST_CASE("table of text: the number of a text, and capitals")
{
    CHECK_EQ(OrderOfText(""), 0U);
    CHECK_EQ(OrderOfText("ab"), 97U * 33 + 98);
    CHECK_EQ(OrderOfText("\xE9"), 4294967273U); // -23: a byte has a sign, on every processor.
    CHECK(EqualText("Torch", "tORCH") && EqualText("", "") && !EqualText("Torch", "Torc") && !EqualText("a", "b"));
    CHECK(!EqualText("\xC9", "\xE9") && !EqualText("[", "{") && !EqualText("@", "`"));

    // The odd way with capitals. "A" and "a" are 32 apart: the same remainder by 32, and another one by 37.
    TextTable<int> same(32), apart(37);
    for (TextTable<int>* t : {&same, &apart})
    {
        t->Set("A", 1);
        t->Set("a", 2);
    }
    CHECK_EQ(Text(same), std::string("A=2 ")); // The first text and the new value.
    CHECK_EQ(Text(apart), std::string("a=2 A=1 "));

    BorrowedTextTable<int> borrowed(32);
    borrowed.Set("A", 1);
    borrowed.Set("a", 2);
    CHECK_EQ(Text(borrowed), std::string("a=2 ")); // The new text.
    CHECK(same.Remove("a") && borrowed.Remove("A") && borrowed.Count() == 0);

    // The copy is the table's own.
    char name[] = "Bip01 Head";
    apart.Set(name, 5);
    name[0] = 'X';
    int value = 0;
    CHECK(apart.Get("Bip01 Head", value) && value == 5 && !apart.Get(name, value));
    apart.Set("", 6);
    CHECK(apart.Get("", value) && value == 6);
    const char* const key = apart.Find("Bip01 Head")->Key();
    for (int i = 0; i < 500; ++i)
        apart.Set(std::to_string(i).c_str(), i);
    CHECK(apart.Find("Bip01 Head")->Key() == key && std::string(key) == "Bip01 Head");
    apart.Set(key, 7);
    CHECK(apart.Remove(key) && apart.Count() == 503);
}

namespace
{
// A table with rules of its own: names of three letters that differ from others only by their first, and a count of
// what comes and goes.
struct Watched
{
    int added = 0, changed = 0, gone = 0;
};
struct OwnRules : PlainRules
{
    Watched* watched = nullptr;
    std::uint32_t Order(const std::string& key) const { return static_cast<std::uint32_t>(key[0]); }
    bool Equal(const std::string& a, const std::string& b) const { return a[0] == b[0]; }
    void Added(std::string&, int&) const { ++watched->added; }
    void Changed(std::string&, int& value, std::string&, int& newValue) const
    {
        ++watched->changed;
        value += newValue;
    }
    void Goes(std::string&, int&) const { ++watched->gone; }
};
} // namespace

TEST_CASE("table: rules of one's own")
{
    Watched watched;
    OwnRules rules;
    rules.watched = &watched;
    {
        Table<std::string, int, OwnRules> t(10, rules);
        t.Set("abc", 1);
        t.Set("bcd", 2);
        t.Set("axx", 5);
        CHECK(t.Count() == 2 && t.Find("a")->value == 6 && t.Find("a")->Key() == "abc");
        CHECK(watched.added == 2 && watched.changed == 1 && watched.gone == 0);
        t.Remove("b");
        CHECK_EQ(watched.gone, 1);
    }
    CHECK_EQ(watched.gone, 2);
}

TEST_CASE("table: what goes out is let go at once, and may use the table again")
{
    int alive = 0;
    Table<int, Pointer> t(3);
    std::vector<std::uint32_t> counts;
    const auto make = [&]
    {
        Thing* const thing = new Thing(alive);
        thing->atEnd = [&] { counts.push_back(t.Count()); };
        return Pointer(thing);
    };
    for (int i = 0; i < 6; ++i)
        t.Set(i, make());
    t.Set(2, make());
    CHECK_EQ(alive, 6);
    t.Remove(4);
    for (auto& item : t)
        if (item.Key() == 0)
            t.Remove(item.Key());
    CHECK_EQ(alive, 4);
    t.RemoveAll();
    CHECK_EQ(alive, 0);
    CHECK(counts == std::vector<std::uint32_t>({6, 5, 4, 3, 2, 1, 0}));
    {
        TextTable<Pointer> texts;
        texts.Set("a", Pointer(new Thing(alive)));
        Table<Pointer, int*> keys;
        CHECK_EQ(alive, 1);
    }
    CHECK_EQ(alive, 0);
}

TEST_CASE("table: many random actions, against a plain model")
{
    std::mt19937 random(5);
    int wrong = 0;
    for (const std::uint32_t n : {1U, 2U, 37U, 101U, 5039U})
    {
        Table<int, int> t(n);
        std::vector<std::pair<int, int>> model; // The newest first.
        for (int step = 0; step < 8000; ++step)
        {
            const int key = static_cast<int>(random() % 600) - 300, value = static_cast<int>(random() % 1000);
            const auto there =
                std::find_if(model.begin(), model.end(), [&](const std::pair<int, int>& m) { return m.first == key; });
            if (random() % 5 < 3)
            {
                wrong += t.Set(key, value) != (there == model.end());
                if (there != model.end())
                    there->second = value;
                else
                    model.insert(model.begin(), {key, value});
            }
            else
            {
                wrong += t.Remove(key) != (there != model.end());
                if (there != model.end())
                    model.erase(there);
            }
            if (step % 100 != 0)
                continue;
            std::vector<std::pair<int, int>> order = model;
            std::stable_sort(
                order.begin(), order.end(), [&](const std::pair<int, int>& a, const std::pair<int, int>& b)
                { return static_cast<std::uint32_t>(a.first) % n < static_cast<std::uint32_t>(b.first) % n; });
            std::size_t i = 0;
            for (const auto& item : t)
            {
                wrong += i >= order.size() || item.Key() != order[i].first || item.value != order[i].second;
                ++i;
            }
            wrong += i != order.size() || t.Count() != order.size();
        }
    }
    CHECK_EQ(wrong, 0);
}

TEST_CASE("pool: an object keeps what it held, and is never out twice")
{
    int alive = 0;
    struct Kept
    {
        Pointer held;
        int number = 0;
    };
    {
        Pool<Kept> pool(2);
        std::vector<Kept*> all;
        for (int i = 1; i <= 100; ++i)
        {
            Kept* const k = pool.Take();
            CHECK(k->number == 0 && std::find(all.begin(), all.end(), k) == all.end());
            k->number = i;
            k->held = Pointer(new Thing(alive));
            all.push_back(k);
        }
        CHECK_EQ(alive, 100);
        for (std::size_t i = 0; i < 100; i += 2)
        {
            pool.GiveBack(all[i]);
            pool.GiveBack(all[i]); // Twice does no harm.
        }
        pool.GiveBack(nullptr);
        CHECK_EQ(pool.Out(), 50U);
        CHECK_EQ(alive, 100);
        std::vector<Kept*> again;
        for (int i = 0; i < 50; ++i)
            again.push_back(pool.Take());
        std::sort(again.begin(), again.end());
        CHECK(std::adjacent_find(again.begin(), again.end()) == again.end());
        int wrong = 0;
        for (const Kept* const k : again)
            wrong += k->number % 2 != 1 || all[static_cast<std::size_t>(k->number - 1)] != k;
        CHECK_EQ(wrong, 0);
        CHECK(pool.Take()->number == 0 && pool.Out() == 101);
    }
    CHECK_EQ(alive, 0);
}

TEST_CASE("tables and pools: threads, each with its own")
{
    long long sums[4] = {};
    std::vector<std::thread> threads;
    for (long long& sum : sums)
        threads.emplace_back(
            [&sum]
            {
                Pool<int> pool;
                for (int round = 0; round < 100; ++round)
                {
                    TextTable<int*> t;
                    for (int i = 1; i <= 100; ++i)
                    {
                        int* const number = pool.Take();
                        *number = i;
                        t.Set(std::to_string(i).c_str(), number);
                    }
                    for (auto& item : t)
                    {
                        sum += *item.value;
                        pool.GiveBack(item.value);
                        t.Remove(item.Key());
                    }
                }
            });
    for (std::thread& t : threads)
        t.join();
    for (const long long sum : sums)
        CHECK_EQ(sum, 100LL * 5050);
}
