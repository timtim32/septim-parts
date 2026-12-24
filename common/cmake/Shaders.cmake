# Compiles the shaders of a part and draws with them on a graphics card, for its tests and its tools. A part that has shaders
# calls begin_shaders, then shader_compile and shader_vertex for each one, and at last end_shaders.
set(common_shaders ${CMAKE_CURRENT_LIST_DIR}/../shaders)

# Where there is no Vulkan or no glslc this leaves the CMakeLists.txt of the part. It sets `from`, the folder with shaders,
# `compiled`, where they go, and `openings` for a shader that is compiled with those of the tests.
macro(begin_shaders part)
    string(TOUPPER ${part} upper)
    option(SEPTIM_${upper}_CARD "Test the shaders of ${part} on the graphics card, when Vulkan is there" ON)
    if(NOT PROJECT_IS_TOP_LEVEL OR NOT SEPTIM_${upper}_CARD OR NOT SEPTIM_PARTS_TESTS)
        return()
    endif()
    find_package(Vulkan QUIET)
    if(NOT Vulkan_FOUND OR NOT Vulkan_GLSLC_EXECUTABLE)
        message(STATUS "No Vulkan or no glslc, so the shaders of ${part} are not tested")
        return()
    endif()
    set(from ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
    set(compiled ${CMAKE_CURRENT_BINARY_DIR}/compiled)
    set(openings -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/openings)
    file(MAKE_DIRECTORY ${compiled})
    file(GLOB pieces CONFIGURE_DEPENDS ${from}/*.glsl ${CMAKE_CURRENT_SOURCE_DIR}/tests/openings/*.glsl ${common_shaders}/*.glsl)
    set(outputs)
endmacro()

# `source` as `name`, with more words for the compiler behind them.
function(shader_compile source name)
    add_custom_command(
        OUTPUT ${compiled}/${name}.spv
        COMMAND ${Vulkan_GLSLC_EXECUTABLE} --target-env=vulkan1.1 -Werror -O ${ARGN} -I ${from} ${source} -o ${compiled}/${name}.spv
        DEPENDS ${source} ${pieces})
    set(outputs ${outputs} ${compiled}/${name}.spv PARENT_SCOPE)
endfunction()

# The vertex half `source` as `name`.vert, and the same one as seen_`name`.vert that also writes down what it gives: its place on
# the screen and then `values`, which are `count` numbers more.
macro(shader_vertex source name count values)
    shader_compile(${from}/${source}.vert ${name}.vert ${ARGN})
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${from}/${source}.vert)
    file(READ ${from}/${source}.vert text)
    string(REPLACE "void main()" "void Given()" text "${text}")
    string(APPEND text "
layout(constant_id = 0) const int CORNERS = 0; // How many rows one copy has.
layout(std430, set = 2, binding = 0) writeonly buffer Seen
{
    float seen[];
};

void main()
{
    Given();
    const float all[] = float[](gl_Position.x, gl_Position.y, gl_Position.z, gl_Position.w, ${values});
    for (int i = 0; i < ${count} + 4; ++i)
        seen[(gl_InstanceIndex * CORNERS + gl_VertexIndex) * (${count} + 4) + i] = all[i];
    gl_PointSize = 1.0;
}
")
    file(CONFIGURE OUTPUT ${compiled}/seen_${name}.vert CONTENT "${text}" @ONLY)
    shader_compile(${compiled}/seen_${name}.vert seen_${name}.vert ${ARGN})
endmacro()

# The test `part`_card out of the files behind it, which says that it was skipped when there is no graphics card. What draws
# with the shaders links `part`_card, and finds them in the folder SHADERS_COMPILED.
function(end_shaders part)
    add_custom_target(${part}_shaders DEPENDS ${outputs})
    add_library(${part}_card INTERFACE)
    add_dependencies(${part}_card ${part}_shaders)
    target_include_directories(${part}_card INTERFACE tests)
    target_compile_definitions(${part}_card INTERFACE SHADERS_COMPILED="${compiled}")
    target_link_libraries(${part}_card INTERFACE septim_${part} septim_card)

    add_executable(${part}_card_tests ${ARGN})
    target_link_libraries(${part}_card_tests PRIVATE ${part}_card septim_test)
    target_compile_definitions(${part}_card_tests PRIVATE _CRT_SECURE_NO_WARNINGS) # For getenv with MSVC.
    add_test(NAME ${part}_card COMMAND ${part}_card_tests)
endfunction()

# A tool that draws with the shaders of a part.
function(shader_tool name part source)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE ${part}_card)
endfunction()
