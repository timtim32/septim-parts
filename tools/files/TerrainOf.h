// Fills what the part `terrain` wants with what the part `records` read. Neither knows the other.
#ifndef SEPTIM_TOOLS_FILES_TERRAINOF_H
#define SEPTIM_TOOLS_FILES_TERRAINOF_H

#include "septim/records/Kinds.h"
#include "septim/records/Records.h"
#include "septim/terrain/Terrain.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace septim
{
// The kinds of ground of a game, all read beforehand, so that several threads can ask.
class GroundKinds
{
public:
    // What is damaged goes into `faults`, and is the default ground.
    explicit GroundKinds(const records::Records& game, std::vector<std::string>& faults)
    {
        // Number 0: earth. [code]
        kinds[0] = {NumberOf("Default.dds"), 2, 0};
        for (const records::Id id : game.OfKind(records::Letters("LTEX")))
        {
            records::GroundKind kind;
            std::string error;
            if (records::Read(game, id, kind, error))
                kinds[id] = {NumberOf(kind.picture.empty() ? "Default.dds" : kind.picture), kind.material, id};
            else
                faults.push_back(error);
        }
    }

    // One that is not there is the default ground.
    terrain::Kind Of(records::Id id) const
    {
        const auto found = kinds.find(id);
        return (found == kinds.end() ? kinds.find(0) : found)->second;
    }
    // By Kind::picture: below "textures\landscape\", in small letters.
    const std::vector<std::string>& Pictures() const { return pictures; }

private:
    std::uint32_t NumberOf(std::string name)
    {
        std::transform(name.begin(), name.end(), name.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        const auto found = std::find(pictures.begin(), pictures.end(), name);
        if (found == pictures.end())
            pictures.push_back(std::move(name));
        else
            return static_cast<std::uint32_t>(found - pictures.begin());
        return static_cast<std::uint32_t>(pictures.size() - 1);
    }

    std::unordered_map<records::Id, terrain::Kind> kinds;
    std::vector<std::string> pictures;
};

// `water` is the height that the cell itself has.
inline terrain::Cell TerrainOf(const records::Land& land, float water, const GroundKinds& kinds)
{
    terrain::Cell cell;
    if (!land.flat)
        cell.heights = land.heights;
    cell.water = water;
    for (std::size_t i = 0; i < cell.quarters.size(); ++i)
    {
        cell.quarters[i].lowest = kinds.Of(land.parts[i].ground);
        for (const records::Land::Layer& layer : land.parts[i].layers)
            cell.quarters[i].layers.push_back({kinds.Of(layer.ground), layer.shares});
    }
    terrain::Prepare(cell);
    return cell;
}

// The ground at a place in a world, with all rules: a world inside another one stands on the ground of the outer one,
// but has its own height of water; and where nothing is, it is flat. False when something is damaged.
inline bool ReadTerrain(const records::Records& game, const GroundKinds& kinds, records::Id world, std::int32_t x,
                        std::int32_t y, terrain::Cell& cell, records::Land& land, std::string& error)
{
    float water = 0;
    if (const records::RoomPlace* const place = game.RoomAt(world, x, y))
    {
        records::Room room;
        if (!game.ReadRoom(place->id, room, error))
            return false;
        water = room.waterHeight;
    }
    records::Id id = 0;
    land = records::Land();
    if (!game.FindLand(world, x, y, id, error) || !records::Read(game, id, land, error))
        return false;
    cell = TerrainOf(land, water, kinds);
    return true;
}
} // namespace septim

#endif
