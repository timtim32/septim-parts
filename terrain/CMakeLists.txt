# septim_terrain: answers for a point of the ground, plain numbers in and plain numbers out.
add_library(septim_terrain STATIC src/Terrain.cpp src/Around.cpp)
target_include_directories(septim_terrain PUBLIC include)

if(SEPTIM_PARTS_TESTS)
    add_executable(terrain_tests tests/TestTerrain.cpp tests/TestAround.cpp)
    target_link_libraries(terrain_tests PRIVATE septim_terrain septim_test)
    add_test(NAME terrain COMMAND terrain_tests)
endif()
