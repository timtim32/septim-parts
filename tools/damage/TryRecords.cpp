// Damaged .esm files.
#include "../../records/tests/Made.h"
#include "Reader.h"
#include "septim/records/Kinds.h"
#include "septim/records/Records.h"

#include <cmath>

namespace damage
{
namespace
{
using namespace septim;

std::vector<Good> Files()
{
    return {{"small.esm", maderecords::Small()},
            {"change.esp", maderecords::Change()},
            {"outside.esm", maderecords::Outside()},
            {"kinds.esm", maderecords::Kinds()}};
}

template <class Form> void TryAs(const records::Records& game, Answer& answer)
{
    std::string error;
    Form form;
    const records::Kind kinds[] = {records::Letters("GLOB"), records::Letters("RACE"), records::Letters("CLAS"),
                                   records::Letters("SKIL"), records::Letters("BSGN"), records::Letters("LTEX"),
                                   records::Letters("LAND"), records::Letters("WATR"), records::Letters("WRLD"),
                                   records::Letters("CONT")};
    for (const records::Kind kind : kinds)
        for (const records::Id id : game.OfKind(kind))
        {
            const bool good = records::Read(game, id, form, error);
            if (good != error.empty())
                answer.Wrong("a form without a reason, or with both");
        }
}

void Try(const std::string& name, const std::uint8_t* bytes, std::size_t size, Chance&, Answer& answer)
{
    // The plug-in lies over a good file.
    static const maderecords::Bytes under = maderecords::Small();
    std::vector<records::DataFile> folder{{name, 1, files::InMemory(bytes, size)}};
    if (name == "change.esp")
        folder.push_back({"Small.esm", 0, files::InMemory(under.data(), under.size())});
    records::Order order;
    std::string error;
    std::unique_ptr<const records::Records> file;
    if (records::FindOrder(folder, {name}, order, error))
        file = records::Records::Open(order.files, {}, error);
    answer.Said(file != nullptr, error);
    if (file == nullptr)
        return;
    TryAs<records::Global>(*file, answer);
    TryAs<records::Race>(*file, answer);
    TryAs<records::Class>(*file, answer);
    TryAs<records::Skill>(*file, answer);
    TryAs<records::BirthSign>(*file, answer);
    TryAs<records::GroundKind>(*file, answer);
    TryAs<records::Water>(*file, answer);
    TryAs<records::World>(*file, answer);
    TryAs<records::Contents>(*file, answer);
    for (const records::RoomPlace& place : file->Rooms())
    {
        records::Id ground = 0;
        records::Land land;
        const bool searched = file->FindLand(place.world, place.x, place.y, ground, error);
        if (searched != error.empty())
            answer.Wrong("no ground and no reason, or both");
        if (records::Read(*file, ground, land, error))
            for (const float height : land.heights)
                if (!std::isfinite(height))
                    answer.Wrong("a height that is not finite");
        records::Room room;
        const bool good = file->ReadRoom(place.id, room, error);
        if (good != error.empty())
            answer.Wrong("a room without things and without a reason, or with both");
        for (const records::Thing& thing : room.things)
        {
            records::Thing alone;
            if (!file->ReadThing(thing.id, alone, error) || alone.place != thing.place || alone.off != thing.off)
                answer.Wrong("a thing that is another one when it is asked for by its number");
            for (const float value : {thing.place[0], thing.place[1], thing.place[2], thing.turn[0], thing.turn[1],
                                      thing.turn[2], thing.size})
                if (!std::isfinite(value))
                    answer.Wrong("a thing whose place is not finite");
            records::Base base;
            const bool known = file->ReadBase(thing.base, base, error);
            if (known != error.empty())
                answer.Wrong("a base without a record and without a reason, or with both");
            if (base.lamp && !(std::isfinite(base.lamp->falloff) && std::isfinite(base.lamp->view) &&
                               std::isfinite(base.lamp->fade)))
                answer.Wrong("a lamp that is not finite");
        }
    }
}
} // namespace

// A window of 256 KB on the file. A packed record can become a thousand times as large.
const Reader RECORDS{"records", 400000, 1100, Files, Try};
} // namespace damage
