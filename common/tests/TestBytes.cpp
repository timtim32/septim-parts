#include "Check.h"
#include "septim/common/Bytes.h"

using namespace septim::common;

namespace
{
struct Thing
{
    float weight = 0;
    bool open = false;
    std::vector<int> list;
};
template <class Way, class Its> void All(Way& way, Its& thing)
{
    way(thing.weight);
    way(thing.open);
    way.Each(thing.list, [&](auto& one) { way(one); });
}
constexpr std::uint32_t MARK = 0x12345678;
} // namespace

TEST_CASE("numbers come back as they were")
{
    const Thing thing{0.1f, true, {3, -4, 5}};
    Bytes bytes;
    Begin(bytes, MARK, 3);
    Writes put(bytes);
    All(put, thing);
    Seal(bytes);
    CHECK_EQ(Broken(bytes.data(), bytes.size(), MARK, 3, "a thing"), "");
    Thing back;
    Reads take(bytes.data() + HEAD, bytes.size() - HEAD);
    All(take, back);
    CHECK(!take.Failed() && take.Left() == 0);
    CHECK(back.weight == thing.weight && back.open && back.list == thing.list);
}

TEST_CASE("what is cut off, damaged, of another kind or version is told, and reading ends at the end")
{
    Bytes bytes;
    Begin(bytes, MARK, 3);
    Writes put(bytes);
    const Thing thing{2, false, {1, 2}};
    All(put, thing);
    Seal(bytes);
    for (std::size_t size = 0; size < bytes.size(); ++size)
        CHECK(!Broken(bytes.data(), size, MARK, 3, "a thing").empty());
    for (std::size_t i = 0; i < bytes.size(); ++i)
    {
        Bytes bad = bytes;
        bad[i] ^= 1;
        CHECK(!Broken(bad.data(), bad.size(), MARK, 3, "a thing").empty());
    }
    CHECK_EQ(Broken(bytes.data(), bytes.size(), MARK, 2, "a thing"), "a thing of version 3, and this program knows 2");
    CHECK_EQ(Broken(bytes.data(), bytes.size(), MARK + 1, 3, "a thing"), "this is not a thing");
    CHECK_EQ(Broken(nullptr, 0, MARK, 3, "a thing"), "this is not a thing");

    // More things than there are bytes for.
    const std::uint8_t many[] = {0xff, 0xff, 0xff, 0x7f, 1};
    std::vector<int> list;
    Reads take(many, sizeof many);
    take.Each(list, [&](int& one) { take(one); });
    CHECK(take.Failed() && list.empty());
    double none = 1;
    Reads end(many, 3);
    end(none);
    CHECK(end.Failed() && none == 0);
}
