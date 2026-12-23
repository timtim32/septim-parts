# septim_test: the test helper with its main(). A part's tests link it and hold TEST_CASEs only.
if(SEPTIM_PARTS_TESTS)
    add_library(septim_test OBJECT tests/Main.cpp)
    target_include_directories(septim_test PUBLIC tests)

    add_executable(common_tests tests/TestCheck.cpp)
    target_link_libraries(common_tests PRIVATE septim_test)
    add_test(NAME common COMMAND common_tests)
endif()
