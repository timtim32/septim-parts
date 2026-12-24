# septim_sky: what a program gives to the shaders in shaders/. Its header can be read by C++14.
add_library(septim_sky STATIC src/Sky.cpp)
target_include_directories(septim_sky PUBLIC include)
target_link_libraries(septim_sky PUBLIC septim_common)
set_target_properties(septim_sky PROPERTIES CXX_STANDARD 14)

if(SEPTIM_PARTS_TESTS)
    add_executable(sky_tests tests/TestSky.cpp)
    target_link_libraries(sky_tests PRIVATE septim_sky septim_test)
    add_test(NAME sky COMMAND sky_tests)
endif()

# Drawing with the shaders, where there is Vulkan and glslc. Without a graphics card the test says that it was skipped.
option(SEPTIM_SKY_CARD "Test the shaders of the sky and the rain on the graphics card, when Vulkan is there" ON)
if(NOT PROJECT_IS_TOP_LEVEL OR NOT SEPTIM_SKY_CARD OR NOT SEPTIM_PARTS_TESTS)
    return()
endif()
find_package(Vulkan QUIET)
if(NOT Vulkan_FOUND OR NOT Vulkan_GLSLC_EXECUTABLE)
    message(STATUS "Sky: no Vulkan or no glslc, so the shaders are not tested")
    return()
endif()

set(from ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
set(compiled ${CMAKE_CURRENT_BINARY_DIR}/compiled)
include(../common/cmake/Shaders.cmake)
shader_vertex(dome dome 4 "shown.x, shown.y, shown.z, shown.w")
shader_vertex(picture picture 3 "at.x, at.y, shown")
shader_vertex(drops drops 3 "at.x, at.y, shown")
foreach(half dome picture drops)
    shader_compile(${from}/${half}.frag ${half}.frag)
endforeach()
shader_compile(${from}/drops.frag opened_drops.frag -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/openings)
add_custom_target(sky_shaders DEPENDS ${outputs})

add_library(sky_card INTERFACE)
add_dependencies(sky_card sky_shaders)
target_compile_definitions(sky_card INTERFACE SKY_COMPILED="${compiled}")
target_link_libraries(sky_card INTERFACE septim_sky septim_card)

add_executable(sky_case tools/SkyCase.cpp)
target_link_libraries(sky_case PRIVATE sky_card)
target_include_directories(sky_case PRIVATE ../common/tests)

add_executable(sky_card_tests tests/TestCard.cpp)
target_link_libraries(sky_card_tests PRIVATE sky_card septim_test)
target_compile_definitions(sky_card_tests PRIVATE _CRT_SECURE_NO_WARNINGS) # For getenv with MSVC.
add_test(NAME sky_card COMMAND sky_card_tests)
