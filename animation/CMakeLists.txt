# septim_animation: the values of an animation at any moment, and playing several animations at once.
add_library(septim_animation STATIC src/Animation.cpp src/Binding.cpp src/Clock.cpp src/Make.cpp src/Movers.cpp
            src/Player.cpp src/Shapes.cpp src/Thing.cpp)
target_include_directories(septim_animation PUBLIC include)

if(PROJECT_IS_TOP_LEVEL)
    add_executable(animation_compare tools/Compare.cpp)
    target_link_libraries(animation_compare PRIVATE septim_animation)

    add_executable(animation_plays tools/ComparePlays.cpp)
    target_link_libraries(animation_plays PRIVATE septim_animation)

    add_executable(animation_things tools/CompareThings.cpp)
    target_link_libraries(animation_things PRIVATE septim_animation)
endif()

if(SEPTIM_PARTS_TESTS)
    find_package(Threads REQUIRED)
    add_executable(animation_tests tests/TestCases.cpp tests/TestHostile.cpp tests/TestMovers.cpp
                   tests/TestPlayer.cpp tests/TestSoft.cpp tests/TestThing.cpp tests/TestValues.cpp)
    target_link_libraries(animation_tests PRIVATE septim_animation septim_test Threads::Threads)
    target_compile_definitions(animation_tests PRIVATE SEPTIM_ANIMATION_CASES="${CMAKE_CURRENT_SOURCE_DIR}/tests/cases")
    add_test(NAME animation COMMAND animation_tests)
endif()
