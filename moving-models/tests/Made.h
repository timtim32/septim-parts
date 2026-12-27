// Puts a model together in memory, as models::ReadModel would give it, for the tests.
#ifndef SEPTIM_MOVING_MODELS_TESTS_MADE_H
#define SEPTIM_MOVING_MODELS_TESTS_MADE_H

#include "septim/models/Model.h"

#include <deque>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

namespace septim::moving_models::made
{
using namespace models;

struct Made
{
    Model model;
    std::vector<const Block*> blocks;
    std::vector<Link> roots{Link{0}};
    std::deque<std::shared_ptr<void>> kept;

    Made() { model.version = Version(20, 0, 0, 5); }

    // The next block. Its number is Last().
    template <class T> T& Add(Kind kind)
    {
        auto block = std::make_shared<T>();
        block->kind = kind;
        blocks.push_back(block.get());
        kept.push_back(block);
        return *block;
    }
    std::int32_t Last() const { return static_cast<std::int32_t>(blocks.size()) - 1; }

    template <class T> Array<T> List(std::vector<T> values)
    {
        auto list = std::make_shared<std::vector<T>>(std::move(values));
        kept.push_back(list);
        return {list->data(), static_cast<std::uint32_t>(list->size())};
    }
    template <class T> Array<LinkTo<T>> Links(const std::vector<std::int32_t>& numbers)
    {
        std::vector<LinkTo<T>> links;
        for (const std::int32_t number : numbers)
            links.push_back(To<T>(number));
        return List(std::move(links));
    }
    template <class T> static LinkTo<T> To(std::int32_t number)
    {
        LinkTo<T> link;
        link.block = number;
        return link;
    }

    Node& AddNode(const char* name, const std::vector<std::int32_t>& children = {}, Vec3 place = {})
    {
        Node& node = Add<Node>(Kind::NiNode);
        node.name = name;
        node.translation = place;
        node.rotation = {{1, 0, 0, 0, 1, 0, 0, 0, 1}};
        node.children = Links<Placed>(children);
        return node;
    }

    // `numbers`: for each key its time, its value, and what the type adds.
    template <int N> Keys<N> KeysOf(KeyType type, std::uint32_t stride, std::vector<float> numbers)
    {
        Keys<N> keys;
        keys.type = type;
        keys.stride = stride;
        keys.count = static_cast<std::uint32_t>(numbers.size() / stride);
        keys.numbers = List(std::move(numbers));
        return keys;
    }

    // Each of these adds what is needed and gives the number of the interpolator.
    std::int32_t Number(std::vector<float> keys, float value = 0)
    {
        Add<FloatData>(Kind::NiFloatData).keys = KeysOf<1>(KeyType::Linear, 2, std::move(keys));
        const std::int32_t data = Last();
        FloatInterpolator& from = Add<FloatInterpolator>(Kind::NiFloatInterpolator);
        from.value = value;
        from.data = To<FloatData>(data);
        return Last();
    }
    std::int32_t Place(std::vector<float> keys)
    {
        Add<TransformData>(Kind::NiTransformData).translations = KeysOf<3>(KeyType::Linear, 4, std::move(keys));
        const std::int32_t data = Last();
        TransformInterpolator& from = Add<TransformInterpolator>(Kind::NiTransformInterpolator);
        from.translation = {NOTHING, NOTHING, NOTHING};
        from.rotation = {NOTHING, NOTHING, NOTHING, NOTHING};
        from.scale = NOTHING;
        from.data = To<TransformData>(data);
        return Last();
    }
    std::int32_t YesNo(std::vector<ByteKey> keys, std::uint8_t value = 2, Kind kind = Kind::NiBoolInterpolator)
    {
        ByteData& data = Add<ByteData>(Kind::NiBoolData);
        data.keys.type = KeyType::Step;
        data.keys.count = static_cast<std::uint32_t>(keys.size());
        data.keys.keys = List(std::move(keys));
        const std::int32_t number = Last();
        ByteInterpolator& from = Add<ByteInterpolator>(kind);
        from.value = value;
        from.data = To<ByteData>(number);
        return Last();
    }

    // Puts a controller at the end of the chain of `on`.
    template <class T> T& Control(Named& on, Kind kind, std::uint16_t flags, float start = 0, float stop = 1)
    {
        T& controller = Add<T>(kind);
        controller.flags = flags;
        controller.start = start;
        controller.stop = stop;
        LinkTo<Controller>* end = &on.controller;
        while (end->block >= 0)
            end = const_cast<LinkTo<Controller>*>(
                &static_cast<const Controller*>(blocks[static_cast<std::size_t>(end->block)])->next);
        end->block = Last();
        return controller;
    }
    template <class T> T& GiveProperty(Placed& on, Kind kind)
    {
        T& property = Add<T>(kind);
        std::vector<LinkTo<Property>> all(on.properties.begin(), on.properties.end());
        all.push_back(To<Property>(Last()));
        on.properties = List(std::move(all));
        return property;
    }

    static SequenceTarget Target(const char* node, std::int32_t interpolator,
                                 const char* controller = "NiTransformController", const char* property = "",
                                 const char* variable1 = "", const char* variable2 = "")
    {
        SequenceTarget target;
        target.interpolator = To<Interpolator>(interpolator);
        target.node = node;
        target.property = property;
        target.controllerKind = controller;
        target.variable1 = variable1;
        target.variable2 = variable2;
        return target;
    }
    std::int32_t NamedOne(const char* name, float stop, std::uint32_t cycle, std::vector<SequenceTarget> targets,
                          const char* root = "Scene")
    {
        Sequence& sequence = Add<Sequence>(Kind::NiControllerSequence);
        sequence.name = name;
        sequence.stop = stop;
        sequence.cycle = cycle;
        sequence.rootName = root;
        sequence.targets = List(std::move(targets));
        return Last();
    }
    void Manage(Named& on, const std::vector<std::int32_t>& sequences, std::int32_t palette = -1)
    {
        ControllerManager& manager = Control<ControllerManager>(on, Kind::NiControllerManager, 12);
        manager.sequences = Links<Sequence>(sequences);
        manager.palette = To<ObjectPalette>(palette);
    }

    const Model& Done()
    {
        model.blocks = {blocks.data(), static_cast<std::uint32_t>(blocks.size())};
        model.roots = {roots.data(), static_cast<std::uint32_t>(roots.size())};
        return model;
    }

    static constexpr float NOTHING = -3.4028235e38f; // As the files have it.
};
} // namespace septim::moving_models::made

#endif
