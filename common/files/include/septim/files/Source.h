// Where a part gets the bytes of a large file from: the caller says how to read at a place. So a part that reads files
// needs no other part. With DiskFile of the core:
//
//     const core::DiskFile file("Meshes.bsa");
//     const Source source{file.Size(), [](const void* own, std::uint64_t from, void* to, std::size_t n)
//                         { return static_cast<const core::DiskFile*>(own)->ReadAt(from, to, n); }, &file};
#ifndef SEPTIM_FILES_SOURCE_H
#define SEPTIM_FILES_SOURCE_H

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace septim::files
{
struct Source
{
    std::uint64_t size = 0;
    // Gives how many bytes came; fewer than n means that the disk refused. Never asked for bytes past the end. Must
    // allow several threads at once if the caller reads with several.
    std::size_t (*readAt)(const void* own, std::uint64_t from, void* to, std::size_t n) = nullptr;
    const void* own = nullptr; // Lives as long as whatever was opened with this source.

    // All n bytes, or false.
    bool Read(std::uint64_t from, void* to, std::size_t n) const
    {
        return from <= size && n <= size - from && (n == 0 || (readAt != nullptr && readAt(own, from, to, n) == n));
    }
};

// Bytes of the caller, who keeps them.
inline Source InMemory(const void* bytes, std::size_t size)
{
    return {size,
            [](const void* own, std::uint64_t from, void* to, std::size_t n)
            {
                std::memcpy(to, static_cast<const unsigned char*>(own) + from, n);
                return n;
            },
            bytes};
}

// Numbers in the game's files have their lowest byte first.
inline std::uint16_t U16(const std::uint8_t* p) { return static_cast<std::uint16_t>(p[0] | p[1] << 8); }
inline std::uint32_t U32(const std::uint8_t* p)
{
    return p[0] | std::uint32_t{p[1]} << 8 | std::uint32_t{p[2]} << 16 | std::uint32_t{p[3]} << 24;
}
inline float F32(const std::uint8_t* p)
{
    const std::uint32_t bits = U32(p);
    float value;
    std::memcpy(&value, &bits, 4);
    return value;
}
} // namespace septim::files

#endif
