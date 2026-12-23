// Movie files through FFmpeg. This is in the library septim_movie_ffmpeg; the rest of the part does without FFmpeg.
#ifndef SEPTIM_MOVIE_OPEN_FILE_H
#define SEPTIM_MOVIE_OPEN_FILE_H

#include "septim/movie/Source.h"

#include <filesystem>
#include <memory>
#include <string>

namespace septim::movie
{
// Opens a file for Movie::Open. The result is empty when it cannot be played, and `error` says why.
// FFmpeg writes its own messages through av_log; how much of that is seen is up to the program.
std::unique_ptr<Source> OpenFile(const std::filesystem::path& file, std::string& error);
} // namespace septim::movie

#endif
