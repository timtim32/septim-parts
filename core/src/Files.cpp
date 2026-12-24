// Places in a file are 64 bits on 32-bit systems too. Before any header of the system.
#ifndef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS 64
#endif

#include "septim/core/Files.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <new>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <cwchar>
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace septim
{
namespace core
{
namespace
{
constexpr std::intptr_t NONE = -1;
constexpr std::size_t PIECE = 1u << 30; // No system takes more than 2 GB in one call.
constexpr std::size_t MOST_AHEAD = 1u << 20;
constexpr std::uint64_t LAST = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());

// What the system does. ReadPiece and WritePiece name the place in the call itself, so threads do not disturb each
// other. They give -1 when the system refuses.
#ifdef _WIN32
HANDLE Of(std::intptr_t handle) { return reinterpret_cast<HANDLE>(handle); }

// Null when the name is not UTF-8.
std::unique_ptr<wchar_t[]> Wide(const char* name)
{
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name, -1, nullptr, 0);
    std::unique_ptr<wchar_t[]> wide(size > 0 ? new (std::nothrow) wchar_t[static_cast<std::size_t>(size)] : nullptr);
    if (wide != nullptr)
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name, -1, wide.get(), size);
    return wide;
}

// Others may read, write, rename and delete the file meanwhile, as on the other systems.
std::intptr_t OpenWide(const wchar_t* name, DWORD access, DWORD how, DWORD flags)
{
    const DWORD share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    return reinterpret_cast<std::intptr_t>(CreateFileW(name, access, share, nullptr, how, flags, nullptr));
}

bool CloseHandleOf(std::intptr_t handle) { return CloseHandle(Of(handle)) != 0; }

// A folder cannot be opened this way.
std::intptr_t OpenNamed(const char* name, OpenTo to)
{
    const std::unique_ptr<wchar_t[]> wide = Wide(name);
    if (wide == nullptr)
        return NONE;
    if (to == OpenTo::Read)
        return OpenWide(wide.get(), GENERIC_READ, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    return OpenWide(wide.get(), GENERIC_WRITE, to == OpenTo::Write ? CREATE_ALWAYS : OPEN_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL);
}

// Whether it may be written, or made in its folder.
bool CanWrite(const char* name)
{
    const std::unique_ptr<wchar_t[]> wide = Wide(name);
    if (wide == nullptr)
        return false;
    std::intptr_t handle = OpenWide(wide.get(), GENERIC_WRITE, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL);
    if (handle == NONE)
    {
        if (GetLastError() != ERROR_FILE_NOT_FOUND)
            return false;
        std::size_t end = std::wcslen(wide.get());
        while (end > 0 && wide[end - 1] != L'/' && wide[end - 1] != L'\\' && wide[end - 1] != L':')
            --end;
        if (wide[end] == 0)
            return false;
        wide[end] = 0;
        handle = OpenWide(end > 0 ? wide.get() : L".", FILE_ADD_FILE, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS);
    }
    return handle != NONE && CloseHandleOf(handle);
}

OVERLAPPED At(std::uint64_t place)
{
    OVERLAPPED at = {};
    at.Offset = static_cast<DWORD>(place);
    at.OffsetHigh = static_cast<DWORD>(place >> 32);
    return at;
}

std::int64_t ReadPiece(std::intptr_t handle, std::uint64_t place, void* to, std::size_t n)
{
    OVERLAPPED at = At(place);
    DWORD done = 0;
    if (ReadFile(Of(handle), to, static_cast<DWORD>(n), &done, &at) == 0)
        return GetLastError() == ERROR_HANDLE_EOF ? 0 : -1;
    return done;
}

std::int64_t WritePiece(std::intptr_t handle, std::uint64_t place, const void* from, std::size_t n)
{
    OVERLAPPED at = At(place);
    DWORD done = 0;
    return WriteFile(Of(handle), from, static_cast<DWORD>(n), &done, &at) == 0 ? -1 : static_cast<std::int64_t>(done);
}

std::uint64_t SizeOf(std::intptr_t handle)
{
    LARGE_INTEGER size;
    return GetFileSizeEx(Of(handle), &size) != 0 ? static_cast<std::uint64_t>(size.QuadPart) : 0;
}

bool Settle(std::intptr_t handle) { return FlushFileBuffers(Of(handle)) != 0; }
#else
int Of(std::intptr_t handle) { return static_cast<int>(handle); }

int OpenPlain(const char* name, int flags)
{
    int file;
    do
        file = open(name, flags | O_CLOEXEC, 0666);
    while (file < 0 && errno == EINTR);
    return file;
}

// After an interruption the file is closed all the same.
bool CloseHandleOf(std::intptr_t handle) { return close(Of(handle)) == 0 || errno == EINTR; }

// Reading a folder works up to here, so it is asked.
std::intptr_t OpenNamed(const char* name, OpenTo to)
{
    const int file = OpenPlain(name, to == OpenTo::Read    ? O_RDONLY
                                     : to == OpenTo::Write ? O_WRONLY | O_CREAT | O_TRUNC
                                                           : O_WRONLY | O_CREAT);
    struct stat about;
    if (file >= 0 && (fstat(file, &about) != 0 || S_ISDIR(about.st_mode)))
    {
        CloseHandleOf(file);
        return NONE;
    }
    return file;
}

// Whether it may be written, or made in its folder.
bool CanWrite(const char* name)
{
    const int file = OpenPlain(name, O_WRONLY);
    if (file >= 0)
        return CloseHandleOf(file);
    if (errno != ENOENT)
        return false;
    const char* const slash = std::strrchr(name, '/');
    const char* const last = slash != nullptr ? slash + 1 : name;
    if (*last == 0)
        return false;
    const std::size_t length = static_cast<std::size_t>(last - name);
    const std::unique_ptr<char[]> folder(new (std::nothrow) char[length + 2]);
    if (folder == nullptr)
        return false;
    std::memcpy(folder.get(), name, length);
    std::memcpy(folder.get() + length, ".", 2);
    return access(folder.get(), W_OK | X_OK) == 0;
}

std::int64_t ReadPiece(std::intptr_t handle, std::uint64_t place, void* to, std::size_t n)
{
    ssize_t done;
    do
        done = pread(Of(handle), to, n, static_cast<off_t>(place));
    while (done < 0 && errno == EINTR);
    return done;
}

std::int64_t WritePiece(std::intptr_t handle, std::uint64_t place, const void* from, std::size_t n)
{
    ssize_t done;
    do
        done = pwrite(Of(handle), from, n, static_cast<off_t>(place));
    while (done < 0 && errno == EINTR);
    return done;
}

std::uint64_t SizeOf(std::intptr_t handle)
{
    struct stat about;
    return fstat(Of(handle), &about) == 0 ? static_cast<std::uint64_t>(about.st_size) : 0;
}

bool Settle(std::intptr_t handle)
{
#ifdef F_FULLFSYNC
    // On a Mac fsync leaves the bytes in the memory of the disk. Some disks do not know this question.
    if (fcntl(Of(handle), F_FULLFSYNC) == 0)
        return true;
#endif
    return fsync(Of(handle)) == 0;
}
#endif

// Gives how many bytes there were. `refused` becomes true when the system could not read, and stays as it was
// otherwise.
std::size_t ReadAll(std::intptr_t handle, std::uint64_t place, void* to, std::size_t n, bool& refused)
{
    std::size_t done = 0;
    while (done < n && place + done <= LAST)
    {
        const std::int64_t got =
            ReadPiece(handle, place + done, static_cast<unsigned char*>(to) + done, std::min(n - done, PIECE));
        if (got <= 0)
        {
            refused = refused || got < 0;
            break;
        }
        done += static_cast<std::size_t>(got);
    }
    return done;
}

// Gives how many bytes the system took: less than n when it refused one.
std::size_t WriteAll(std::intptr_t handle, std::uint64_t place, const void* from, std::size_t n)
{
    std::size_t done = 0;
    while (done < n && place + done <= LAST)
    {
        const std::int64_t took =
            WritePiece(handle, place + done, static_cast<const unsigned char*>(from) + done, std::min(n - done, PIECE));
        if (took <= 0)
            break;
        done += static_cast<std::size_t>(took);
    }
    return done;
}
} // namespace

std::size_t File::Line(char* to, std::size_t room) noexcept
{
    if (room == 0)
        return 0;
    std::size_t used = 0;
    std::size_t kept = 0;
    char letter;
    while (kept + 1 < room && Read(&letter, 1) == 1)
    {
        ++used;
        if (letter == '\n')
            break;
        if (letter != '\r')
            to[kept++] = letter;
    }
    to[kept] = 0;
    return used;
}

std::size_t File::PutText(const char* text) noexcept { return Write(text, std::strlen(text)); }

DiskFile::DiskFile(const char* name, OpenTo to, std::size_t about) noexcept
    : handle(name != nullptr ? OpenNamed(name, to) : NONE), room(std::min(about, MOST_AHEAD)), way(to),
      good(handle != NONE)
{
    if (!good)
        return;
    if (way == OpenTo::Append)
        place = SizeOf(handle);
    // Not more than there is to read.
    if (way == OpenTo::Read)
        room = static_cast<std::size_t>(std::min<std::uint64_t>(room, SizeOf(handle)));
}

std::size_t DiskFile::Read(void* to, std::size_t n) noexcept
{
    if (!good || way != OpenTo::Read)
        return 0;
    unsigned char* const out = static_cast<unsigned char*>(to);
    std::size_t done = 0;
    bool refused = false;
    while (done < n)
    {
        if (place >= heldFrom && place - heldFrom < held)
        {
            const std::size_t skip = static_cast<std::size_t>(place - heldFrom);
            const std::size_t count = std::min(n - done, held - skip);
            std::memcpy(out + done, buffer.get() + skip, count);
            done += count;
            place += count;
            continue;
        }
        // Much goes straight to the caller, and so does everything when there is no memory to read ahead.
        if (n - done < room && buffer == nullptr)
            buffer.reset(new (std::nothrow) unsigned char[room]);
        if (n - done >= room || buffer == nullptr)
        {
            const std::size_t count = ReadAll(handle, place, out + done, n - done, refused);
            done += count;
            place += count;
            break;
        }
        heldFrom = place;
        held = ReadAll(handle, place, buffer.get(), room, refused);
        if (held == 0)
            break;
        // What came before a refusal still counts; the next call meets it again.
        refused = false;
    }
    good = !refused;
    return done;
}

std::size_t DiskFile::Write(const void* bytes, std::size_t n) noexcept
{
    if (!good || way == OpenTo::Read || n == 0)
        return 0;
    // What waits is one row without a gap.
    if (held > 0 && (place != heldFrom + held || n > room - held) && !HandOver())
        return 0;
    if (n < room && buffer == nullptr)
        buffer.reset(new (std::nothrow) unsigned char[room]);
    if (n >= room || buffer == nullptr)
    {
        const std::size_t done = WriteAll(handle, place, bytes, n);
        place += done;
        good = done == n;
        return done;
    }
    if (held == 0)
        heldFrom = place;
    std::memcpy(buffer.get() + held, bytes, n);
    held += n;
    place += n;
    return n;
}

// Gives the system what waits. What it refuses is lost.
bool DiskFile::HandOver() noexcept
{
    if (way != OpenTo::Read && held > 0)
    {
        good = WriteAll(handle, heldFrom, buffer.get(), held) == held && good;
        held = 0;
    }
    return good;
}

std::uint64_t DiskFile::Size() const noexcept
{
    if (handle == NONE)
        return 0;
    const std::uint64_t size = SizeOf(handle);
    return way != OpenTo::Read && held > 0 ? std::max(size, heldFrom + held) : size;
}

void DiskFile::Go(std::int64_t n, From from) noexcept
{
    if (!good)
        return;
    const std::uint64_t base = from == From::Start ? 0 : from == From::Here ? place : Size();
    // The size of a negative number, also of the lowest one.
    const std::uint64_t back = n < 0 ? 0 - static_cast<std::uint64_t>(n) : 0;
    if (n < 0 ? back > base : static_cast<std::uint64_t>(n) > LAST - base)
        good = false;
    else
        place = n < 0 ? base - back : base + static_cast<std::uint64_t>(n);
}

std::size_t DiskFile::ReadAt(std::uint64_t from, void* to, std::size_t n) const noexcept
{
    bool refused = false;
    return handle != NONE && way == OpenTo::Read ? ReadAll(handle, from, to, n, refused) : 0;
}

bool DiskFile::ToDisk() noexcept
{
    if (HandOver() && way != OpenTo::Read)
        good = Settle(handle);
    return good;
}

bool DiskFile::Close() noexcept
{
    if (handle == NONE)
        return false;
    const bool whole = HandOver();
    const bool closed = CloseHandleOf(handle);
    handle = NONE;
    held = 0;
    good = false;
    buffer.reset();
    return whole && closed;
}

std::size_t MemoryFile::Read(void* to, std::size_t n) noexcept
{
    const std::size_t count = std::min(n, size - place);
    if (count > 0)
        std::memcpy(to, bytes + place, count);
    place += count;
    return count;
}

std::size_t MemoryFile::Write(const void* from, std::size_t n) noexcept
{
    // Bytes that are not its own belong to the caller.
    if (n == 0 || (bytes != nullptr && own == nullptr) || n > std::numeric_limits<std::size_t>::max() / 2 - size)
        return 0;
    std::unique_ptr<unsigned char[]> old; // Lives until the end: `from` may lie in it.
    if (n > room - size)
    {
        const std::size_t more = std::max(size + n, std::max<std::size_t>(room * 2, 256));
        std::unique_ptr<unsigned char[]> larger(new (std::nothrow) unsigned char[more]);
        if (larger == nullptr)
            return 0;
        if (size > 0)
            std::memcpy(larger.get(), own.get(), size);
        old = std::move(own);
        own = std::move(larger);
        bytes = own.get();
        room = more;
    }
    std::memcpy(own.get() + size, from, n);
    size += n;
    return n;
}

std::unique_ptr<unsigned char[]> MemoryFile::Take() noexcept
{
    if (own != nullptr)
    {
        bytes = nullptr;
        size = room = place = 0;
    }
    return std::move(own);
}

bool CanOpen(const char* name, OpenTo to) noexcept
{
    if (name == nullptr)
        return false;
    if (to != OpenTo::Read)
        return CanWrite(name);
    const std::intptr_t handle = OpenNamed(name, to);
    return handle != NONE && CloseHandleOf(handle);
}

std::unique_ptr<File> Opener::OnDisk(void*, const char* name, OpenTo to, std::size_t about) noexcept
{
    std::unique_ptr<File> file(new (std::nothrow) DiskFile(name, to, about));
    return file != nullptr && file->Good() ? std::move(file) : nullptr;
}
} // namespace core
} // namespace septim
