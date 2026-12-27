// Damaged .esm files.
#include "../../records/tests/Made.h"
#include "Reader.h"
#include "septim/records/Records.h"

#include <cmath>

namespace damage
{
namespace
{
using namespace septim;

std::vector<Good> Files() { return {{"small.esm", maderecords::Small()}}; }

void Try(const std::string&, const std::uint8_t* bytes, std::size_t size, Chance&, Answer& answer)
{
    std::string error;
    const auto file = records::Records::Open(files::InMemory(bytes, size), error);
    answer.Said(file != nullptr, error);
    if (file == nullptr)
        return;
    for (const records::RoomPlace& place : file->Rooms())
    {
        records::Room room;
        const bool good = file->ReadRoom(place, room, error);
        if (good != error.empty())
            answer.Wrong("a room without things and without a reason, or with both");
        for (const records::Thing& thing : room.things)
        {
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
