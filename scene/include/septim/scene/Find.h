// Finding things in a branch. None of this changes anything, so several threads may look in one branch at once.
#ifndef SEPTIM_SCENE_FIND_H
#define SEPTIM_SCENE_FIND_H

#include "septim/core/Rays.h"
#include "septim/core/Table.h"
#include "septim/scene/Copy.h"

namespace septim
{
namespace scene
{
// The thing itself first, then its children by number, each with all below it before the next. The first one that has
// the name, to the letter. Null when there is none, and for no name or an empty one.
const Thing* FindByName(const Thing& top, const char* name) noexcept;
inline Thing* FindByName(Thing& top, const char* name) noexcept
{
    return const_cast<Thing*>(FindByName(static_cast<const Thing&>(top), name));
}

// From a name to a thing, for models with named animations. Of two with the same name it has the one that was added
// last, so it can give another thing than FindByName. It holds no thing: one that ended is not found any more.
class NameTable
{
public:
    explicit NameTable(std::uint32_t rows = 101) noexcept : table(rows) {}

    void Add(const char* name, Thing& thing); // Nothing happens for no name.
    // All of a branch that have a name, in the order of FindByName.
    void AddBranch(Thing& top);
    // All of the table of a model, pointing inside the copy.
    void AddCopies(const NameTable& ofModel, const Copies& copies);
    Thing* Find(const char* name) const noexcept;
    std::uint32_t Count() const noexcept { return table.Count(); }

private:
    struct Entry
    {
        Held<const Text> text;
        Link thing;
    };
    // The key stands in the text of its entry.
    struct ByLetters : core::PlainRules
    {
        std::uint32_t Order(const char* key) const { return Text::SumOf(key); }
        bool Equal(const char* a, const char* b) const;
        void Changed(const char*& key, Entry& value, const char*& newKey, Entry& newValue) const
        {
            std::swap(key, newKey);
            std::swap(value, newValue);
        }
    };
    core::Table<const char*, Entry, ByLetters> table;
};

// The shapes below `top` whose ball the ray meets, in the same order; the caller holds the ray against their triangles.
// What is hidden is left out with all below it, and so are a group whose ball is not met or has no size, and the
// children that a thing does not show. Adds to `to`.
void FindByRay(const Thing& top, const core::Ray& ray, core::Set<const Thing*>& to);
} // namespace scene
} // namespace septim

#endif
