# septim_things: what a program gives to the shaders in shaders/. Its header can be read by C++14.
add_library(septim_things INTERFACE)
target_include_directories(septim_things INTERFACE include)
target_link_libraries(septim_things INTERFACE septim_common)

# Drawing with the shaders, where there is Vulkan and glslc. Without a graphics card the test says that it was skipped.
option(SEPTIM_THINGS_CARD "Test the shaders of things and bodies on the graphics card, when Vulkan is there" ON)
if(NOT PROJECT_IS_TOP_LEVEL OR NOT SEPTIM_THINGS_CARD OR NOT SEPTIM_PARTS_TESTS)
    return()
endif()
find_package(Vulkan QUIET)
if(NOT Vulkan_FOUND OR NOT Vulkan_GLSLC_EXECUTABLE)
    message(STATUS "Things: no Vulkan or no glslc, so the shaders are not tested")
    return()
endif()

set(from ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
set(compiled ${CMAKE_CURRENT_BINARY_DIR}/compiled)
include(../common/cmake/Shaders.cmake)
set(given "atAndFog.x, atAndFog.y, atAndFog.z, tint.x, tint.y, tint.z, spot.x, spot.y, spot.z, facingThere.x, facingThere.y, facingThere.z, sunWay.x, sunWay.y, sunWay.z, sunMiddle.x, sunMiddle.y, sunMiddle.z")
foreach(shape thing body)
    shader_vertex(${shape} ${shape} 18 "${given}")
endforeach()
shader_compile(${from}/thing.frag thing.frag)
shader_compile(${from}/thing.frag thing_holes.frag -DHOLES)
shader_compile(${from}/thing.frag opened_thing.frag -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/openings)
foreach(show 1 2 3)
    shader_compile(${from}/thing.frag shown${show}_thing.frag -DSHOW=${show} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/openings)
endforeach()
add_custom_target(things_shaders DEPENDS ${outputs})

add_library(things_card INTERFACE)
add_dependencies(things_card things_shaders)
target_compile_definitions(things_card INTERFACE THINGS_COMPILED="${compiled}")
target_link_libraries(things_card INTERFACE septim_things septim_card)

add_executable(things_case tools/ThingsCase.cpp)
target_link_libraries(things_case PRIVATE things_card)
target_include_directories(things_case PRIVATE ../common/tests)

add_executable(things_card_tests tests/TestCard.cpp)
target_link_libraries(things_card_tests PRIVATE things_card septim_test)
target_compile_definitions(things_card_tests PRIVATE _CRT_SECURE_NO_WARNINGS) # For getenv with MSVC.
add_test(NAME things_card COMMAND things_card_tests)
