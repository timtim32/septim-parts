// Damaged .nif files.
#include "../../models/tests/Made.h"
#include "Reader.h"
#include "septim/models/Skins.h"
#include "septim/moving-models/Moving.h"

#include <cmath>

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

// The tree, the skins and all that moves in a model that was accepted all the same.
void TryMoving(const Model& model, Answer& answer)
{
    using namespace septim;
    moving_models::Report report;
    const auto moving = moving_models::MovingOf(model, report);
    if (!moving)
        return answer.Wrong("no tree");
    const std::vector<TreeNode>& nodes = moving->tree.nodes;
    if (moving->layout.bones.size() != nodes.size() || moving->layout.values.size() != moving->values.size() ||
        (moving->movers ? moving->movers->Count() : 0) != moving->moved.size())
        answer.Wrong("lists of another length");
    std::string error;
    for (std::size_t n = 0; n < nodes.size(); ++n)
    {
        if (nodes[n].above != NO_NODE && nodes[n].above >= n)
            answer.Wrong("a node before the one it hangs on");
        Skin skin;
        const Shape* const shape = As<Shape>(nodes[n].placed);
        if (!shape)
            continue;
        moving_models::SurfaceShapes(model, *shape, report);
        if (!SkinOf(model, *shape, skin, error))
            continue;
        for (const Skin::Piece& piece : skin.pieces)
            if (piece.weights.size() != piece.inMesh.size() * WEIGHTS_WIDTH ||
                piece.boneOf.size() != piece.weights.size())
                answer.Wrong("a skin with corners without weights");
    }
    if (moving->movers)
    {
        animation::Movers movers(moving->movers);
        movers.StartAll();
        for (const double clock : {0.0, 0.7})
            movers.Step(clock);
        if (moving_models::PlacesOf(*moving, nullptr, &movers).size() != nodes.size() ||
            moving_models::SeenOf(*moving, nullptr, &movers).size() != nodes.size())
            answer.Wrong("not a place for each node");
    }
    if (moving->named)
    {
        animation::Thing thing(moving->named);
        thing.Play(moving->named->At(0).Name());
        for (const double clock : {0.0, 0.7})
            thing.Step(clock);
        if (moving_models::PlacesOf(*moving, &thing).size() != nodes.size())
            answer.Wrong("not a place for each node");
    }
    for (const auto& animation : moving_models::AnimationsOf(model, report))
        moving_models::CountMissing(*animation, moving->layout, report);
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
    TryMoving(*model, answer);
}
} // namespace

// The part promises 16 times the size of the file. A small file has a first piece of memory for itself.
const Reader MODELS{"models", std::size_t{1} << 20, 16, Files, Try};
} // namespace damage
