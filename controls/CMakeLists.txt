# septim_controls: from keys, mouse and pad to actions, plain states in and plain answers out.
add_library(septim_controls STATIC src/Actions.cpp src/Choose.cpp src/Controls.cpp src/Holds.cpp src/Look.cpp
            src/Pads.cpp src/Settings.cpp src/Strokes.cpp src/Walk.cpp src/When.cpp)
target_include_directories(septim_controls PUBLIC include)

if(SEPTIM_PARTS_TESTS)
    add_executable(controls_tests tests/TestControls.cpp tests/TestHolds.cpp tests/TestLayout.cpp tests/TestLook.cpp
                   tests/TestStrange.cpp tests/TestStrokes.cpp tests/TestWalk.cpp)
    target_link_libraries(controls_tests PRIVATE septim_controls septim_test)
    add_test(NAME controls COMMAND controls_tests)
endif()
