// A new folder for the files of one test, gone with everything in it when the test ends.
#ifndef SEPTIM_CORE_TEMP_FOLDER_H
#define SEPTIM_CORE_TEMP_FOLDER_H

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>

class TempFolder
{
public:
    TempFolder()
    {
        std::random_device random;
        std::error_code error;
        for (int i = 0; i < 100; ++i)
        {
            path = std::filesystem::temp_directory_path() / ("septim-files-" + std::to_string(random()));
            if (std::filesystem::create_directory(path, error))
                return;
        }
        std::abort(); // Without a folder nothing here can be tried.
    }
    TempFolder(const TempFolder&) = delete;
    TempFolder& operator=(const TempFolder&) = delete;
    ~TempFolder()
    {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }

    // The name of a file in it, in UTF-8.
    std::string Name(const char* file) const { return (path / std::filesystem::u8path(file)).u8string(); }
    bool Has(const char* file) const { return std::filesystem::exists(path / std::filesystem::u8path(file)); }

    // What is on disk, by the standard library and not by the part.
    std::string Content(const char* file) const
    {
        std::ifstream in(path / std::filesystem::u8path(file), std::ios::binary);
        return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }
    void Put(const char* file, const std::string& content) const
    {
        std::ofstream(path / std::filesystem::u8path(file), std::ios::binary) << content;
    }

    std::filesystem::path path;
};

#endif
