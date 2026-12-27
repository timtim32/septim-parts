#include "septim/records/LoadOrder.h"

#include "Table.h"

#include <cmath>
#include <functional>

namespace septim::records
{
namespace
{
constexpr float LATEST_VERSION = 1.0f;
constexpr std::uint32_t MASTER = 0x1; // Flag of the head.

bool EndsIn(const std::string& small, std::string_view ending)
{
    return small.size() > ending.size() && small.compare(small.size() - ending.size(), ending.size(), ending) == 0;
}
} // namespace

std::vector<std::string> NamesIn(std::string_view text)
{
    std::vector<std::string> names;
    while (!text.empty())
    {
        const std::size_t end = std::min(text.find('\n'), text.size());
        std::string_view line = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        const auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\r'; };
        while (!line.empty() && blank(line.front()))
            line.remove_prefix(1);
        while (!line.empty() && blank(line.back()))
            line.remove_suffix(1);
        if (!line.empty() && line.front() != '#')
            names.emplace_back(line);
    }
    return names;
}

bool ReadHead(const files::Source& source, FileHead& head, std::string& error)
{
    head = FileHead();
    if (source.size == 0)
        return Fail(error, 0, "the file is empty");
    if (source.size > 0xFFFFFFFF)
        return Fail(error, 0, "larger than 4 GB, which no place in such a file can say");
    Window window(source, 4096);
    const std::uint8_t* const bytes = window.At(0, HEAD);
    if (bytes == nullptr)
        return Fail(error, 0, "too few bytes for a record");
    const Head record = HeadAt(bytes, 0);
    if (record.kind != Letters("TES4"))
        return Fail(error, 0, "the file does not begin with its head");
    if (record.size > source.size - HEAD)
        return Fail(error, 0, "the head is longer than the file");
    head.master = (record.flags & MASTER) != 0;
    Fields fields;
    if (!fields.Open(window, record, error))
        return false;
    Field field;
    while (fields.Next(field))
        if (field.kind == Letters("HEDR") && field.size == 12)
        {
            head.version = files::F32(field.bytes);
            head.promised = files::U32(field.bytes + 4);
        }
        else if (field.kind == Letters("MAST"))
            head.buildsOn.push_back(TextOf(field));
    return fields.Good() || Fail(error, 0, FIELDS_DAMAGED);
}

bool FindOrder(const std::vector<DataFile>& folder, const std::vector<std::string>& wanted, Order& order,
               std::string& error) noexcept
{
    struct Seen
    {
        const DataFile* file;
        std::string small;
        FileHead head;
        bool on = false, placed = false;
    };
    const auto work = [&]
    {
        order = Order();
        std::vector<Seen> all;
        for (const DataFile& file : folder)
        {
            std::string small = SmallLetters(file.name);
            if (file.source.size != 0 && (EndsIn(small, ".esm") || EndsIn(small, ".esp")))
                all.push_back({&file, std::move(small), {}});
        }
        // The oldest first. With the same time the names run backwards.
        std::stable_sort(all.begin(), all.end(),
                         [](const Seen& a, const Seen& b) {
                             return a.file->written != b.file->written ? a.file->written < b.file->written
                                                                       : a.small > b.small;
                         });
        const auto find = [&all](const std::string& name)
        {
            const std::string small = SmallLetters(name);
            const auto found =
                std::find_if(all.begin(), all.end(), [&small](const Seen& one) { return one.small == small; });
            return found != all.end() ? &*found : nullptr;
        };

        std::vector<Seen*> next;
        // False when the head cannot be read.
        const auto switchOn = [&](Seen& one)
        {
            if (one.on)
                return true;
            if (!ReadHead(one.file->source, one.head, error))
            {
                error = one.file->name + ", " + error;
                return false;
            }
            if (!(one.head.version <= LATEST_VERSION))
            {
                order.messages.push_back(one.file->name + " is made for a later version of the game and stays off");
                return true;
            }
            one.on = true;
            next.push_back(&one);
            return true;
        };
        for (const std::string& name : wanted)
            if (Seen* const one = find(name))
                if (!switchOn(*one))
                    return false;
        if (next.empty())
            if (Seen* const main = find(MAIN_FILE))
                if (!switchOn(*main))
                    return false;
        for (std::size_t i = 0; i < next.size(); ++i)
            for (const std::string& name : next[i]->head.buildsOn)
            {
                Seen* const one = find(name);
                if (one != nullptr && !switchOn(*one))
                    return false;
                if (one == nullptr || !one->on)
                {
                    error = next[i]->file->name + " builds on " + name +
                            (one == nullptr ? ", which is not there" : ", which stays off");
                    return false;
                }
            }
        if (next.empty())
        {
            error = std::string("no file is on, and there is no ") + MAIN_FILE;
            return false;
        }
        if (next.size() > MOST_FILES)
        {
            error = "more than " + std::to_string(MOST_FILES) + " files are on";
            return false;
        }

        // A master comes behind the masters that it needs. Not deeper than there are files, as each is placed once.
        const std::function<void(Seen&)> place = [&](Seen& one)
        {
            if (!one.on || one.placed)
                return;
            one.placed = true;
            if (one.head.master)
                for (const std::string& name : one.head.buildsOn)
                    if (Seen* const needed = find(name); needed->head.master)
                        place(*needed);
            order.files.push_back(*one.file);
        };
        for (const bool master : {true, false})
            for (Seen& one : all)
                if (one.head.master == master)
                    place(one);
        return true;
    };
    return Guarded(error, work);
}
} // namespace septim::records
