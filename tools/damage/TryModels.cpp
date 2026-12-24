// Damaged .nif files.
#include "../../models/tests/Made.h"
#include "Reader.h"

namespace damage
{
namespace
{
using namespace septim::models;

// A node and one block of a kind: small, so that most damage hits something that matters.
Bytes Small(const made::FileVersion& v, Kind kind)
{
    made::Dice dice{static_cast<std::uint64_t>(kind)};
    Model model;
    model.memory = std::make_unique<Memory>(1 << 12, std::size_t{1} << 24);
    model.version = v.version;
    model.userVersion = v.user;
    model.userVersion2 = v.user2;
    model.headLine = "Gamebryo File Format, Version made up";
    const Block* blocks[] = {made::MakeKind(Kind::NiNode, dice, *model.memory, model, {}),
                             made::MakeKind(kind, dice, *model.memory, model, {})};
    model.blocks = {blocks, 2};
    const Link root{0};
    model.roots = {&root, 1};
    return WriteBack(model);
}

std::vector<Good> Files()
{
    std::vector<Good> files;
    for (const made::FileVersion& v : made::VERSIONS)
    {
        const std::string version = std::to_string(v.version >> 24) + "." + std::to_string(v.version >> 16 & 255) +
                                    "." + std::to_string(v.version >> 8 & 255) + "." + std::to_string(v.version & 255) +
                                    " (" + std::to_string(v.user) + ", " + std::to_string(v.user2) + ")";
        files.push_back({"every kind, " + version, made::EveryKind(v, 1)});
        // Each kind in some of the versions.
        for (std::size_t kind = 1 + files.size() % 3; kind < static_cast<std::size_t>(Kind::Count); kind += 3)
            files.push_back(
                {std::string(NameOf(static_cast<Kind>(kind))) + ", " + version, Small(v, static_cast<Kind>(kind))});
    }
    return files;
}

void Try(const std::string&, const std::uint8_t* bytes, std::size_t size, Chance& chance, Answer& answer)
{
    ReadSettings settings;
    settings.guess = chance.OneIn(4);
    std::string error;
    const std::unique_ptr<const Model> model = ReadModel(bytes, size, error, settings);
    answer.Said(model != nullptr, error);
    if (!model)
        return;
    // This looks at every number of every block.
    if (WriteBack(*model).size() > size + model->blocks.size() * 64 + 1000)
        answer.Wrong("it became larger");
    for (const Block* block : model->blocks)
        if (const auto* strips = As<StripsData>(block))
        {
            std::size_t points = 0;
            for (const std::uint16_t length : strips->lengths)
                points += length;
            const std::vector<Triangle> triangles = TrianglesOf(strips->lengths, strips->points);
            if (triangles.size() > points)
                answer.Wrong("more triangles than points");
        }
}
} // namespace

// The part promises 16 times the size of the file. A small file has a first piece of memory for itself.
const Reader MODELS{"models", std::size_t{1} << 21, 16, Files, Try};
} // namespace damage
