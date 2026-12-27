# septim_common: what the shaders of several parts share, in shaders/, and what feeds it. Its header can be read by C++14.
add_library(septim_common INTERFACE)
target_include_directories(septim_common INTERFACE include)

# septim_test: the test helper with its main(). A part's tests link it and hold TEST_CASEs only.
if(SEPTIM_PARTS_TESTS)
    add_library(septim_test OBJECT tests/Main.cpp)
    target_include_directories(septim_test PUBLIC tests)

    add_executable(common_tests tests/TestBytes.cpp tests/TestCheck.cpp tests/TestFrame.cpp)
    target_link_libraries(common_tests PRIVATE septim_common septim_test)
    add_test(NAME common COMMAND common_tests)
endif()

# septim_card: draws with any shaders on a graphics card, for the tests and tools of the parts that have shaders. Only built when
# one of them uses it.
if(SEPTIM_PARTS_TESTS AND PROJECT_IS_TOP_LEVEL)
    find_package(Vulkan QUIET)
    if(Vulkan_FOUND)
        add_library(septim_card STATIC EXCLUDE_FROM_ALL tests/card/Card.cpp)
        target_include_directories(septim_card PUBLIC tests tests/card)
        target_link_libraries(septim_card PUBLIC Vulkan::Vulkan)
        if(NOT MSVC)
            # Vulkan's structs are filled in by name after their first number.
            target_compile_options(septim_card PRIVATE -Wno-missing-field-initializers)
        endif()
    endif()
endif()
