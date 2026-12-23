# septim_movie: the clock, the timing and the placement. It needs no FFmpeg.
find_package(Threads REQUIRED)

add_library(septim_movie STATIC src/Movie.cpp src/Place.cpp src/Playback.cpp)
target_include_directories(septim_movie PUBLIC include)
target_compile_features(septim_movie PUBLIC cxx_std_17)
target_link_libraries(septim_movie PUBLIC Threads::Threads)

if(SEPTIM_PARTS_TESTS)
    add_executable(movie_tests tests/TestMovie.cpp tests/TestPlace.cpp tests/TestPlayback.cpp)
    target_include_directories(movie_tests PRIVATE src)
    target_link_libraries(movie_tests PRIVATE septim_movie septim_test)
    add_test(NAME movie COMMAND movie_tests)
    set_tests_properties(movie PROPERTIES TIMEOUT 60)
endif()
