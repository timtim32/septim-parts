# septim_water: what a program gives to the shaders in shaders/. Its header can be read by C++14.
add_library(septim_water STATIC src/Water.cpp)
target_include_directories(septim_water PUBLIC include)
set_target_properties(septim_water PROPERTIES CXX_STANDARD 14)

if(SEPTIM_PARTS_TESTS)
    add_executable(water_tests tests/TestWater.cpp)
    target_link_libraries(water_tests PRIVATE septim_water septim_test)
    add_test(NAME water COMMAND water_tests)
endif()

# Drawing with the shaders, where there is Vulkan and glslc. Without a graphics card the test says that it was skipped.
option(SEPTIM_WATER_CARD "Test the shaders of water on the graphics card, when Vulkan is there" ON)
if(NOT PROJECT_IS_TOP_LEVEL OR NOT SEPTIM_WATER_CARD OR NOT SEPTIM_PARTS_TESTS)
    return()
endif()
find_package(Vulkan QUIET)
if(NOT Vulkan_FOUND OR NOT Vulkan_GLSLC_EXECUTABLE)
    message(STATUS "Water: no Vulkan or no glslc, so the shaders are not tested")
    return()
endif()

set(from ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
set(compiled ${CMAKE_CURRENT_BINARY_DIR}/compiled)
include(../common/cmake/Shaders.cmake)
shader_compile(${from}/sheet.vert sheet.vert)
foreach(name waves_across waves rings_step rings)
    shader_compile(${from}/${name}.frag ${name}.frag)
endforeach()
foreach(name rings_step rings)
    shader_compile(${from}/${name}.frag ${name}_wading.frag -DWADING)
endforeach()
add_custom_target(water_shaders DEPENDS ${outputs})

add_library(water_card INTERFACE)
add_dependencies(water_card water_shaders)
target_include_directories(water_card INTERFACE tests ../common/tests)
target_compile_definitions(water_card INTERFACE WATER_COMPILED="${compiled}")
target_link_libraries(water_card INTERFACE septim_water septim_card)

add_executable(water_waves tools/WaterWaves.cpp)
target_link_libraries(water_waves PRIVATE water_card)

add_executable(water_card_tests tests/TestCard.cpp)
target_link_libraries(water_card_tests PRIVATE water_card septim_test)
target_compile_definitions(water_card_tests PRIVATE _CRT_SECURE_NO_WARNINGS) # For getenv with MSVC.
add_test(NAME water_card COMMAND water_card_tests)
