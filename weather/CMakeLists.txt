# septim_weather: the clock and the weather, plain numbers in and plain numbers out.
add_library(septim_weather STATIC src/Clock.cpp src/Falling.cpp src/Look.cpp src/Settings.cpp src/Sky.cpp src/Weather.cpp)
target_include_directories(septim_weather PUBLIC include)

if(SEPTIM_PARTS_TESTS)
    add_executable(weather_tests tests/TestClock.cpp tests/TestFalling.cpp tests/TestLook.cpp tests/TestSky.cpp
                   tests/TestStrange.cpp)
    target_link_libraries(weather_tests PRIVATE septim_weather septim_test)
    add_test(NAME weather COMMAND weather_tests)
endif()
