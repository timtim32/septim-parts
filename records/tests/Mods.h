// Several small files at once, as a player has them.
#ifndef SEPTIM_RECORDS_TESTS_MODS_H
#define SEPTIM_RECORDS_TESTS_MODS_H

#include "Check.h"
#include "Made.h"
#include "septim/records/Kinds.h"

namespace mods
{
using namespace septim;
using namespace septim::records;
using namespace maderecords;

constexpr const char* G = "Oblivion.esm";

// A plug-in on the main file, or on what is named.
inline Bytes PlugIn(const std::vector<Bytes>& groups, const std::vector<std::string>& buildsOn = {G},
                    std::uint32_t promised = 0)
{
    std::vector<Bytes> all{HeadOf(promised, buildsOn, 0)};
    all.insert(all.end(), groups.begin(), groups.end());
    return Join(all);
}

struct File
{
    std::string name;
    std::int64_t written;
    Bytes bytes;
};

// The files of a player, and what is in them. All are on, unless `on` says which.
class Player
{
public:
    explicit Player(std::vector<File> made, std::vector<std::string> on = {}, const std::vector<Setting>& known = {})
        : folder(std::move(made))
    {
        std::vector<DataFile> all;
        const bool everything = on.empty();
        for (const File& file : folder)
        {
            all.push_back({file.name, file.written, files::InMemory(file.bytes.data(), file.bytes.size())});
            if (everything)
                on.push_back(file.name);
        }
        if (FindOrder(all, on, order, error))
            records = Records::Open(order.files, known, error);
    }
    const Records* operator->() const { return records.get(); }
    const Records& operator*() const { return *records; }
    bool Good() const { return records != nullptr; }

    // "G A B": which files have a form, each by its first letter.
    std::string FilesOf(Id id) const
    {
        std::string text;
        for (const std::uint8_t file : records->FilesOf(id))
            text += (text.empty() ? "" : " ") + Short(records->Files()[file].name);
        return text;
    }
    std::string Order() const
    {
        std::string text;
        for (const DataFile& file : order.files)
            text += (text.empty() ? "" : " ") + Short(file.name);
        return text;
    }
    static std::string Short(const std::string& name) { return name == G ? "G" : name.substr(0, name.find('.')); }

    // Of a global number; -1 when there is none.
    float Value(Id id) const
    {
        Global global;
        std::string why;
        return Read(*records, id, global, why) ? global.value : -1;
    }
    std::uint32_t Flags(Id id) const
    {
        const auto form = records->Find(id);
        return form ? form->flags : 0xFFFFFFFF;
    }
    Room In(Id id) const
    {
        Room room;
        std::string why;
        CHECK(records->ReadRoom(id, room, why));
        CHECK_EQ(why, "");
        return room;
    }

    septim::records::Order order;
    std::string error;

private:
    std::vector<File> folder;
    std::unique_ptr<const Records> records;
};

inline Bytes Glob(std::uint32_t id, const std::string& name, float value, std::uint32_t flags = 0)
{
    return Record("GLOB", id, Join({Field("EDID", name), Field("FNAM", Bytes{'s'}), Field("FLTV", Numbers(value))}),
                  flags);
}
inline Bytes Globs(const std::vector<Bytes>& records) { return Top("GLOB", records); }
inline Bytes Ref(std::uint32_t id, std::uint32_t base, float x, const Bytes& more = {}, std::uint32_t flags = 0)
{
    return Record("REFR", id, Join({Field("NAME", Numbers(base)), more, At(x, 0, 0)}), flags);
}
inline Bytes Follows(std::uint32_t other, std::uint32_t how) { return Field("XESP", Numbers(other, how)); }
inline Bytes Room1(std::uint32_t id, const std::string& name, const Bytes& more = {})
{
    return Record("CELL", id, Join({Field("EDID", name), Field("DATA", Bytes{3}), more}));
}
} // namespace mods

#endif
