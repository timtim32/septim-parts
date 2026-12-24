// Files as rows of bytes: on disk, or in memory. Who reads a model does not know which of the two it has.
#ifndef SEPTIM_CORE_FILES_H
#define SEPTIM_CORE_FILES_H

#include <cstddef>
#include <cstdint>
#include <memory>

namespace septim
{
namespace core
{
// One file belongs to one thread at a time. Two files may be used by two threads at the same time.
class File
{
public:
    File() = default;
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    virtual ~File() = default;

    // Bad is for good: then Read and Write give 0.
    virtual bool Good() const noexcept = 0;
    // Up to n bytes. Gives how many: less than n only at the end, and the rest of `to` stays as it was.
    virtual std::size_t Read(void* to, std::size_t n) noexcept = 0;
    // Gives how many were taken.
    virtual std::size_t Write(const void* bytes, std::size_t n) noexcept = 0;
    // All bytes in the file, also those that wait to be written. The place stays.
    virtual std::uint64_t Size() const noexcept = 0;

    // Reads until a line end (byte 10) or until room - 1 letters are kept, and puts a zero behind them. The line end
    // and every byte 13 are left out. Gives how many bytes were used up, those too: 0 only at the end, or with room 1.
    std::size_t Line(char* to, std::size_t room) noexcept;
    // Without its ending zero.
    std::size_t PutText(const char* text) noexcept;
};

// Append goes on behind the last byte. Write and Append make the file when it is not there, and Write empties it at
// once.
enum class OpenTo
{
    Read,
    Write,
    Append
};

enum class From
{
    Start,
    Here,
    End
};

// A file is read or written, not both: a Write in a file that is read gives 0 and does no harm, and the reverse.
class DiskFile final : public File
{
public:
    // `name` is UTF-8, on Windows too. `about` is how much to read ahead or to save up, and never shows in an answer;
    // with 0 every call goes to the system, and more than 1 MB is never kept. Bad when the file cannot be opened, and
    // for a folder.
    explicit DiskFile(const char* name, OpenTo to = OpenTo::Read, std::size_t about = 64 * 1024) noexcept;
    ~DiskFile() override { Close(); }

    bool Good() const noexcept override { return good; }
    std::size_t Read(void* to, std::size_t n) noexcept override;
    std::size_t Write(const void* bytes, std::size_t n) noexcept override;
    std::uint64_t Size() const noexcept override;

    // n is added in all three: four before the end is Go(-4, From::End). Past the end is allowed: reading gives 0
    // there, and writing fills the gap with zeros. Before the first byte makes the file bad.
    void Go(std::int64_t n, From from = From::Start) noexcept;
    std::uint64_t Place() const noexcept { return place; }

    // Up to n bytes from a place, without moving anything and without reading ahead: only for a file that is read.
    // Several threads may do this at once, also while one of them uses the rest of the file, but not while it is
    // closed. Fewer than n although the file is long enough: the disk refused. The file stays good.
    std::size_t ReadAt(std::uint64_t from, void* to, std::size_t n) const noexcept;

    // Waits until the disk itself holds everything written so far, so that it outlives a loss of power. Takes long.
    bool ToDisk() noexcept;
    // Everything written is in the file afterwards. False when bytes were lost, when the file was bad, and when there
    // was none open.
    bool Close() noexcept;

private:
    bool HandOver() noexcept;

    std::intptr_t handle = -1;
    std::uint64_t place = 0;
    // Bytes read ahead or waiting to be written: `held` of them, of which the first belongs at `heldFrom`.
    std::unique_ptr<unsigned char[]> buffer;
    std::uint64_t heldFrom = 0;
    std::size_t held = 0;
    std::size_t room = 0;
    OpenTo way;
    bool good = false;
};

// Always good.
class MemoryFile final : public File
{
public:
    // Empty, and grows. Writing always goes to the end, and reading goes on from where reading was.
    MemoryFile() = default;
    // Over bytes of the caller, which must live longer than the file: only to read, and never freed here.
    MemoryFile(const void* bytes, std::size_t n) noexcept : bytes(static_cast<const unsigned char*>(bytes)), size(n) {}

    bool Good() const noexcept override { return true; }
    std::size_t Read(void* to, std::size_t n) noexcept override;
    // Gives 0 over bytes of the caller, and when there is no memory.
    std::size_t Write(const void* from, std::size_t n) noexcept override;
    std::uint64_t Size() const noexcept override { return size; }

    // All bytes in one block, good until the next Write.
    const unsigned char* Bytes() const noexcept { return bytes; }
    // Hands that block over, and the file is empty again. Null when nothing was written, and over bytes of the caller,
    // which has them already: then nothing changes.
    std::unique_ptr<unsigned char[]> Take() noexcept;

private:
    std::unique_ptr<unsigned char[]> own;
    const unsigned char* bytes = nullptr;
    std::size_t size = 0;
    std::size_t room = 0;
    std::size_t place = 0;
};

// Can this name be opened? Nothing is made, emptied or changed, also when asked for writing.
bool CanOpen(const char* name, OpenTo to = OpenTo::Read) noexcept;

// How a file is opened by name. The game may give functions of its own, which also look in archives; whoever opens
// files for the game takes one of these from its caller. As it is made it opens files on disk.
struct Opener
{
    // Null when it cannot be opened.
    std::unique_ptr<File> (*open)(void* own, const char* name, OpenTo to, std::size_t about) = OnDisk;
    bool (*can)(void* own, const char* name, OpenTo to) = CanOnDisk;
    void* own = nullptr; // Whatever the two functions need.

    std::unique_ptr<File> Open(const char* name, OpenTo to = OpenTo::Read, std::size_t about = 64 * 1024) const
    {
        return open(own, name, to, about);
    }
    bool Can(const char* name, OpenTo to = OpenTo::Read) const { return can(own, name, to); }

    static std::unique_ptr<File> OnDisk(void*, const char* name, OpenTo to, std::size_t about) noexcept;
    static bool CanOnDisk(void*, const char* name, OpenTo to) noexcept { return CanOpen(name, to); }
};
} // namespace core
} // namespace septim

#endif
