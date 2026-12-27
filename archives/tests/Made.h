// Makes small archives. The layout is in archives/FORMAT.md.
#ifndef SEPTIM_ARCHIVES_TESTS_MADE_H
#define SEPTIM_ARCHIVES_TESTS_MADE_H

#include "../../common/files/tests/Made.h"

namespace madearchive
{
using madebytes::Bytes;
using madebytes::Packed;
using madebytes::Put;

struct File
{
    std::string name, text;
    bool otherWay = false; // Packed when the archive is not, and the reverse.
};
struct Folder
{
    std::string name;
    std::vector<File> files;
};

inline Bytes Archive(const std::vector<Folder>& folders, bool packed)
{
    Bytes rows, blocks, names, data;
    std::uint32_t files = 0, folderNames = 0;
    for (const Folder& folder : folders)
    {
        files += static_cast<std::uint32_t>(folder.files.size());
        folderNames += static_cast<std::uint32_t>(folder.name.size() + 1);
        for (const File& file : folder.files)
            Put(names, file.name + '\0');
    }
    const std::uint32_t count = static_cast<std::uint32_t>(folders.size());
    const std::uint32_t lists = 36 + count * 17 + folderNames + files * 16;
    const std::uint32_t begin = lists + static_cast<std::uint32_t>(names.size());
    for (const Folder& folder : folders)
    {
        Put(rows, 0), Put(rows, 0); // A number made from the name, which the part does not use.
        Put(rows, static_cast<std::uint32_t>(folder.files.size()));
        Put(rows, 36 + count * 16 + static_cast<std::uint32_t>(blocks.size() + names.size()));
        blocks.push_back(static_cast<std::uint8_t>(folder.name.size() + 1));
        Put(blocks, folder.name + '\0');
        for (const File& file : folder.files)
        {
            Bytes bytes;
            if (packed != file.otherWay)
            {
                Put(bytes, static_cast<std::uint32_t>(file.text.size()));
                if (!file.text.empty())
                    for (const std::uint8_t byte : Packed(file.text))
                        bytes.push_back(byte);
            }
            else
                Put(bytes, file.text);
            Put(blocks, 0), Put(blocks, 0);
            Put(blocks, static_cast<std::uint32_t>(bytes.size()) | (file.otherWay ? 0x40000000u : 0));
            Put(blocks, begin + static_cast<std::uint32_t>(data.size()));
            data.insert(data.end(), bytes.begin(), bytes.end());
        }
    }
    Bytes all;
    for (const std::uint32_t value : {0x00415342u, 103u, 36u, packed ? 7u : 3u, count, files, folderNames,
                                      static_cast<std::uint32_t>(names.size()), 0u})
        Put(all, value);
    for (const Bytes* part : {&rows, &blocks, &names, &data})
        all.insert(all.end(), part->begin(), part->end());
    return all;
}

// Of both ways, with an empty file.
inline Bytes Small(bool packed)
{
    return Archive({{"meshes\\clutter", {{"bowl.nif", "a bowl"}, {"cup.nif", std::string(3000, 'c'), true}}},
                    {"meshes", {{"empty.txt", ""}, {"nothing.txt", "", true}}},
                    {"textures\\a", {{"wood.dds", "brown"}}}},
                   packed);
}
} // namespace madearchive

#endif
