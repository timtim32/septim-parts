# septim_rules: the rules of a person, plain numbers in and plain numbers out.
add_library(septim_rules STATIC src/Blows.cpp src/Liking.cpp src/Prices.cpp src/Settings.cpp src/Skills.cpp src/Stealth.cpp
            src/Steps.cpp src/Values.cpp src/Walking.cpp)
target_include_directories(septim_rules PUBLIC include)

if(SEPTIM_PARTS_TESTS)
    add_executable(rules_tests tests/TestBlows.cpp tests/TestLiking.cpp tests/TestPrices.cpp tests/TestSettings.cpp
                   tests/TestSkills.cpp tests/TestStealth.cpp tests/TestStrange.cpp tests/TestValues.cpp
                   tests/TestWalking.cpp)
    target_link_libraries(rules_tests PRIVATE septim_rules septim_test)
    add_test(NAME rules COMMAND rules_tests)
endif()
