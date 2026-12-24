# septim_after_effects: what a program gives to the shaders in shaders/. Its header can be read by C++14.
add_library(septim_after_effects STATIC src/AfterEffects.cpp)
target_include_directories(septim_after_effects PUBLIC include)
set_target_properties(septim_after_effects PROPERTIES CXX_STANDARD 14)

if(SEPTIM_PARTS_TESTS)
    add_executable(after_effects_tests tests/TestAfterEffects.cpp)
    target_link_libraries(after_effects_tests PRIVATE septim_after_effects septim_test)
    add_test(NAME after_effects COMMAND after_effects_tests)
endif()

# Drawing with the shaders, where there is Vulkan and glslc. Without a graphics card the test says that it was skipped.
option(SEPTIM_AFTER_EFFECTS_CARD "Test the shaders of the after-effects on the graphics card, when Vulkan is there" ON)
if(NOT PROJECT_IS_TOP_LEVEL OR NOT SEPTIM_AFTER_EFFECTS_CARD OR NOT SEPTIM_PARTS_TESTS)
    return()
endif()
find_package(Vulkan QUIET)
if(NOT Vulkan_FOUND OR NOT Vulkan_GLSLC_EXECUTABLE)
    message(STATUS "After-effects: no Vulkan or no glslc, so the shaders are not tested")
    return()
endif()

set(from ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
set(compiled ${CMAKE_CURRENT_BINARY_DIR}/compiled)
include(../common/cmake/Shaders.cmake)
shader_compile(${from}/whole.vert whole.vert)
foreach(step night_sight smaller average brightness bright_part blur older_glow hit menu local_map)
    shader_compile(${from}/${step}.frag ${step}.frag)
endforeach()
shader_compile(${from}/brightness.frag brightness_glow.frag -DGLOW)
shader_compile(${from}/bright_part.frag older_bright_part.frag -DOLDER)
add_custom_target(after_effects_shaders DEPENDS ${outputs})

add_library(after_effects_card INTERFACE)
add_dependencies(after_effects_card after_effects_shaders)
target_compile_definitions(after_effects_card INTERFACE AFTER_EFFECTS_COMPILED="${compiled}")
target_include_directories(after_effects_card INTERFACE tests)
target_link_libraries(after_effects_card INTERFACE septim_after_effects septim_card)

add_executable(after_effects_case tools/AfterEffectsCase.cpp)
target_link_libraries(after_effects_case PRIVATE after_effects_card)
target_include_directories(after_effects_case PRIVATE ../common/tests)

add_executable(after_effects_card_tests tests/TestCard.cpp)
target_link_libraries(after_effects_card_tests PRIVATE after_effects_card septim_test)
target_compile_definitions(after_effects_card_tests PRIVATE _CRT_SECURE_NO_WARNINGS) # For getenv with MSVC.
add_test(NAME after_effects_card COMMAND after_effects_card_tests)
