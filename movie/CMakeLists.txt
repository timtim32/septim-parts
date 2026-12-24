# septim_movie: the clock, the timing and the placement. It needs no FFmpeg.
find_package(Threads REQUIRED)

add_library(septim_movie STATIC src/Colours.cpp src/Movie.cpp src/Place.cpp src/Playback.cpp)
target_include_directories(septim_movie PUBLIC include)
target_compile_features(septim_movie PUBLIC cxx_std_17)
target_link_libraries(septim_movie PUBLIC Threads::Threads)

if(SEPTIM_PARTS_TESTS)
    add_executable(movie_tests tests/TestColours.cpp tests/TestMovie.cpp tests/TestPlace.cpp tests/TestPlayback.cpp)
    target_include_directories(movie_tests PRIVATE src)
    target_link_libraries(movie_tests PRIVATE septim_movie septim_test)
    add_test(NAME movie COMMAND movie_tests)
    set_tests_properties(movie PROPERTIES TIMEOUT 60)
endif()

# septim_movie_ffmpeg: OpenFile(), on FFmpeg 5 or later. FFmpeg stays a library of its own that this links to. A project
# with its own copy defines the target septim_ffmpeg first, or points CMAKE_PREFIX_PATH at it.
option(SEPTIM_MOVIE_FFMPEG "Build the movie decoder, which needs FFmpeg" ON)
if(NOT SEPTIM_MOVIE_FFMPEG)
    return()
endif()

if(NOT TARGET septim_ffmpeg)
    add_library(septim_ffmpeg INTERFACE)
    find_path(SEPTIM_FFMPEG_INCLUDE libavformat/avformat.h REQUIRED)
    target_include_directories(septim_ffmpeg SYSTEM INTERFACE ${SEPTIM_FFMPEG_INCLUDE})
    foreach(name avformat avcodec swscale avutil)
        find_library(SEPTIM_FFMPEG_${name} ${name} REQUIRED)
        target_link_libraries(septim_ffmpeg INTERFACE ${SEPTIM_FFMPEG_${name}})
    endforeach()
endif()

add_library(septim_movie_ffmpeg STATIC src/FfmpegSource.cpp)
target_link_libraries(septim_movie_ffmpeg PUBLIC septim_movie PRIVATE septim_ffmpeg)

option(SEPTIM_MOVIE_TOOL "Build septim_play_movie, which plays files without a window" ${PROJECT_IS_TOP_LEVEL})
if(SEPTIM_MOVIE_TOOL)
    add_executable(septim_play_movie tools/PlayFiles.cpp)
    target_include_directories(septim_play_movie PRIVATE src)
    target_link_libraries(septim_play_movie PRIVATE septim_movie_ffmpeg septim_ffmpeg)
endif()

if(SEPTIM_PARTS_TESTS)
    # The files for the decoder's test are made by FFmpeg's own program while the tests run; none is in the repository.
    find_program(SEPTIM_FFMPEG_PROGRAM ffmpeg REQUIRED)
    set(media ${CMAKE_CURRENT_BINARY_DIR}/media)
    file(MAKE_DIRECTORY ${media})
    # The inputs end by themselves. A limit on the output (-frames:v) ends the sound early in FFmpeg 5.
    set(picture "color=red:size=64x48:rate=2997/100,format=yuv420p,drawbox=y=24:h=24:color=blue:t=fill")
    string(APPEND picture ",trim=end_frame=60")
    set(tone "sine=frequency=441:sample_rate=44100:duration=2")
    set(common -c:v ffv1)
    set(make ${SEPTIM_FFMPEG_PROGRAM} -y -v error -f lavfi -i ${picture})
    set(sound -f lavfi -i ${tone} -c:a pcm_s16le)
    add_test(NAME movie_make_stereo COMMAND ${make} ${sound} -ac 2 ${common} ${media}/stereo.avi)
    add_test(NAME movie_make_mono COMMAND ${make} ${sound} -ac 1 ${common} ${media}/mono.avi)
    add_test(NAME movie_make_ac3 COMMAND ${make} -f lavfi -i ${tone} -c:a ac3 -ac 2 ${common} ${media}/ac3.avi)
    add_test(NAME movie_make_silent COMMAND ${make} ${common} ${media}/silent.avi)
    # From the second second on, everything comes almost four hours later.
    add_test(NAME movie_make_late COMMAND ${SEPTIM_FFMPEG_PROGRAM} -y -v error
             -f lavfi -i "${picture},setpts='N+gte(N,30)*400000'"
             -f lavfi -i "${tone},asetpts='N+gte(N,44100)*600000000'" -c:a pcm_s16le ${common} ${media}/late.mkv)
    add_test(NAME movie_make_wide COMMAND ${SEPTIM_FFMPEG_PROGRAM} -y -v error
             -f lavfi -i "color=red:size=8208x16:rate=30,format=yuv420p,trim=end_frame=2" ${common} ${media}/wide.avi)
    set_tests_properties(movie_make_stereo movie_make_mono movie_make_ac3 movie_make_silent movie_make_late movie_make_wide
                         PROPERTIES FIXTURES_SETUP movie_media)

    add_executable(movie_decoder_tests tests/TestDecoder.cpp)
    target_compile_definitions(movie_decoder_tests PRIVATE SEPTIM_TEST_MEDIA="${media}")
    target_link_libraries(movie_decoder_tests PRIVATE septim_movie_ffmpeg septim_test)
    add_test(NAME movie_decoder COMMAND movie_decoder_tests)
    set_tests_properties(movie_decoder PROPERTIES FIXTURES_REQUIRED movie_media TIMEOUT 60)
endif()
