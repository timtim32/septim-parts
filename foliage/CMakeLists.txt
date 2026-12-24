# septim_foliage: what a program gives to the shaders in shaders/. Its header can be read by C++14.
add_library(septim_foliage STATIC src/Foliage.cpp)
target_include_directories(septim_foliage PUBLIC include)
target_link_libraries(septim_foliage PUBLIC septim_common)
set_target_properties(septim_foliage PROPERTIES CXX_STANDARD 14)

if(SEPTIM_PARTS_TESTS)
    add_executable(foliage_tests tests/TestFoliage.cpp)
    target_link_libraries(foliage_tests PRIVATE septim_foliage septim_test)
    add_test(NAME foliage COMMAND foliage_tests)
endif()

# Drawing with the shaders, where there is Vulkan and glslc. Without a graphics card the test says that it was skipped.
option(SEPTIM_FOLIAGE_CARD "Test the shaders of trunks and leaves on the graphics card, when Vulkan is there" ON)
if(NOT PROJECT_IS_TOP_LEVEL OR NOT SEPTIM_FOLIAGE_CARD OR NOT SEPTIM_PARTS_TESTS)
    return()
endif()
find_package(Vulkan QUIET)
if(NOT Vulkan_FOUND OR NOT Vulkan_GLSLC_EXECUTABLE)
    message(STATUS "Foliage: no Vulkan or no glslc, so the shaders are not tested")
    return()
endif()

set(from ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
set(compiled ${CMAKE_CURRENT_BINARY_DIR}/compiled)
include(../common/cmake/Shaders.cmake)
shader_vertex(leaves_shadow leaves_shadow 2 "at.x, at.y")
shader_compile(${from}/leaves_shadow.frag leaves_shadow.frag)
shader_vertex(leaves leaves 11
    "at.x, at.y, parts.x, parts.y, parts.z, parts.w, through.x, through.y, spot.x, spot.y, spot.z")
shader_compile(${from}/leaves.frag leaves.frag)
shader_compile(${from}/leaves.frag opened_leaves.frag -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/openings)
shader_vertex(trunk trunk 16
    "at.x, at.y, shadeAndFog.x, shadeAndFog.y, spot.x, spot.y, spot.z, right.x, right.y, right.z, up.x, up.y, up.z, facing.x, facing.y, facing.z")
shader_vertex(trunk_shadow trunk_shadow 1 "0.0")
shader_compile(${from}/trunk.frag trunk.frag)
shader_compile(${from}/trunk.frag opened_trunk.frag -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/openings)
foreach(show 1 2 3 4 5)
    shader_compile(${from}/trunk.frag shown${show}_trunk.frag -DSHOW=${show} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/openings)
endforeach()
add_custom_target(foliage_shaders DEPENDS ${outputs})

add_library(foliage_card INTERFACE)
add_dependencies(foliage_card foliage_shaders)
target_compile_definitions(foliage_card INTERFACE FOLIAGE_COMPILED="${compiled}")
target_link_libraries(foliage_card INTERFACE septim_foliage septim_card)

add_executable(foliage_case tools/FoliageCase.cpp)
target_link_libraries(foliage_case PRIVATE foliage_card)
target_include_directories(foliage_case PRIVATE ../common/tests)

add_executable(foliage_card_tests tests/TestCard.cpp)
target_link_libraries(foliage_card_tests PRIVATE foliage_card septim_test)
target_compile_definitions(foliage_card_tests PRIVATE _CRT_SECURE_NO_WARNINGS) # For getenv with MSVC.
add_test(NAME foliage_card COMMAND foliage_card_tests)
