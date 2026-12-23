# septim_animation: the value of an animation's tracks at any moment.
add_library(septim_animation STATIC src/Animation.cpp src/Make.cpp)
target_include_directories(septim_animation PUBLIC include)

if(PROJECT_IS_TOP_LEVEL)
    add_executable(animation_compare tools/Compare.cpp)
    target_link_libraries(animation_compare PRIVATE septim_animation)
endif()

if(SEPTIM_PARTS_TESTS)
    add_executable(animation_tests tests/TestCases.cpp tests/TestHostile.cpp tests/TestValues.cpp)
    target_link_libraries(animation_tests PRIVATE septim_animation septim_test)
    target_compile_definitions(animation_tests PRIVATE SEPTIM_ANIMATION_CASES="${CMAKE_CURRENT_SOURCE_DIR}/tests/cases")
    add_test(NAME animation COMMAND animation_tests)
endif()
