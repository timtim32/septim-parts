# septim_after_effects: what a program gives to the shaders in shaders/. Its header can be read by C++14.
add_library(septim_after_effects STATIC src/AfterEffects.cpp)
target_include_directories(septim_after_effects PUBLIC include)
set_target_properties(septim_after_effects PROPERTIES CXX_STANDARD 14)

if(SEPTIM_PARTS_TESTS)
    add_executable(after_effects_tests tests/TestAfterEffects.cpp)
    target_link_libraries(after_effects_tests PRIVATE septim_after_effects septim_test)
    add_test(NAME after_effects COMMAND after_effects_tests)
endif()

include(../common/cmake/Shaders.cmake)
begin_shaders(after_effects)
shader_compile(${from}/whole.vert whole.vert)
foreach(step night_sight smaller average brightness bright_part blur older_glow hit menu local_map)
    shader_compile(${from}/${step}.frag ${step}.frag)
endforeach()
shader_compile(${from}/brightness.frag brightness_glow.frag -DGLOW)
shader_compile(${from}/bright_part.frag older_bright_part.frag -DOLDER)
shader_compile(${from}/smaller.frag smaller_bright.frag -DBRIGHT)
shader_compile(${from}/smaller.frag smaller_along.frag -DINTO=1)
shader_compile(${from}/average.frag average_along.frag -DINTO=1)
end_shaders(after_effects tests/TestCard.cpp)
shader_tool(after_effects_case after_effects tools/AfterEffectsCase.cpp)
# Draws the steps that run in every picture as a program does, pass after pass: whether fewer passes give the same, and the time.
shader_tool(after_effects_row after_effects tools/AfterEffectsRow.cpp)
target_link_libraries(after_effects_row PRIVATE Vulkan::Vulkan)
target_compile_definitions(after_effects_row PRIVATE _CRT_SECURE_NO_WARNINGS) # For getenv with MSVC.
add_test(NAME after_effects_row COMMAND after_effects_row same)
