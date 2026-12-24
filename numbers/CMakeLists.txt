# septim_numbers: the numbers that shaders read, in the registers of each, with what changed.
add_library(septim_numbers STATIC src/Numbers.cpp)
target_include_directories(septim_numbers PUBLIC include)

if(PROJECT_IS_TOP_LEVEL)
    add_executable(numbers_time tools/NumbersTime.cpp)
    target_link_libraries(numbers_time PRIVATE septim_numbers)

    add_executable(numbers_compare tools/NumbersCompare.cpp)
    target_link_libraries(numbers_compare PRIVATE septim_numbers)
    target_include_directories(numbers_compare PRIVATE ../common/tests)
endif()

if(SEPTIM_PARTS_TESTS)
    add_executable(numbers_tests tests/TestNumbers.cpp)
    target_link_libraries(numbers_tests PRIVATE septim_numbers septim_test)
    add_test(NAME numbers COMMAND numbers_tests)
endif()
