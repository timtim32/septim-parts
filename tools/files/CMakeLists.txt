# game_files: tries the archives and records parts on the files of a game you own. compare.py holds its answers against a
# reader of its own. Not a test: those need no game.
find_package(Threads REQUIRED)
add_executable(game_files GameFiles.cpp)
target_link_libraries(game_files PRIVATE septim_archives septim_core septim_records septim_state Threads::Threads)

# moving_files: tries moving-models on every model and animation in such archives.
add_executable(moving_files MovingFiles.cpp)
target_link_libraries(moving_files PRIVATE septim_archives septim_core septim_moving_models Threads::Threads)

# weather_files: tries weather, and the weathers of records, on such a game.
add_executable(weather_files WeatherFiles.cpp)
target_link_libraries(weather_files PRIVATE septim_core septim_records septim_weather Threads::Threads)

# person_files: works out the persons of such a game by their level, with rules.
add_executable(person_files PersonFiles.cpp)
target_link_libraries(person_files PRIVATE septim_core septim_records septim_rules Threads::Threads)

# terrain_files: tries terrain on the ground of such a game.
add_executable(terrain_files TerrainFiles.cpp)
target_link_libraries(terrain_files PRIVATE septim_core septim_records septim_terrain Threads::Threads)

if(SEPTIM_PARTS_TESTS)
    add_executable(from_records_tests TestFromRecords.cpp)
    target_link_libraries(from_records_tests PRIVATE septim_records septim_state septim_test)
    add_test(NAME from_records COMMAND from_records_tests)
endif()
