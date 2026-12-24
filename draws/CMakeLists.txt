# septim_draws: checks each draw as one complete order, and says what the card must be told anew.
add_library(septim_draws STATIC src/Draws.cpp)
target_include_directories(septim_draws PUBLIC include)

if(PROJECT_IS_TOP_LEVEL)

    add_executable(draws_compare tools/DrawsCompare.cpp)
    target_link_libraries(draws_compare PRIVATE septim_draws)
    target_include_directories(draws_compare PRIVATE ../common/tests)
endif()

if(SEPTIM_PARTS_TESTS)
    add_executable(draws_tests tests/TestDraws.cpp)
    target_link_libraries(draws_tests PRIVATE septim_draws septim_test)
    add_test(NAME draws COMMAND draws_tests)
endif()
