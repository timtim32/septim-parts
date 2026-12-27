# septim_records: reads rooms, and what is in them, from the game's main data file.
add_library(septim_records STATIC src/Records.cpp src/Walk.cpp)
target_include_directories(septim_records PUBLIC include)
target_link_libraries(septim_records PUBLIC septim_files)

if(SEPTIM_PARTS_TESTS)
    find_package(Threads REQUIRED)
    add_executable(records_tests tests/TestRecords.cpp)
    target_link_libraries(records_tests PRIVATE septim_records septim_test Threads::Threads)
    add_test(NAME records COMMAND records_tests)
endif()
