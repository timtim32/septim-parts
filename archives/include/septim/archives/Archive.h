// Opens the game's archives (.bsa): finds a file by its name and gives its bytes.
//
//     std::string error;
//     const std::unique_ptr<const Archive> meshes = Archive::Open(source, error);
//     if (!meshes)
//         Log(error); // "file 211 lies past the end of the archive"
//     std::vector<std::uint8_t> bytes;
//     if (const auto found = meshes->Find("Meshes/Clutter/Bowl.nif"))
//         if (!meshes->Read(*found, bytes, error))
//             Log(error);
//
// An open archive never changes: any number of threads may find and read at once, if its source allows that.
#ifndef SEPTIM_ARCHIVES_ARCHIVE_H
#define SEPTIM_ARCHIVES_ARCHIVE_H

#include "septim/files/Source.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace septim::archives
{
class Archive
{
public:
    // Reads the lists at the front, no files. Null when the archive is damaged, cut off or of another version, with the
    // reason in `error`.
    static std::unique_ptr<const Archive> Open(const files::Source& source, std::string& error) noexcept;

    // How many files. They are numbered from 0, in the order of the archive.
    std::size_t Count() const noexcept { return entries.size(); }
    // Such as "meshes\clutter\bowl.nif", in small letters. Not checked for "..": do not write to disk under this name
    // without looking.
    std::string Name(std::size_t file) const;
    // Capitals do not matter, and / is the same as \. If a name is there twice, the first one counts.
    std::optional<std::size_t> Find(std::string_view name) const noexcept;
    // All bytes of a file, unpacked. False with the reason in `error` when they are damaged; then `to` is empty. Give
    // the same `to` again and it keeps its memory.
    bool Read(std::size_t file, std::vector<std::uint8_t>& to, std::string& error) const noexcept;

private:
    struct Folder
    {
        std::uint32_t name, length; // In `names`.
    };
    struct File
    {
        std::uint32_t name, length; // In `names`.
        std::uint32_t folder;
        std::uint32_t place, size; // In the archive, as packed.
        bool packed;
    };

    Archive() = default;
    std::string_view FolderOf(const File& file) const;
    std::string_view NameOf(const File& file) const;
    bool ReadLists(std::string& error);

    files::Source source;
    std::string names; // All in small letters.
    std::vector<Folder> folders;
    std::vector<File> entries;
    std::vector<std::uint32_t> sorted; // Numbers of files, by folder and then by name.
};
} // namespace septim::archives

#endif
