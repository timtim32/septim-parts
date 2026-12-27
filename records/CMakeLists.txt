# septim_records: reads the records of the game's data files, laid over each other.
add_library(septim_records STATIC src/Fill.cpp src/FormReader.cpp src/Kinds.cpp src/LoadOrder.cpp src/Records.cpp src/Walk.cpp)
target_include_directories(septim_records PUBLIC include)
target_link_libraries(septim_records PUBLIC septim_files)

if(SEPTIM_PARTS_TESTS)
    find_package(Threads REQUIRED)
    add_executable(records_tests tests/TestKinds.cpp tests/TestMods.cpp tests/TestRecords.cpp)
    target_link_libraries(records_tests PRIVATE septim_records septim_test Threads::Threads)
    add_test(NAME records COMMAND records_tests)
endif()

# Weathers, climates and regions.
target_sources(septim_records PRIVATE src/Weather.cpp)
if(SEPTIM_PARTS_TESTS)
    target_sources(records_tests PRIVATE tests/TestWeather.cpp)
endif()
