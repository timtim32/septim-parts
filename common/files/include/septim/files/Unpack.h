// Unpacks what zlib packed (RFC 1950 and 1951).
#ifndef SEPTIM_FILES_UNPACK_H
#define SEPTIM_FILES_UNPACK_H

#include <cstddef>
#include <cstdint>

namespace septim::files
{
// Fills exactly `full` bytes at `to`. Null when that went well and the checksum is right, or else the reason. Then `to`
// holds anything. What stands behind the packed bytes does not matter. Takes no memory; any number of threads.
const char* Unpack(const void* packed, std::size_t size, void* to, std::size_t full) noexcept;

// Can `size` packed bytes become `full`? One bit gives at most 258 bytes and takes another bit for the distance. Ask
// before taking memory: a damaged file may promise 4 GB.
inline bool CanBecome(std::uint64_t size, std::uint64_t full) { return full <= size * 1032; }
} // namespace septim::files

#endif
