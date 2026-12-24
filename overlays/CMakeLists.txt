# septim_overlays: what a program gives to the shaders in shaders/. Its header can be read by C++14.
add_library(septim_overlays INTERFACE)
target_include_directories(septim_overlays INTERFACE include)
target_link_libraries(septim_overlays INTERFACE septim_common)

# Drawing with the shaders, where there is Vulkan and glslc. Without a graphics card the test says that it was skipped.
option(SEPTIM_OVERLAYS_CARD "Test the shaders of overlays on the graphics card, when Vulkan is there" ON)
if(NOT PROJECT_IS_TOP_LEVEL OR NOT SEPTIM_OVERLAYS_CARD OR NOT SEPTIM_PARTS_TESTS)
    return()
endif()
find_package(Vulkan QUIET)
if(NOT Vulkan_FOUND OR NOT Vulkan_GLSLC_EXECUTABLE)
    message(STATUS "Overlays: no Vulkan or no glslc, so the shaders are not tested")
    return()
endif()

set(from ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
set(compiled ${CMAKE_CURRENT_BINARY_DIR}/compiled)
include(../common/cmake/Shaders.cmake)
shader_vertex(small small 6 "at.x, at.y, tint.x, tint.y, tint.z, tint.w")
shader_compile(${from}/small.frag small.frag)
shader_compile(${from}/small.frag small_holes.frag -DHOLES)
shader_compile(${from}/small.frag opened_small.frag -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/openings)
add_custom_target(overlays_shaders DEPENDS ${outputs})

add_library(overlays_card INTERFACE)
add_dependencies(overlays_card overlays_shaders)
target_compile_definitions(overlays_card INTERFACE OVERLAYS_COMPILED="${compiled}")
target_link_libraries(overlays_card INTERFACE septim_overlays septim_card)

add_executable(overlays_case tools/OverlaysCase.cpp)
target_link_libraries(overlays_case PRIVATE overlays_card)
target_include_directories(overlays_case PRIVATE ../common/tests)

add_executable(overlays_card_tests tests/TestCard.cpp)
target_link_libraries(overlays_card_tests PRIVATE overlays_card septim_test)
target_compile_definitions(overlays_card_tests PRIVATE _CRT_SECURE_NO_WARNINGS) # For getenv with MSVC.
add_test(NAME overlays_card COMMAND overlays_card_tests)
