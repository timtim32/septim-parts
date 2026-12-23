# septim_core: points, matrices, turns, placements, colours, balls and planes. Its headers can be read by C++14.
add_library(septim_core STATIC src/Matrix.cpp src/Placement.cpp src/Points.cpp src/Shapes.cpp src/Turn.cpp)
target_include_directories(septim_core PUBLIC include)
set_target_properties(septim_core PROPERTIES CXX_STANDARD 14)

if(PROJECT_IS_TOP_LEVEL)
    add_executable(core_compare tools/CoreCompare.cpp)
    target_link_libraries(core_compare PRIVATE septim_core)
endif()

if(SEPTIM_PARTS_TESTS)
    add_executable(core_tests tests/TestBits.cpp tests/TestCore.cpp)
    target_link_libraries(core_tests PRIVATE septim_core septim_test)
    add_test(NAME core COMMAND core_tests)
endif()
