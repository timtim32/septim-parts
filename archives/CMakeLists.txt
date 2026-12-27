# septim_archives: finds a file in the game's archives and gives its bytes.
add_library(septim_archives STATIC src/Archive.cpp)
target_include_directories(septim_archives PUBLIC include)
target_link_libraries(septim_archives PUBLIC septim_files)

if(SEPTIM_PARTS_TESTS)
    find_package(Threads REQUIRED)
    add_executable(archives_tests tests/TestArchives.cpp)
    target_link_libraries(archives_tests PRIVATE septim_archives septim_test Threads::Threads)
    add_test(NAME archives COMMAND archives_tests)
endif()
