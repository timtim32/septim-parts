# damaged: what the readers of the parts do with files that are damaged. See README.md.
find_package(Threads REQUIRED)

set(parts ${PROJECT_SOURCE_DIR})
add_executable(damaged CountMemory.cpp Damage.cpp Main.cpp TryAnimation.cpp TryArchives.cpp TryFaces.cpp TryModels.cpp TryPictures.cpp
               TryRecords.cpp TryTrees.cpp)
target_link_libraries(damaged PRIVATE septim_animation septim_archives septim_faces septim_models septim_moving_models septim_pictures
                      septim_records septim_trees Threads::Threads)
# The makers of files in the tests use what is inside their part. Each part has its own Fields.h.
set_source_files_properties(TryModels.cpp PROPERTIES INCLUDE_DIRECTORIES ${parts}/models/src)
set_source_files_properties(TryTrees.cpp PROPERTIES INCLUDE_DIRECTORIES ${parts}/trees/src)
set_source_files_properties(TryFaces.cpp PROPERTIES INCLUDE_DIRECTORIES ${parts}/common/tests)
target_compile_definitions(damaged PRIVATE SEPTIM_FACES_CASES="${parts}/faces/tests/cases/")

# A short run for every check on GitHub, of about ten seconds each with the sanitizers. The numbers are fixed, so that it
# tries the same files everywhere.
function(short_run reader tries)
    add_test(NAME damaged_${reader} COMMAND damaged --tries ${tries} --most 60 ${reader})
    set_tests_properties(damaged_${reader} PROPERTIES TIMEOUT 300)
endfunction()
short_run(models 500000)
short_run(pictures 500000)
short_run(faces 500000)
short_run(animation 50000)
short_run(archives 500000)
short_run(records 200000)
short_run(trees 120000)

if(TARGET septim_movie_ffmpeg)
    target_sources(damaged PRIVATE TryMovie.cpp)
    set_source_files_properties(TryMovie.cpp PROPERTIES INCLUDE_DIRECTORIES ${parts}/movie/src)
    target_link_libraries(damaged PRIVATE septim_movie_ffmpeg septim_ffmpeg)
    target_compile_definitions(damaged PRIVATE SEPTIM_DAMAGE_MOVIE
                               SEPTIM_TEST_MEDIA="$<TARGET_PROPERTY:movie_decoder_tests,BINARY_DIR>/media")
    short_run(movie 200)
    set_tests_properties(damaged_movie PROPERTIES FIXTURES_REQUIRED movie_media)
endif()
