# septim_geometry: rows of vertices out of the lists of a mesh, and pieces of shared buffers.
add_library(septim_geometry STATIC src/Layout.cpp src/Pieces.cpp src/Rows.cpp)
target_include_directories(septim_geometry PUBLIC include)

if(SEPTIM_PARTS_TESTS)
    find_package(Threads REQUIRED)
    add_executable(geometry_tests tests/TestCases.cpp tests/TestPieces.cpp tests/TestRows.cpp)
    target_link_libraries(geometry_tests PRIVATE septim_geometry septim_test Threads::Threads)
    target_compile_definitions(geometry_tests PRIVATE SEPTIM_GEOMETRY_TESTS="${CMAKE_CURRENT_SOURCE_DIR}/tests")
    add_test(NAME geometry COMMAND geometry_tests)
endif()
