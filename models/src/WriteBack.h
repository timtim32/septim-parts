// Writes a model as a file again, to check that nothing of it was lost. For the tests and the tool.
#ifndef SEPTIM_MODELS_WRITE_BACK_H
#define SEPTIM_MODELS_WRITE_BACK_H

#include "Fields.h"
#include "Reader.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace septim::models
{

class Writer
{
public:
    std::uint32_t version = 0, userVersion = 0, userVersion2 = 0;
    std::vector<std::uint8_t> bytes;

    template <class... T> void operator()(const T&... values)
    {
        static_assert((IsPlain<T> && ...));
        (Put(&values, sizeof(T)), ...);
    }
    void Flag(std::uint8_t value)
    {
        if (version <= Version(4, 1, 0, 1))
            (*this)(std::uint32_t{value});
        else
            (*this)(value);
    }
    void String(Text text)
    {
        (*this)(static_cast<std::uint32_t>(text.size()));
        Put(text.data(), text.size());
    }
    template <class T> void Many(const Array<T>& array, std::uint64_t) { Put(array.data, array.size() * sizeof(T)); }
    template <class T, class... M> void Rows(const Array<T>& array, std::uint64_t, M T::*... members)
    {
        for (const T& value : array)
            (*this)(value.*members...);
    }
    template <class T, class G> void List(const Array<T>& array, std::uint64_t, std::size_t, G fields)
    {
        for (T value : array) // A copy, because Fields wants to be able to change it.
            fields(*this, value);
    }
    template <class T, class G> void When(bool yes, const T* pointer, G fields)
    {
        if (!yes || !pointer)
            return;
        T value = *pointer;
        fields(*this, value);
    }
    template <class T, class G> void Maybe(const T* pointer, G fields)
    {
        Flag(pointer ? 1 : 0);
        When(pointer != nullptr, pointer, fields);
    }
    void Type(KeyType type) { (*this)(type); }
    void Refuse(bool, const char*) {}

    void Put(const void* from, std::size_t size)
    {
        if (size == 0)
            return;
        const std::size_t old = bytes.size();
        bytes.resize(old + size);
        std::memcpy(bytes.data() + old, from, size);
    }
};

inline void WriteBlock(Writer& out, const Block* block)
{
    switch (block->kind)
    {
#define SEPTIM_MODELS_X(name, Struct)                                                                                  \
    case Kind::name:                                                                                                   \
    {                                                                                                                  \
        Struct copy = *static_cast<const Struct*>(block);                                                              \
        Fields(out, copy);                                                                                             \
        break;                                                                                                         \
    }
        SEPTIM_MODELS_KINDS(SEPTIM_MODELS_X)
#undef SEPTIM_MODELS_X
    default:
    {
        const UnknownBlock* unknown = static_cast<const UnknownBlock*>(block);
        out.Put(unknown->bytes.data, unknown->bytes.size());
    }
    }
}

// The order of the list of kinds is not kept by the model. The game's files list them as they come, and so does this.
inline std::vector<std::uint8_t> WriteBack(const Model& model)
{
    Writer out;
    const std::uint32_t v = out.version = model.version;
    out.userVersion = model.userVersion;
    out.userVersion2 = model.userVersion2;
    const bool old = v <= Version(4, 2, 2, 0);
    out.Put(model.headLine.data(), model.headLine.size());
    out(std::uint8_t{'\n'}, v);
    if (v >= Version(20, 0, 0, 4))
        out(std::uint8_t{1});
    if (v >= Version(10, 1, 0, 0))
        out(model.userVersion);
    out(model.blocks.count);
    if (model.userVersion >= 10)
        out(model.userVersion2);
    if (v == Version(10, 0, 1, 2))
        out(model.raw1);
    if (v == Version(10, 0, 1, 2) || model.userVersion >= 10)
    {
        for (Text maker : model.madeBy)
        {
            out(static_cast<std::uint8_t>(maker.size()));
            out.Put(maker.data(), maker.size());
        }
    }
    const auto nameOf = [](const Block* block)
    { return block->kind == Kind::Unknown ? static_cast<const UnknownBlock*>(block)->kindName : NameOf(block->kind); };
    if (!old)
    {
        std::vector<Text> names;
        std::vector<std::uint16_t> types;
        for (const Block* block : model.blocks)
        {
            const Text name = nameOf(block);
            const auto found = std::find(names.begin(), names.end(), name);
            types.push_back(static_cast<std::uint16_t>(found - names.begin()));
            if (found == names.end())
                names.push_back(name);
        }
        out(static_cast<std::uint16_t>(names.size()));
        for (Text name : names)
            out.String(name);
        out.Put(types.data(), types.size() * sizeof(std::uint16_t));
        out(model.raw2);
    }
    for (const Block* block : model.blocks)
    {
        if (old)
            out.String(nameOf(block));
        else if (v <= Version(10, 1, 0, 106) && !ZeroIsLater(v, block->kind))
            out(std::uint32_t{0});
        WriteBlock(out, block);
    }
    out(model.roots.count);
    out.Put(model.roots.data, model.roots.size() * sizeof(Link));
    out.Put(model.rest.data, model.rest.size());
    return std::move(out.bytes);
}

} // namespace septim::models

#endif
