// Reads the game's model and animation files (.nif and .kf): bytes in, plain data out. Nothing is drawn or played here.
//
//     std::string error;
//     std::unique_ptr<const Model> model = ReadModel(bytes, size, error);
//     if (!model)
//         Log(error); // "block 12 (NiNode), byte 3456: the file ends too early"
//     else if (const Node* root = model->Get<Node>(model->roots[0]))
//         for (LinkTo<Placed> child : root->children)
//             if (const Shape* shape = model->Get<Shape>(child))
//                 Draw(model->Get(shape->data));
//
// The bytes can be thrown away afterwards. There is no shared state: each thread can read files of its own, and any
// number of threads can look at a finished model.
#ifndef SEPTIM_MODELS_MODEL_H
#define SEPTIM_MODELS_MODEL_H

#include "septim/models/Blocks.h"
#include "septim/models/Kinds.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace septim::models
{

// The version of a file, such as 20.0.0.5, as the file has it.
constexpr std::uint32_t Version(unsigned a, unsigned b, unsigned c, unsigned d)
{
    return a << 24 | b << 16 | c << 8 | d;
}

class Memory;

struct Model
{
    std::uint32_t version = 0, userVersion = 0, userVersion2 = 0;
    Text headLine;
    Text madeBy[3];
    std::uint32_t raw1 = 0, raw2 = 0;

    // In the order of the file; a Link is a place in this list. None of them is null.
    Array<const Block*> blocks;
    Array<Link> roots;
    // What stands after the end. Eight files of the game have this: a longer, older file was not cut off.
    Array<std::uint8_t> rest;

    // The block, if the link leads to one with the contents T or more: Get<Placed> also finds a Node. Null otherwise.
    template <class T> const T* Get(Link link) const;
    // The same with what belongs there: Get(shape->data) is a ShapeData, whatever kind of shape it is.
    template <class T> const T* Get(LinkTo<T> link) const { return Get<T>(static_cast<Link>(link)); }

    // Blocks of kinds that this part does not know. Always 0 without ReadSettings::guess.
    std::uint32_t unknown = 0;
    // Something odd about a file that can be used all the same; empty for most.
    Text warning;

    Model();
    ~Model();
    Model(const Model&) = delete;
    Model& operator=(const Model&) = delete;

    std::unique_ptr<Memory> memory; // Of everything that the model points to.
};

struct ReadSettings
{
    // A file with a block of an unknown kind is refused, as the game does: nothing says how long such a block is. With
    // this the reader looks where the next one could begin. README.md says how often that goes right.
    bool guess = false;
};

// Null if the file is wrong, with the place and the reason in error. Never throws.
std::unique_ptr<const Model> ReadModel(const void* bytes, std::size_t size, std::string& error,
                                       const ReadSettings& settings = {});

// The triangles of strips as a list: every second one of a strip has its first two corners exchanged, so that all show
// the same side. Those with two equal corners, which only join parts of a strip, stay in: there are as many as
// triangleCount says. Works for StripsData and for SkinPart.
std::vector<Triangle> TrianglesOf(const Array<std::uint16_t>& lengths, const Array<std::uint16_t>& points);

// The name in the file, such as "NiNode". "Unknown" for Kind::Unknown.
Text NameOf(Kind kind);

// Does a block of this kind hold a T?
template <class T> constexpr bool Holds(Kind kind)
{
    constexpr bool holds[] = {std::is_base_of_v<T, UnknownBlock>,
#define SEPTIM_MODELS_X(name, Struct) std::is_base_of_v<T, Struct>,
                              SEPTIM_MODELS_KINDS(SEPTIM_MODELS_X)
#undef SEPTIM_MODELS_X
    };
    return holds[static_cast<std::size_t>(kind)];
}

template <class T> const T* As(const Block* block)
{
    return block && Holds<T>(block->kind) ? static_cast<const T*>(block) : nullptr;
}

template <class T> const T* Model::Get(Link link) const
{
    // A negative number is far past the end as one without a sign.
    const auto place = static_cast<std::uint32_t>(link.block);
    return place < blocks.count ? As<T>(blocks[place]) : nullptr;
}

} // namespace septim::models

#endif
