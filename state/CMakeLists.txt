# septim_state: what differs from the records, for each thing in the world by its number.
add_library(septim_state STATIC src/Bags.cpp src/Days.cpp src/Rules.cpp src/Saving.cpp src/State.cpp)
target_include_directories(septim_state PUBLIC include)
target_link_libraries(septim_state PUBLIC septim_common septim_records)

if(SEPTIM_PARTS_TESTS)
    add_executable(state_tests tests/TestBags.cpp tests/TestRules.cpp tests/TestSaves.cpp tests/TestThings.cpp)
    target_link_libraries(state_tests PRIVATE septim_state septim_test)
    add_test(NAME state COMMAND state_tests)
endif()
