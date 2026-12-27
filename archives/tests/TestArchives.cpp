#include "septim/archives/Archive.h"

#include "Check.h"
#include "Made.h"

#include <atomic>
#include <thread>

using namespace septim;
using archives::Archive;
using madearchive::Bytes;

namespace
{
std::unique_ptr<const Archive> Open(const Bytes& bytes, std::string& error)
{
    return Archive::Open(files::InMemory(bytes.data(), bytes.size()), error);
}

// What a file holds, or "!" and the reason.
std::string Content(const Archive& archive, std::string_view name)
{
    const std::optional<std::size_t> found = archive.Find(name);
    if (!found)
        return "!not there";
    std::vector<std::uint8_t> bytes;
    std::string error;
    return archive.Read(*found, bytes, error) ? std::string(bytes.begin(), bytes.end()) : "!" + error;
}
} // namespace

TEST_CASE("archive: every file, packed or not")
{
    for (const bool packed : {false, true})
    {
        const Bytes bytes = madearchive::Small(packed);
        std::string error = "old";
        const auto archive = Open(bytes, error);
        REQUIRE(archive != nullptr);
        CHECK_EQ(error, "");
        CHECK_EQ(archive->Count(), 5u);
        CHECK_EQ(archive->Name(1), "meshes\\clutter\\cup.nif");
        CHECK_EQ(Content(*archive, "meshes\\clutter\\bowl.nif"), "a bowl");
        CHECK(Content(*archive, "meshes\\clutter\\cup.nif") == std::string(3000, 'c'));
        CHECK_EQ(Content(*archive, "meshes\\empty.txt"), "");
        CHECK_EQ(Content(*archive, "meshes\\nothing.txt"), "");
        CHECK_EQ(Content(*archive, "textures\\a\\wood.dds"), "brown");
        for (std::size_t i = 0; i < archive->Count(); ++i)
            CHECK(archive->Find(archive->Name(i)) == i);
    }
}

TEST_CASE("archive: names")
{
    const Bytes bytes = madearchive::Archive(
        {{"Meshes\\B", {{"One.nif", "1"}}}, {"meshes", {{"two.nif", "2"}, {"two.nif", "3"}}}}, false);
    std::string error;
    const auto archive = Open(bytes, error);
    REQUIRE(archive != nullptr);
    CHECK_EQ(archive->Name(0), "meshes\\b\\one.nif");
    CHECK_EQ(Content(*archive, "MESHES/b/ONE.NIF"), "1");
    CHECK_EQ(Content(*archive, "meshes/two.nif"), "2");
    for (const char* name : {"", "\\", "meshes", "meshes\\", "one.nif", "meshes\\b\\one.ni", "meshes\\b\\one.niff",
                             "meshes\\b\\\\one.nif", "zzz\\one.nif", "meshes\\b\\zzz"})
        CHECK(!archive->Find(name));
}

TEST_CASE("archive: without files")
{
    std::string error;
    const Bytes bytes = madearchive::Archive({}, false);
    const auto archive = Open(bytes, error);
    REQUIRE(archive != nullptr);
    CHECK_EQ(archive->Count(), 0u);
    CHECK(!archive->Find("meshes\\bowl.nif"));
    std::vector<std::uint8_t> to{1};
    CHECK(!archive->Read(0, to, error));
    CHECK(to.empty());
    CHECK_EQ(error, "no such file");
}

TEST_CASE("archive: cut off anywhere is refused")
{
    const Bytes bytes = madearchive::Small(true);
    for (std::size_t n = 0; n < bytes.size(); ++n)
    {
        const Bytes less(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(n));
        std::string error;
        if (Open(less, error) != nullptr || error.empty())
            CHECK_EQ(n, bytes.size());
    }
}

TEST_CASE("archive: any byte changed gives an answer")
{
    const Bytes bytes = madearchive::Small(true);
    int opened = 0;
    for (std::size_t i = 0; i < bytes.size(); ++i)
        for (const int by : {1, 0x40, 0x80, 0xFF})
        {
            Bytes other = bytes;
            other[i] = static_cast<std::uint8_t>(other[i] ^ by);
            std::string error;
            const auto archive = Open(other, error);
            if ((archive == nullptr) == error.empty())
                CHECK_EQ(i, bytes.size());
            for (std::size_t k = 0; archive != nullptr && k < archive->Count(); ++k)
            {
                std::vector<std::uint8_t> to;
                const bool good = archive->Read(k, to, error);
                if (good != error.empty())
                    CHECK_EQ(i, bytes.size());
                ++opened;
            }
        }
    CHECK(opened > 0);
}

TEST_CASE("archive: says what is wrong")
{
    const auto change = [](std::size_t at, std::uint32_t value)
    {
        Bytes bytes = madearchive::Small(true);
        for (std::size_t i = 0; i < 4; ++i)
            bytes[at + i] = static_cast<std::uint8_t>(value >> (8 * i));
        std::string error;
        CHECK(Open(bytes, error) == nullptr);
        return error;
    };
    CHECK_EQ(change(0, 1), "not an archive");
    CHECK_EQ(change(4, 104), "an archive of version 104, not 103");
    CHECK_EQ(change(12, 1), "an archive without names");
    CHECK_EQ(change(12, 0x43), "an archive for another machine");
    CHECK_EQ(change(16, 0xFFFFFFFF), "the archive ends inside its lists");
    CHECK_EQ(change(20, 0xFFFFFFFF), "the archive ends inside its lists");
    CHECK_EQ(change(44, 100), "folder 0 has more files than the archive");
    CHECK_EQ(change(44, 1), "folder 1 has no good name");
}

TEST_CASE("archive: a disk that refuses")
{
    const files::Source refuses{1000, [](const void*, std::uint64_t, void*, std::size_t) { return std::size_t{0}; },
                                nullptr};
    std::string error;
    CHECK(Archive::Open(refuses, error) == nullptr);
    CHECK_EQ(error, "the archive cannot be read");
}

TEST_CASE("archive: several threads at once")
{
    std::vector<madearchive::File> many;
    for (int i = 0; i < 200; ++i)
        many.push_back({std::to_string(i) + ".txt",
                        std::string(static_cast<std::size_t>(i) * 7 + 1, static_cast<char>('a' + i % 26)), i % 3 == 0});
    const Bytes bytes = madearchive::Archive({{"many", many}}, true);
    std::string error;
    const auto archive = Open(bytes, error);
    REQUIRE(archive != nullptr);
    std::atomic<int> wrong{0};
    std::vector<std::thread> threads;
    for (std::size_t t = 0; t < 6; ++t)
        threads.emplace_back(
            [&, t]
            {
                for (std::size_t i = 0; i < 2000; ++i)
                {
                    const madearchive::File& file = many[(i * 7 + t * 31) % many.size()];
                    wrong += Content(*archive, "many\\" + file.name) != file.text;
                }
            });
    for (std::thread& thread : threads)
        thread.join();
    CHECK_EQ(wrong.load(), 0);
}
