# Compiles the shaders of a part for its tests. A part that includes this sets `from`, its folder with shaders, and `compiled`,
# where they go, and afterwards makes a target of `outputs`.
file(MAKE_DIRECTORY ${compiled})
file(GLOB pieces CONFIGURE_DEPENDS ${from}/*.glsl ${CMAKE_CURRENT_SOURCE_DIR}/tests/openings/*.glsl
     ${CMAKE_CURRENT_LIST_DIR}/../shaders/*.glsl)
set(outputs)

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
