// files_compare FOLDER: does all steps of the cases of the describing side with the files here. FOLDER holds
// plain_file.csv, plain_file_missing.csv, plain_file_fault.csv and memory_file.csv. Its own files go into a folder that
// it cleans up.
#include "../tests/TempFolder.h"
#include "septim/core/Files.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

using namespace septim::core;

namespace
{
using Row = std::vector<std::string>;

// A quote inside quotes is written twice.
std::vector<Row> ReadRows(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    std::vector<Row> rows;
    Row row(1);
    bool quoted = false;
    for (std::string line; std::getline(file, line);)
    {
        for (std::size_t i = 0; i < line.size(); ++i)
        {
            if (line[i] == '"' && quoted && i + 1 < line.size() && line[i + 1] == '"')
                row.back() += line[i++];
            else if (line[i] == '"')
                quoted = !quoted;
            else if (line[i] == ',' && !quoted)
                row.emplace_back();
            else if (line[i] != '\r')
                row.back() += line[i];
        }
        if (row.size() == 4)
            rows.push_back(row);
        row.assign(1, "");
    }
    return rows;
}

// The text between the quotes, with \xNN turned back.
std::string Unquoted(const std::string& s)
{
    const std::size_t begin = s.find('"') + 1, end = s.rfind('"');
    std::string bytes;
    for (std::size_t i = begin; i < end; ++i)
        if (s.compare(i, 2, "\\x") == 0)
        {
            bytes += static_cast<char>(std::strtol(s.substr(i + 2, 2).c_str(), nullptr, 16));
            i += 3;
        }
        else
            bytes += s[i];
    return bytes;
}

std::string Quoted(const std::string& bytes)
{
    std::string s = "\"";
    for (const char c : bytes)
    {
        char code[8];
        std::snprintf(code, sizeof code, "\\x%02X", static_cast<unsigned>(static_cast<unsigned char>(c)));
        s += c >= ' ' && c <= '~' ? std::string(1, c) : std::string(code);
    }
    return s + "\"";
}

struct Runner
{
    TempFolder folder;
    std::unique_ptr<File> file;
    DiskFile* disk = nullptr; // The same file, when it is one on disk.
    std::string name = "file";

    std::string OnDisk() const { return folder.Has(name.c_str()) ? Quoted(folder.Content(name.c_str())) : "no file"; }
    std::string Holds() const { return disk == nullptr ? std::to_string(file->Size()) : file->Good() ? "good" : "bad"; }

    void Open(const std::string& path, const std::string& way, std::size_t about)
    {
        disk = new DiskFile(path.c_str(), WayOf(way), about);
        file.reset(disk);
    }
    static OpenTo WayOf(const std::string& way)
    {
        return way == "read" ? OpenTo::Read : way == "write" ? OpenTo::Write : OpenTo::Append;
    }

    // False for an action that is not known here.
    bool Do(const std::string& action, std::string& answer, std::string& holds)
    {
        const std::size_t space = action.find(' ');
        const std::string what = action.substr(0, space);
        const std::string rest = space == std::string::npos ? "" : action.substr(space + 1);
        const std::string last = action.substr(action.rfind(' ') + 1);
        const long long n = std::atoll(rest.c_str());
        const auto shown = [](const std::string& memory) { return Quoted(memory.substr(0, 40)); };
        if (action == "on disk")
        {
            std::error_code error;
            std::filesystem::remove(folder.path / name, error);
            if (holds != "no file")
                folder.Put(name.c_str(), Unquoted(holds));
            return true;
        }
        if (what == "open")
            Open(folder.Name(name.c_str()), rest.substr(0, rest.find(' ')), std::strtoul(last.c_str(), nullptr, 10));
        else if (what == "name")
        {
            std::filesystem::create_directory(folder.path / "folder");
            const std::string path = Unquoted(action);
            Open(path.empty() ? "" : folder.Name(path.c_str()), last, 16);
            answer = Holds();
            holds.clear();
            return true;
        }
        else if (what == "can")
        {
            name = Unquoted(action);
            folder.Put("there.bin", "abc");
            std::error_code error;
            std::filesystem::remove(folder.path / "gone.bin", error);
            answer = CanOpen(folder.Name(name.c_str()).c_str(), WayOf(last)) ? "yes" : "no";
            holds = OnDisk();
            return true;
        }
        else if (what == "over")
        {
            over = Unquoted(action);
            disk = nullptr;
            file = std::make_unique<MemoryFile>(over.data(), over.size());
        }
        else if (action == "empty")
        {
            disk = nullptr;
            file = std::make_unique<MemoryFile>();
        }
        else if (what == "size")
            answer = std::to_string(file->Size());
        else if (what == "read" || what == "line")
        {
            std::string memory(static_cast<std::size_t>(n), '.');
            const std::size_t got =
                what == "read" ? file->Read(&memory[0], memory.size()) : file->Line(&memory[0], memory.size());
            answer = std::to_string(got) + " " + shown(memory);
        }
        else if (what == "write" && rest[0] != '"')
        {
            std::string bytes;
            for (long long i = 0; i < n; ++i)
                bytes += static_cast<char>('a' + (Unquoted(action)[0] - 'a' + i) % 26);
            answer = std::to_string(file->Write(bytes.data(), bytes.size()));
        }
        else if (what == "write")
        {
            const std::string bytes = Unquoted(action);
            answer = std::to_string(file->Write(bytes.data(), bytes.size()));
        }
        else if (what == "put")
            answer = std::to_string(file->PutText(Unquoted(action).c_str()));
        else if (what == "go" && disk != nullptr)
            disk->Go(n, last == "start" ? From::Start : last == "here" ? From::Here : From::End);
        else if (what == "close" && disk != nullptr)
        {
            disk->Close();
            holds = OnDisk();
            return true;
        }
        else
            return false;
        holds = Holds();
        return true;
    }

    std::string over;
};

// Where FILES.md asks for something else than the present program does.
bool Choose(const std::string& file, Row& row)
{
    if (file == "plain_file_fault" && row[1] == "close" && row[3] != "\"abcdXY\"")
        row[3] = "\"abcdXY\"";
    else if (row[1] == "name \"folder\" read" || row[1] == "name \"\" read")
        row[2] = "bad"; // And the read that follows says so too, see below.
    else if (row[1].compare(0, 5, "can \"") == 0 && row[1].find(" to read") == std::string::npos)
        row[3] = row[1].find("there") != std::string::npos ? "\"abc\"" : "no file";
    else
        return false;
    return true;
}
} // namespace

int main(int count, char** arguments)
{
    if (count != 2)
    {
        std::printf("files_compare FOLDER\n");
        return 2;
    }
    int wrong = 0;
    for (const char* const file : {"plain_file", "plain_file_missing", "plain_file_fault", "memory_file"})
    {
        std::vector<Row> rows = ReadRows(std::string(arguments[1]) + "/" + file + ".csv");
        if (!rows.empty())
            rows.erase(rows.begin());
        int bad = 0, chosen = 0, cases = 0;
        bool other = false; // This case was chosen otherwise, so the lines after it hold "bad" too.
        std::string now;
        std::unique_ptr<Runner> runner;
        for (Row& row : rows)
        {
            if (row[0] != now)
            {
                now = row[0];
                ++cases;
                other = false;
                runner = std::make_unique<Runner>();
            }
            if (Choose(file, row))
            {
                ++chosen;
                other = row[2] == "bad";
            }
            else if (other && row[3] == "good")
                row[3] = "bad";
            std::string answer, holds = row[3];
            const bool known = runner->Do(row[1], answer, holds);
            if (known && answer == row[2] && holds == row[3])
                continue;
            ++bad;
            std::printf("  %s case %s, %s: %s and %s, not %s and %s\n", file, row[0].c_str(), row[1].c_str(),
                        known ? answer.c_str() : "not known", holds.c_str(), row[2].c_str(), row[3].c_str());
        }
        if (rows.empty())
            ++bad;
        wrong += bad;
        std::printf("%-20s %3d cases, %4d steps, %d wrong; %d where FILES.md asks for something else\n", file, cases,
                    static_cast<int>(rows.size()), bad, chosen);
    }
    return wrong != 0 ? 1 : 0;
}
