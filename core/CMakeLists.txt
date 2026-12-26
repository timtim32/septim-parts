# septim_core: points, matrices, turns, placements, colours, balls and planes, sight, camera and rays, lists, files,
# locks and signals. Its headers can be read by C++14.
add_library(septim_core STATIC src/Bones.cpp src/Camera.cpp src/Files.cpp src/Matrix.cpp src/Placement.cpp src/Points.cpp src/Shapes.cpp
            src/Sleep.cpp src/Threads.cpp src/Turn.cpp)
target_include_directories(septim_core PUBLIC include)
set_target_properties(septim_core PROPERTIES CXX_STANDARD 14)
if(WIN32)
    target_link_libraries(septim_core PRIVATE synchronization) # To sleep on an address.
endif()

if(PROJECT_IS_TOP_LEVEL OR SEPTIM_PARTS_TESTS)
    find_package(Threads REQUIRED)
endif()

if(PROJECT_IS_TOP_LEVEL)
    add_executable(bones_time tools/BonesTime.cpp)
    target_link_libraries(bones_time PRIVATE septim_core)

    add_executable(core_compare tools/CoreCompare.cpp)
    target_link_libraries(core_compare PRIVATE septim_core)

    add_executable(files_compare tools/FilesCompare.cpp)
    target_link_libraries(files_compare PRIVATE septim_core)

    add_executable(files_time tools/FilesTime.cpp)
    target_link_libraries(files_time PRIVATE septim_core Threads::Threads)

    add_executable(lists_compare tools/ListsCompare.cpp)
    target_link_libraries(lists_compare PRIVATE septim_core)

    add_executable(lists_time tools/ListsTime.cpp)
    target_link_libraries(lists_time PRIVATE septim_core)

    add_executable(sight_time tools/SightTime.cpp)
    target_link_libraries(sight_time PRIVATE septim_core)

    add_executable(threads_time tools/ThreadsTime.cpp)
    target_link_libraries(threads_time PRIVATE septim_core Threads::Threads)

    add_executable(threads_trials tools/ThreadsTrials.cpp)
    target_link_libraries(threads_trials PRIVATE septim_core Threads::Threads)
endif()

if(SEPTIM_PARTS_TESTS)
    add_executable(core_tests tests/TestBits.cpp tests/TestBones.cpp tests/TestCore.cpp tests/TestFiles.cpp tests/TestLists.cpp
                   tests/TestSight.cpp tests/TestTables.cpp tests/TestThreads.cpp)
    target_link_libraries(core_tests PRIVATE septim_core septim_common septim_test Threads::Threads)
    add_test(NAME core COMMAND core_tests)
endif()
