# septim_shadows: what a program gives to the shaders in shaders/. Its header can be read by C++14.
add_library(septim_shadows STATIC src/Shadows.cpp)
target_include_directories(septim_shadows PUBLIC include)
target_link_libraries(septim_shadows PUBLIC septim_common)
set_target_properties(septim_shadows PROPERTIES CXX_STANDARD 14)

if(SEPTIM_PARTS_TESTS)
    add_executable(shadows_tests tests/TestShadows.cpp)
    target_link_libraries(shadows_tests PRIVATE septim_shadows septim_test)
    add_test(NAME shadows COMMAND shadows_tests)
endif()

# Drawing with the shaders, where there is Vulkan and glslc. Without a graphics card the test says that it was skipped.
option(SEPTIM_SHADOWS_CARD "Test the shaders of the shadows on the graphics card, when Vulkan is there" ON)
if(NOT PROJECT_IS_TOP_LEVEL OR NOT SEPTIM_SHADOWS_CARD OR NOT SEPTIM_PARTS_TESTS)
    return()
endif()
find_package(Vulkan QUIET)
if(NOT Vulkan_FOUND OR NOT Vulkan_GLSLC_EXECUTABLE)
    message(STATUS "Shadows: no Vulkan or no glslc, so the shaders are not tested")
    return()
endif()

set(from ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
set(compiled ${CMAKE_CURRENT_BINARY_DIR}/compiled)
include(../common/cmake/Shaders.cmake)
foreach(shape solid holes body body_holes)
    shader_vertex(${shape} ${shape} 1 "0.0")
endforeach()
shader_compile(${from}/holes.frag holes.frag)
add_custom_target(shadows_shaders DEPENDS ${outputs})

add_library(shadows_card INTERFACE)
add_dependencies(shadows_card shadows_shaders)
target_include_directories(shadows_card INTERFACE tests)
target_compile_definitions(shadows_card INTERFACE SHADOWS_COMPILED="${compiled}")
target_link_libraries(shadows_card INTERFACE septim_shadows septim_card)

add_executable(shadows_case tools/ShadowsCase.cpp)
target_link_libraries(shadows_case PRIVATE shadows_card)
target_include_directories(shadows_case PRIVATE ../common/tests)

add_executable(shadows_card_tests tests/TestCard.cpp)
target_link_libraries(shadows_card_tests PRIVATE shadows_card septim_test)
target_compile_definitions(shadows_card_tests PRIVATE _CRT_SECURE_NO_WARNINGS) # For getenv with MSVC.
add_test(NAME shadows_card COMMAND shadows_card_tests)
