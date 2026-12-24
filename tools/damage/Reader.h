// What the tool has to know of one reader. Each has a file of its own here, Try….cpp.
#ifndef SEPTIM_DAMAGE_READER_H
#define SEPTIM_DAMAGE_READER_H

#include "Damage.h"

namespace damage
{
// What became of one file.
class Answer
{
public:
    // Memory is counted from here on. It was called already when the reader gets the file.
    void Begin();
    // Right after reading: whether it was read, and the reason if not.
    void Said(bool yes, const std::string& reason);
    // Something that must not be, such as a number that is not finite.
    void Wrong(const std::string& what) { wrong += (wrong.empty() ? "" : ", ") + what; }

    bool read = false;
    std::string reason, wrong;
    std::size_t memory = 0; // That was asked for while reading, in bytes, also when it was given back.
    std::size_t least = 0;  // So much memory is fine for any file.
    std::size_t times = 0;  // And so many times the size of the file on top of that.
    std::size_t size = 0;
};

struct Reader
{
    const char* name;
    std::size_t least, times; // As in Answer.
    std::vector<Good> (*files)();
    // Reads the bytes and uses all that comes out. `chance` is for settings.
    void (*read)(const std::string& name, const std::uint8_t* bytes, std::size_t size, Chance& chance, Answer& answer);
};

extern const Reader MODELS, PICTURES, FACES, ANIMATION, TREES;
#ifdef SEPTIM_DAMAGE_MOVIE
extern const Reader MOVIE;
#endif
} // namespace damage

#endif
