// Damaged .bsa files.
#include "../../archives/tests/Made.h"
#include "Reader.h"
#include "septim/archives/Archive.h"

namespace damage
{
namespace
{
using namespace septim;

std::vector<Good> Files()
{
    return {{"packed.bsa", madearchive::Small(true)}, {"plain.bsa", madearchive::Small(false)}};
}

void Try(const std::string&, const std::uint8_t* bytes, std::size_t size, Chance&, Answer& answer)
{
    std::string error;
    const auto archive = archives::Archive::Open(files::InMemory(bytes, size), error);
    answer.Said(archive != nullptr, error);
    std::vector<std::uint8_t> to;
    for (std::size_t i = 0; archive != nullptr && i < archive->Count(); ++i)
    {
        if (!archive->Find(archive->Name(i)) && archive->Name(i).find('\\') == archive->Name(i).rfind('\\'))
            answer.Wrong("a file that cannot be found by its own name");
        const bool good = archive->Read(i, to, error);
        if (good != error.empty())
            answer.Wrong("a file without bytes and without a reason, or with both");
    }
}
} // namespace

// The lists of the archive come in whole, and then again in the part's own form.
const Reader ARCHIVES{"archives", 2000, 5, Files, Try};
} // namespace damage
