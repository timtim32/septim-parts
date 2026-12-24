#include "Check.h"
#include "Counted.h"
#include "septim/core/Array.h"
#include "septim/core/List.h"
#include "septim/core/Set.h"

#include <iterator>
#include <list>
#include <random>
#include <string>
#include <thread>
#include <vector>

using namespace septim::core;
using counted::Pointer;
using counted::Thing;

namespace
{
// "size filled room: values", with a point for an empty place.
std::string Text(const Array<int>& a)
{
    std::string s = std::to_string(a.Size()) + " " + std::to_string(a.Filled()) + " " + std::to_string(a.Room()) + ":";
    for (const int v : a)
        s += v == 0 ? " ." : " " + std::to_string(v);
    return s;
}
std::string Text(const Set<int>& set)
{
    std::string s;
    for (const int v : set)
        s += std::to_string(v) + " ";
    return s;
}
// Forward, and it must be the same backward.
std::string Text(const List<int>& list)
{
    std::string s, back;
    std::uint32_t count = 0;
    for (auto p = list.Front(); p != nullptr; p = p->Next(), ++count)
        s += std::to_string(p->value) + " ";
    for (auto p = list.End(); p != nullptr; p = p->Previous())
        back = std::to_string(p->value) + " " + back;
    return s == back && count == list.Size() ? s : "not the same backward";
}
} // namespace

TEST_CASE("array: holes, the room and the step")
{
    Array<int> a(2, 3);
    CHECK(a.Add(7) == 0U);
    CHECK(a.Add(0) == 1U); // An empty one takes a place too.
    CHECK_EQ(Text(a), std::string("2 1 2: 7 ."));
    CHECK(a.Add(8) == 2U);
    CHECK_EQ(a.Room(), 5U); // That place, and the step.
    a.SetAt(4, 9);
    CHECK_EQ(Text(a), std::string("5 3 5: 7 . 8 . 9"));
    CHECK(a.AddFirstEmpty(0) == NOWHERE);
    CHECK(a.AddFirstEmpty(5) == 1U);
    CHECK(a.RemoveAt(4) == 9);
    CHECK_EQ(Text(a), std::string("4 3 5: 7 5 8 .")); // One lower, and not more.
    CHECK(a.RemoveAt(4) == 0);
    CHECK(a.Remove(7) == 0U);
    CHECK(a.Remove(7) == NOWHERE);
    CHECK(a.Remove(0) == NOWHERE);
    a.DropEmptyEnd();
    CHECK_EQ(Text(a), std::string("3 2 5: . 5 8"));
    CHECK(a.RemoveAtAndFill(1) == 5);
    CHECK_EQ(Text(a), std::string("2 1 5: . 8"));
    a.Compact();
    CHECK_EQ(Text(a), std::string("1 1 1: 8"));
    a.SetRoom(6);
    a.Compact(); // No holes: also the room stays.
    CHECK_EQ(Text(a), std::string("1 1 6: 8"));
    a.RemoveAll();
    CHECK_EQ(Text(a), std::string("0 0 6:"));
    CHECK(a.RemoveEnd() == 0);
}

TEST_CASE("array: what goes wrong now is right here")
{
    // A step of 0 in a full array.
    Array<int> a(0, 0);
    for (int i = 1; i <= 100; ++i)
        a.Add(i);
    CHECK_EQ(a.Size(), 100U);
    CHECK_EQ(a.Room(), 100U);
    // Places that were never set are empty, also after the room was used before.
    a.SetRoom(3);
    a.SetRoom(50);
    a.SetAt(40, 1);
    int sum = 0;
    for (std::uint32_t i = 3; i < 50; ++i)
        sum += a[i];
    CHECK_EQ(sum, 1);
    CHECK_EQ(a.Filled(), 4U);

    // A value out of the array itself, when it must grow.
    Array<std::string> texts;
    texts.Add("a long text that does not fit in the text itself");
    Set<std::string> set;
    set.Add(texts[0]);
    List<std::string> list;
    list.AddEnd(texts[0]);
    for (int i = 0; i < 40; ++i)
    {
        texts.Add(texts[0]);
        texts.SetAtGrow(texts.Size() + 2, texts[0]);
        set.Add(set[0]);
        list.AddFront(list.End()->value);
    }
    CHECK_EQ(texts.Filled(), 81U);
    CHECK(texts[texts.Size() - 1] == texts[0] && set[40] == texts[0] && list.Front()->value == texts[0]);
    CHECK(texts.Remove(texts[0]) == 0U);
    CHECK(list.Remove(list.Front()->value));

    // Far more places than the old one could have.
    Array<int> large;
    for (int i = 0; i < 200000; ++i)
        large.Add(i + 1);
    CHECK_EQ(large[199999], 200000);
    CHECK_EQ(large.Room(), 200000U);
}

TEST_CASE("array and set: copies are whole, and the old one stays")
{
    Array<int> a(9, 4);
    a.Add(1);
    a.SetAt(3, 2);
    Array<int> b = a, c;
    c = b;
    b.RemoveAll();
    CHECK_EQ(Text(a), std::string("4 2 9: 1 . . 2"));
    CHECK_EQ(Text(c), Text(a));
    CHECK_EQ(c.Step(), 4U);
    const Array<int> d = std::move(c);
    CHECK_EQ(Text(d), Text(a));

    Set<int> s;
    for (int i = 0; i < 9; ++i)
        s.Add(i);
    Set<int> t = s;
    t.RemoveAt(0);
    const Set<int>& same = s;
    s = same;
    CHECK_EQ(Text(s), std::string("0 1 2 3 4 5 6 7 8 "));
    CHECK_EQ(Text(t), std::string("8 1 2 3 4 5 6 7 "));
}

TEST_CASE("set: the last one moves into the place, or the rest moves up")
{
    Set<int> s(2);
    for (const int v : {5, 6, 7, 6, 8})
        s.Add(v);
    CHECK(!s.AddUnique(7) && s.AddUnique(9));
    CHECK_EQ(s.Find(6), 1U);
    CHECK_EQ(s.Find(1), NOWHERE);
    CHECK(s.RemoveAt(1) == 6);
    CHECK_EQ(Text(s), std::string("5 9 7 6 8 "));
    CHECK(s.RemoveAtInOrder(0) == 5);
    CHECK_EQ(Text(s), std::string("9 7 6 8 "));
    CHECK(s.RemoveAt(3) == 8);
    s.ReplaceAt(1, 1);
    s.ReplaceAt(3, 1);
    CHECK_EQ(Text(s), std::string("9 1 6 "));
    s.RemoveAll();
    CHECK_EQ(s.Size(), 0U);
}

TEST_CASE("list: positions stay good")
{
    List<int> l;
    const auto two = l.AddEnd(2), four = l.AddEnd(4), one = l.AddFront(1);
    const auto three = l.InsertAfter(two, 3);
    const int* const value = &three->value;
    l.InsertBefore(one, 0);
    CHECK_EQ(Text(l), std::string("0 1 2 3 4 "));
    CHECK(l.Find(3) == three && l.FindFrom(three, 3) == three && l.FindFrom(four, 3) == nullptr);
    l.MoveToBefore(four, one);
    CHECK_EQ(Text(l), std::string("0 4 1 2 3 "));
    l.MoveToAfter(four, three);
    l.MoveToAfter(one, one);
    l.MoveToBefore(two, three); // It stands there already.
    CHECK_EQ(Text(l), std::string("0 1 2 3 4 "));
    CHECK(l.RemovePosition(two) == three);
    CHECK(l.RemovePosition(four) == nullptr);
    for (int i = 10; i < 1000; ++i)
        l.AddFront(i);
    CHECK(&three->value == value && *value == 3 && three->Next() == nullptr && three->Previous() == one);
    CHECK(l.Remove(500) && !l.Remove(500));
    CHECK(l.RemoveEnd() == 3);
    CHECK(l.RemoveFront() == 999);
    CHECK_EQ(l.Size(), 990U);
    l.RemoveAll();
    CHECK(l.RemoveFront() == 0 && l.RemoveEnd() == 0 && l.Front() == nullptr);
    l.InsertBefore(nullptr, 1);
    l.InsertBefore(nullptr, 2);
    l.InsertAfter(nullptr, 0);
    CHECK_EQ(Text(l), std::string("0 1 2 "));
    // Taking out while walking.
    for (int i = 3; i < 100; ++i)
        l.AddEnd(i);
    for (auto p = l.Front(); p != nullptr;)
        p = p->value % 10 == 0 ? p->Next() : l.RemovePosition(p);
    CHECK_EQ(Text(l), std::string("0 10 20 30 40 50 60 70 80 90 "));
    List<int> other = std::move(l);
    CHECK(other.Size() == 10 && l.Size() == 0);
    l.AddEnd(1);
    l = std::move(other);
    CHECK_EQ(l.Size(), 10U);
}

TEST_CASE("lists: what goes out is let go at once")
{
    int alive = 0;
    const auto make = [&] { return Pointer(new Thing(alive)); };
    {
        Array<Pointer> a;
        for (int i = 0; i < 10; ++i)
            a.Add(make());
        CHECK_EQ(alive, 10);
        a.RemoveAt(3);
        a.RemoveAtAndFill(0);
        a.RemoveEnd();
        CHECK_EQ(alive, 7);
        a.SetAt(1, Pointer());
        a.SetAt(2, make());
        a.Remove(a[4]);
        CHECK_EQ(alive, 5);
        a.Compact();
        CHECK_EQ(a.Size(), 5U);
        a.SetRoom(3);
        CHECK_EQ(alive, 3);
        const Array<Pointer> copy = a;
        a.RemoveAll();
        CHECK_EQ(alive, 3);
    }
    CHECK_EQ(alive, 0);
    {
        Set<Pointer> s;
        for (int i = 0; i < 10; ++i)
            s.Add(make());
        s.RemoveAt(2);
        s.RemoveAt(8);
        s.RemoveAtInOrder(0);
        s.ReplaceAt(0, make());
        CHECK_EQ(alive, 7);
        s.RemoveAll();
        CHECK_EQ(alive, 0);
        s.Add(make());
    }
    CHECK_EQ(alive, 0);
    {
        List<Pointer> l;
        for (int i = 0; i < 10; ++i)
            l.AddEnd(make());
        l.RemoveFront();
        l.RemoveEnd();
        l.RemovePosition(l.Front());
        l.Remove(l.End()->value);
        CHECK_EQ(alive, 6);
        l.RemoveAll();
        CHECK_EQ(alive, 0);
        l.AddEnd(make());
    }
    CHECK_EQ(alive, 0);
}

TEST_CASE("lists: an object that uses the list again while it goes")
{
    int alive = 0;
    Array<Pointer> a;
    Set<Pointer> s;
    List<Pointer> l;
    std::vector<std::uint32_t> sizes;
    const auto look = [&] { sizes.push_back(a.Size() + a.Filled() + s.Size() + l.Size()); };
    const auto fill = [&]
    {
        for (int i = 0; i < 3; ++i)
        {
            Thing* const things[3] = {new Thing(alive), new Thing(alive), new Thing(alive)};
            for (Thing* t : things)
                t->atEnd = look;
            a.Add(Pointer(things[0]));
            s.Add(Pointer(things[1]));
            l.AddEnd(Pointer(things[2]));
        }
    };
    fill();
    a.RemoveAll();
    s.RemoveAll();
    l.RemoveAll();
    // Each time the one that goes is out already. In the array it leaves a hole, and the size follows at the end.
    CHECK(sizes == std::vector<std::uint32_t>({11, 10, 9, 5, 4, 3, 2, 1, 0}));
    sizes.clear();
    fill();
    a.RemoveAt(2);
    a.SetAt(0, Pointer());
    s.RemoveAt(0);
    l.RemovePosition(l.Front());
    l.RemoveEnd();
    CHECK(sizes == std::vector<std::uint32_t>({10, 9, 8, 7, 6}));
    // The rest goes while all three are there to be asked.
    a.RemoveAll();
    s.RemoveAll();
    l.RemoveAll();
    CHECK_EQ(alive, 0);
}

TEST_CASE("lists: an array lets go from the first to the last, also when one of them puts something in")
{
    int alive = 0;
    std::vector<int> gone;
    Array<Pointer> a;
    const auto make = [&](int number)
    {
        Thing* const t = new Thing(alive, number);
        t->atEnd = [&gone, number] { gone.push_back(number); };
        return Pointer(t);
    };
    for (int i = 0; i < 6; ++i)
        a.Add(make(i));
    a.RemoveAt(4);
    gone.clear();
    a.SetRoom(3);
    CHECK(gone == std::vector<int>({3, 5}));
    CHECK(a.Size() == 3 && a.Filled() == 3);
    gone.clear();
    // The second one that goes fills the hole of the first.
    a[1]->atEnd = [&]
    {
        gone.push_back(1);
        a.AddFirstEmpty(make(7));
    };
    a.RemoveAll();
    CHECK(gone == std::vector<int>({0, 1, 2, 7}));
    CHECK(a.Size() == 0 && a.Filled() == 0 && a.Room() == 3 && alive == 0);
}

TEST_CASE("lists: many random actions, against a plain model")
{
    std::mt19937 random(11);
    const auto below = [&](std::size_t most) { return static_cast<std::uint32_t>(random() % most); };
    int wrong = 0;
    for (int round = 0; round < 20; ++round)
    {
        Array<int> a(below(4), below(4));
        std::vector<int> places;
        Set<int> s;
        std::vector<int> row;
        List<int> l;
        std::list<int> items;
        std::vector<std::pair<List<int>::Position, std::list<int>::iterator>> kept;
        const std::uint32_t most = round % 2 == 0 ? 12 : 2000;
        for (int step = 0; step < 6000; ++step)
        {
            const int v = static_cast<int>(below(most));
            const std::uint32_t at = below(most);
            switch (below(7))
            {
            case 0:
            case 1:
                wrong += a.Add(v) != places.size();
                places.push_back(v);
                break;
            case 2:
                a.SetAtGrow(at, v);
                if (at >= places.size())
                    places.resize(at + 1);
                places[at] = v;
                break;
            case 3:
                wrong += a.RemoveAt(at) != (at < places.size() ? places[at] : 0);
                if (at < places.size())
                    places[at] = 0;
                if (at + 1 == places.size())
                    places.pop_back();
                break;
            case 4:
            {
                const auto hole = std::find(places.begin(), places.end(), 0);
                const std::size_t place = static_cast<std::size_t>(hole - places.begin());
                wrong += a.AddFirstEmpty(v) != (v == 0 ? NOWHERE : place);
                if (v != 0 && hole != places.end())
                    *hole = v;
                else if (v != 0)
                    places.push_back(v);
                break;
            }
            case 5:
                wrong += a.RemoveAtAndFill(at) != (at < places.size() ? places[at] : 0);
                if (at < places.size())
                {
                    places[at] = places.back();
                    places.pop_back();
                }
                break;
            default:
                if (below(40) == 0)
                {
                    a.Compact();
                    places.erase(std::remove(places.begin(), places.end(), 0), places.end());
                }
            }
            if (below(3) != 0 || row.empty())
            {
                s.Add(v);
                row.push_back(v);
            }
            else if (const std::size_t i = below(row.size()); below(2) == 0)
            {
                wrong += s.RemoveAt(static_cast<std::uint32_t>(i)) != row[i];
                row[i] = row.back();
                row.pop_back();
            }
            else
            {
                wrong += s.RemoveAtInOrder(static_cast<std::uint32_t>(i)) != row[i];
                row.erase(row.begin() + static_cast<std::ptrdiff_t>(i));
            }
            const std::size_t i = kept.empty() ? 0 : below(kept.size()), j = kept.empty() ? 0 : below(kept.size());
            switch (kept.empty() ? 0 : below(6))
            {
            case 0:
            case 1:
                items.push_front(v);
                kept.emplace_back(l.AddFront(v), items.begin());
                break;
            case 2:
                kept.emplace_back(l.InsertAfter(kept[i].first, v), items.insert(std::next(kept[i].second), v));
                break;
            case 3:
                l.MoveToBefore(kept[i].first, kept[j].first);
                if (i != j)
                    items.splice(kept[j].second, items, kept[i].second);
                break;
            case 4:
                l.MoveToAfter(kept[i].first, kept[j].first);
                if (i != j)
                    items.splice(std::next(kept[j].second), items, kept[i].second);
                break;
            default:
                l.RemovePosition(kept[i].first);
                items.erase(kept[i].second);
                kept[i] = kept.back();
                kept.pop_back();
            }
            if (step % 50 != 0)
                continue;
            wrong += !std::equal(a.begin(), a.end(), places.begin(), places.end());
            wrong +=
                a.Filled() != places.size() - static_cast<std::size_t>(std::count(places.begin(), places.end(), 0));
            wrong += !std::equal(s.begin(), s.end(), row.begin(), row.end());
            auto p = l.Front();
            for (const int item : items)
            {
                wrong += p == nullptr || p->value != item;
                p = p != nullptr ? p->Next() : p;
            }
            wrong += p != nullptr || l.Size() != items.size();
        }
    }
    CHECK_EQ(wrong, 0);
}

TEST_CASE("lists: two threads, each with lists of its own")
{
    long long sums[4] = {};
    std::vector<std::thread> threads;
    for (long long& sum : sums)
        threads.emplace_back(
            [&sum]
            {
                for (int round = 0; round < 200; ++round)
                {
                    List<int> l;
                    Array<int> a;
                    Set<int> s;
                    for (int i = 1; i <= 100; ++i)
                    {
                        l.AddEnd(i);
                        a.Add(i);
                        s.AddUnique(i);
                    }
                    for (int i = 0; i < 50; ++i)
                        sum += l.RemoveFront() + a.RemoveAt(static_cast<std::uint32_t>(i)) + s.RemoveAtInOrder(0);
                }
            });
    for (std::thread& t : threads)
        t.join();
    for (const long long sum : sums)
        CHECK_EQ(sum, 200LL * 3 * 1275);
}
