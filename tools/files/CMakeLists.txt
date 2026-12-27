# game_files: tries the archives and records parts on the files of a game you own. compare.py holds its answers against a
# reader of its own. Not a test: those need no game.
find_package(Threads REQUIRED)
add_executable(game_files GameFiles.cpp)
target_link_libraries(game_files PRIVATE septim_archives septim_core septim_records septim_state Threads::Threads)

if(SEPTIM_PARTS_TESTS)
    add_executable(from_records_tests TestFromRecords.cpp)
    target_link_libraries(from_records_tests PRIVATE septim_records septim_state septim_test)
    add_test(NAME from_records COMMAND from_records_tests)
endif()
