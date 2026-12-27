# septim_moving_models: from the animations in a model file to those of `animation`.
add_library(septim_moving_models STATIC src/Moving.cpp src/Tracks.cpp)
target_include_directories(septim_moving_models PUBLIC include)
target_link_libraries(septim_moving_models PUBLIC septim_animation septim_core septim_models)

if(SEPTIM_PARTS_TESTS)
    add_executable(moving_models_tests tests/TestMoving.cpp)
    target_link_libraries(moving_models_tests PRIVATE septim_moving_models septim_test)
    add_test(NAME moving_models COMMAND moving_models_tests)
endif()
