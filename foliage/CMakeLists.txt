# septim_foliage: what a program gives to the shaders in shaders/. Its header can be read by C++14.
add_library(septim_foliage STATIC src/Foliage.cpp)
target_include_directories(septim_foliage PUBLIC include)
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
file(MAKE_DIRECTORY ${compiled})
file(GLOB pieces CONFIGURE_DEPENDS ${from}/*.glsl tests/openings/*.glsl)
set(outputs)
function(foliage_compile source name)
    add_custom_command(
        OUTPUT ${compiled}/${name}.spv
        COMMAND ${Vulkan_GLSLC_EXECUTABLE} --target-env=vulkan1.1 -Werror -O ${ARGN} -I ${from} ${source} -o ${compiled}/${name}.spv
        DEPENDS ${source} ${pieces})
    set(outputs ${outputs} ${compiled}/${name}.spv PARENT_SCOPE)
endfunction()
# A vertex half, and the same one that also writes down what it gives: its place on the screen and then `values`, which are
# `count` numbers more.
macro(foliage_vertex name count values)
    foliage_compile(${from}/${name}.vert ${name}.vert)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${from}/${name}.vert)
    file(READ ${from}/${name}.vert text)
    string(REPLACE "void main()" "void Given()" text "${text}")
    string(APPEND text "
layout(std430, set = 2, binding = 0) writeonly buffer Seen
{
    float seen[];
};

void main()
{
    Given();
    const float all[] = float[](gl_Position.x, gl_Position.y, gl_Position.z, gl_Position.w, ${values});
    for (int i = 0; i < ${count} + 4; ++i)
        seen[gl_VertexIndex * (${count} + 4) + i] = all[i];
    gl_PointSize = 1.0;
}
")
    file(CONFIGURE OUTPUT ${compiled}/seen_${name}.vert CONTENT "${text}" @ONLY)
    foliage_compile(${compiled}/seen_${name}.vert seen_${name}.vert)
endmacro()
foliage_vertex(leaves_shadow 2 "at.x, at.y")
foliage_compile(${from}/leaves_shadow.frag leaves_shadow.frag)
foliage_vertex(leaves 11
    "at.x, at.y, parts.x, parts.y, parts.z, parts.w, through.x, through.y, spot.x, spot.y, spot.z")
foliage_compile(${from}/leaves.frag leaves.frag)
foliage_compile(${from}/leaves.frag opened_leaves.frag -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/openings)
foliage_vertex(trunk 16
    "at.x, at.y, shadeAndFog.x, shadeAndFog.y, spot.x, spot.y, spot.z, right.x, right.y, right.z, up.x, up.y, up.z, facing.x, facing.y, facing.z")
foliage_vertex(trunk_shadow 1 "0.0")
foliage_compile(${from}/trunk.frag trunk.frag)
foliage_compile(${from}/trunk.frag opened_trunk.frag -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/openings)
foreach(show 1 2 3 4)
    foliage_compile(${from}/trunk.frag shown${show}_trunk.frag -DSHOW=${show} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/openings)
endforeach()
add_custom_target(foliage_shaders DEPENDS ${outputs})

add_library(foliage_card STATIC tests/Card.cpp)
add_dependencies(foliage_card foliage_shaders)
target_include_directories(foliage_card PUBLIC tests)
target_compile_definitions(foliage_card PUBLIC FOLIAGE_COMPILED="${compiled}")
target_link_libraries(foliage_card PUBLIC septim_foliage Vulkan::Vulkan)
if(NOT MSVC)
    # Vulkan's structs are filled in by name after their first number.
    target_compile_options(foliage_card PRIVATE -Wno-missing-field-initializers)
endif()

add_executable(foliage_case tools/FoliageCase.cpp)
target_link_libraries(foliage_case PRIVATE foliage_card)
target_include_directories(foliage_case PRIVATE ../common/tests)

add_executable(foliage_card_tests tests/TestCard.cpp)
target_link_libraries(foliage_card_tests PRIVATE foliage_card septim_test)
target_compile_definitions(foliage_card_tests PRIVATE _CRT_SECURE_NO_WARNINGS) # For getenv with MSVC.
add_test(NAME foliage_card COMMAND foliage_card_tests)
