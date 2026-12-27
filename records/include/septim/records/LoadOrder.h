// Which of a player's data files count, and in which order: the last one wins.
//
//     std::vector<DataFile> folder; // Every file of the data folder, with the time that it was last written.
//     Order order;
//     std::string error;
//     if (!FindOrder(folder, NamesIn(textOfPluginsTxt), order, error))
//         Log(error); // "B.esp builds on A.esp, which is not there"
//     const auto game = Records::Open(order.files, {}, error);
#ifndef SEPTIM_RECORDS_LOADORDER_H
#define SEPTIM_RECORDS_LOADORDER_H

#include "septim/files/Source.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace septim::records
{
struct DataFile
{
    std::string name; // Without its folder.
    // When it was last written, in ten-millionths of a second from any moment that is the same for all: rounded to
    // seconds, files that were copied together change places.
    std::int64_t written = 0;
    files::Source source;
};

struct Order
{
    std::vector<DataFile> files;       // The ones that are on, the first to be read first.
    std::vector<std::string> messages; // What the player should know: a file that was switched off.
};

constexpr const char* MAIN_FILE = "Oblivion.esm";
constexpr std::size_t MOST_FILES = 254; // That are on, the main one too.

// The names in Plugins.txt: one on a line, and not the lines that begin with #.
std::vector<std::string> NamesIn(std::string_view pluginsTxt);

// Out of all files of the folder those that are on: the wanted ones and all that they build on, or the main file alone
// when none is. Files with another ending than .esm or .esp do not count, nor do empty ones and names that are not
// there. Capitals do not count in a name. False, with the reason in `error`, when a file is missing on which another
// one builds, when the head of one is damaged, or when nothing is on.
bool FindOrder(const std::vector<DataFile>& folder, const std::vector<std::string>& wanted, Order& order,
               std::string& error) noexcept;
} // namespace septim::records

#endif
