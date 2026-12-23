#include "septim/animation/Binding.h"

#include "Text.h"

#include <cstddef>
#include <exception>
#include <unordered_map>
#include <utility>

namespace septim::animation
{
namespace
{
// The names of a target in one text. A zero stands between them, which no name of a file holds.
std::string NameOf(const Target& target)
{
    std::string name;
    for (const std::string* part : {&target.node, &target.property, &target.controller, &target.which, &target.part})
    {
        name += detail::Lowered(*part);
        name += '\0';
    }
    return name;
}
} // namespace

std::shared_ptr<const Binding> Bind(std::shared_ptr<const Animation> animation, const Layout& layout) noexcept
{
    if (!animation)
        return nullptr;
    try
    {
        // Of two tracks with one name the first counts.
        std::unordered_map<std::string, std::int32_t> bones, values;
        for (std::size_t i = 0; i < animation->TrackCount(); ++i)
        {
            const Target& target = animation->TargetOf(i);
            if (animation->MovesBone(i))
                bones.emplace(detail::Lowered(target.node), static_cast<std::int32_t>(i));
            else
                values.emplace(NameOf(target), static_cast<std::int32_t>(i));
        }
        const auto find = [](const auto& tracks, const std::string& name)
        {
            const auto found = tracks.find(name);
            return found == tracks.end() ? -1 : found->second;
        };
        auto binding = std::make_shared<Binding>();
        binding->trackOfBone.reserve(layout.bones.size());
        for (const std::string& bone : layout.bones)
            binding->trackOfBone.push_back(find(bones, detail::Lowered(bone)));
        binding->trackOfValue.reserve(layout.values.size());
        for (const Target& target : layout.values)
            binding->trackOfValue.push_back(find(values, NameOf(target)));
        binding->animation = std::move(animation);
        return binding;
    }
    catch (const std::exception&)
    {
        return nullptr;
    }
}
} // namespace septim::animation
