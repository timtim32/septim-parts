#include "septim/scene/Find.h"

#include "Walk.h"

#include <cstring>

namespace septim
{
namespace scene
{
const Thing* FindByName(const Thing& top, const char* name) noexcept
{
    if (name == nullptr || *name == 0)
        return nullptr;
    const std::uint32_t sum = Text::SumOf(name);
    const Thing* t = &top;
    while (t != nullptr && (t->NameText() == nullptr || !t->NameText()->Is(name, sum)))
        t = NextOf(*t, top);
    return t;
}

bool NameTable::ByLetters::Equal(const char* a, const char* b) const { return std::strcmp(a, b) == 0; }

void NameTable::Add(const char* name, Thing& thing)
{
    Held<const Text> text = Text::Make(name);
    if (!text)
        return;
    const char* const key = text->Get();
    table.Set(key, {std::move(text), Link(thing)});
}

void NameTable::AddBranch(Thing& top)
{
    for (Thing* t = &top; t != nullptr; t = NextOf(*t, top))
        if (t->NameText() != nullptr)
            table.Set(t->Name(), {Held<const Text>(t->NameText()), Link(*t)});
}

void NameTable::AddCopies(const NameTable& ofModel, const Copies& copies)
{
    for (const auto& item : ofModel.table)
    {
        Entry entry = item.value;
        copies.Follow(entry.thing);
        const char* const key = entry.text->Get();
        table.Set(key, std::move(entry));
    }
}

Thing* NameTable::Find(const char* name) const noexcept
{
    const auto* const item = name != nullptr ? table.Find(name) : nullptr;
    return item != nullptr ? item->value.thing.Get() : nullptr;
}

void FindByRay(const Thing& top, const core::Ray& ray, core::Set<const Thing*>& to)
{
    for (const Thing* t = &top; t != nullptr;)
    {
        const bool isShown = t == &top || t->Parent()->Shows(t->Number());
        const bool isShape = t->Draws() != nullptr;
        if (!isShown || t->IsHidden() || (!isShape && t->WorldBall().radius == 0) || !Meets(ray, t->WorldBall()))
        {
            t = AfterAllOf(*t, top);
            continue;
        }
        if (isShape)
            to.Add(t);
        t = NextOf(*t, top);
    }
}
} // namespace scene
} // namespace septim
