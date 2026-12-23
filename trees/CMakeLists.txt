# septim_trees: reads the game's tree files.
add_library(septim_trees STATIC src/TreeFile.cpp)
target_include_directories(septim_trees PUBLIC include)

# The tool and the tests also use the table of fields.
if(PROJECT_IS_TOP_LEVEL)
    add_executable(tree_info tools/TreeInfo.cpp)
    target_include_directories(tree_info PRIVATE src)
    target_link_libraries(tree_info PRIVATE septim_trees)
endif()

if(SEPTIM_PARTS_TESTS)
    add_executable(trees_tests tests/TestTreeFile.cpp)
    target_include_directories(trees_tests PRIVATE src)
    target_link_libraries(trees_tests PRIVATE septim_trees septim_test)
    # Two tests, so that the random one, which takes 20 seconds, can run beside the others.
    add_test(NAME trees COMMAND trees_tests "trees ")
    add_test(NAME trees_random COMMAND trees_tests "random: ")
endif()
