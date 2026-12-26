# septim_scene: the tree of things that the game world hangs in. Its headers can be read by C++14.
add_library(septim_scene STATIC src/Copy.cpp src/Find.cpp src/Sight.cpp src/Text.cpp src/Thing.cpp)
target_include_directories(septim_scene PUBLIC include)
target_link_libraries(septim_scene PUBLIC septim_core)
set_target_properties(septim_scene PROPERTIES CXX_STANDARD 14)

if(PROJECT_IS_TOP_LEVEL)
    add_executable(scene_time tools/SceneTime.cpp)
    target_link_libraries(scene_time PRIVATE septim_scene)
endif()

if(SEPTIM_PARTS_TESTS)
    find_package(Threads REQUIRED)
    add_executable(scene_tests tests/CountMemory.cpp tests/TestCopy.cpp tests/TestFind.cpp tests/TestSight.cpp tests/TestThing.cpp)
    target_link_libraries(scene_tests PRIVATE septim_scene septim_test Threads::Threads)
    add_test(NAME scene COMMAND scene_tests)
endif()
