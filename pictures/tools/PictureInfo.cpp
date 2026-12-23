// Says what is in pictures, one line of JSON for each, without making levels: picture_info FILE... Or with - as the
// only argument many pictures from the standard input, each as a line "ARCHIVE<tab>PATH<tab>BYTES" and then its bytes.
#include "septim/pictures/Picture.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

using namespace septim::pictures;

namespace
{
// CRC-32 as in zlib and PNG. [doc] RFC 1952, chapter 8.
std::uint32_t Checksum(const std::uint8_t* bytes, std::size_t size)
{
    static const std::array<std::uint32_t, 256> TABLE = []
    {
        std::array<std::uint32_t, 256> t{};
        for (std::uint32_t i = 0; i < 256; ++i)
        {
            t[i] = i;
            for (int k = 0; k < 8; ++k)
                t[i] = t[i] & 1 ? 0xEDB88320u ^ t[i] >> 1 : t[i] >> 1;
        }
        return t;
    }();
    std::uint32_t c = 0xFFFFFFFF;
    for (std::size_t i = 0; i < size; ++i)
        c = TABLE[(c ^ bytes[i]) & 0xFF] ^ c >> 8;
    return ~c;
}

// The number that Direct3D 9 has for a format, in the order of Format. [doc] Microsoft, "D3DFORMAT enumeration".
constexpr std::uint32_t DIRECT3D[] = {0x31545844, 0x32545844, 0x33545844, 0x34545844, 0x35545844, 21,  22,  32,  33,
                                      20,         0,          23,         25,         24,         26,  30,  50,  51,
                                      28,         81,         60,         111,        112,        113, 114, 115, 116};
static_assert(sizeof(DIRECT3D) / sizeof(DIRECT3D[0]) == FORMATS);

std::string Quoted(const std::string& text)
{
    std::string out = "\"";
    for (const char c : text)
    {
        if (c == '"' || c == '\\')
            out += '\\';
        if (static_cast<unsigned char>(c) >= ' ')
            out += c;
    }
    return out + '"';
}

bool Tell(const std::string& archive, const std::string& path, const std::vector<std::uint8_t>& file)
{
    std::string error;
    const std::optional<Picture> p = Read(file.data(), file.size(), path, {0, 1, false}, error);
    std::printf("{\"archive\":%s,\"path\":%s,", Quoted(archive).c_str(), Quoted(path).c_str());
    if (!p)
    {
        std::printf("\"error\":%s}\n", Quoted(error).c_str());
        return false;
    }
    std::printf("\"kind\":\"%s\",\"format\":%u,\"width\":%u,\"height\":%u,\"depth\":%u,\"faces\":%u,\"levels\":[",
                NameOf(p->format), DIRECT3D[static_cast<std::size_t>(p->format)], p->width, p->height, p->depth,
                p->faces);
    for (std::size_t i = 0; i < p->all.size(); ++i)
        std::printf("%s[%zu,%u]", i ? "," : "", p->all[i].size, Checksum(p->all[i].bytes, p->all[i].size));
    std::printf("]%s%s}\n", p->note.empty() ? "" : ",\"note\":", p->note.empty() ? "" : Quoted(p->note).c_str());
    return true;
}
} // namespace

int main(int count, char** arguments)
{
    if (count < 2)
    {
        std::puts("picture_info FILE...   or   picture_info -");
        return 2;
    }
    bool good = true;
    if (count == 2 && std::string(arguments[1]) == "-")
    {
#ifdef _WIN32
        _setmode(_fileno(stdin), _O_BINARY);
#endif
        std::string archive, path, size;
        while (std::getline(std::cin, archive, '\t') && std::getline(std::cin, path, '\t') &&
               std::getline(std::cin, size))
        {
            const unsigned long bytes = std::strtoul(size.c_str(), nullptr, 10);
            std::vector<std::uint8_t> file(bytes <= 1ul << 30 ? bytes : 0);
            if (file.size() != bytes ||
                !std::cin.read(reinterpret_cast<char*>(file.data()), static_cast<std::streamsize>(file.size())))
            {
                std::fputs("the input ends too early\n", stderr);
                return 2;
            }
            good = Tell(archive, path, file) && good;
        }
        return good ? 0 : 1;
    }
    for (int i = 1; i < count; ++i)
    {
        std::ifstream in(arguments[i], std::ios::binary);
        if (!in)
        {
            std::fprintf(stderr, "cannot open %s\n", arguments[i]);
            good = false;
            continue;
        }
        const std::vector<std::uint8_t> file((std::istreambuf_iterator<char>(in)), {});
        good = Tell("", arguments[i], file) && good;
    }
    return good ? 0 : 1;
}
