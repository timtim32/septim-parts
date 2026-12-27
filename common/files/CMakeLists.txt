# septim_files: what the parts that read the game's large files share. Where bytes come from, and unpacking them.
add_library(septim_files STATIC src/Unpack.cpp)
target_include_directories(septim_files PUBLIC include)

if(SEPTIM_PARTS_TESTS)
    add_executable(files_tests tests/TestUnpack.cpp)
    target_link_libraries(files_tests PRIVATE septim_files septim_test)
    add_test(NAME files COMMAND files_tests)
endif()
