# septim_trees: reads the game's tree files and grows trees from them.
add_library(septim_trees STATIC src/Branches.cpp src/CurveTable.cpp src/Exact.cpp src/Random.cpp src/Stem.cpp
            src/TreeFile.cpp src/Trunk.cpp src/StemMesh.cpp src/Tree.cpp)
target_include_directories(septim_trees PUBLIC include)
# Without this a compiler may join a * b + c into one step where the processor can, and a tree would differ in its last
# digits from one computer to another.
if(NOT MSVC)
    target_compile_options(septim_trees PRIVATE -ffp-contract=off)
endif()

# The tool and the tests also use the table of fields.
if(PROJECT_IS_TOP_LEVEL)
    add_executable(tree_info tools/TreeInfo.cpp)
    target_include_directories(tree_info PRIVATE src)
    target_link_libraries(tree_info PRIVATE septim_trees)

    add_executable(tree_grow tools/TreeGrow.cpp)
    target_link_libraries(tree_grow PRIVATE septim_trees)
endif()

if(SEPTIM_PARTS_TESTS)
    add_executable(trees_tests tests/TestBranches.cpp tests/TestTree.cpp tests/TestTreeFile.cpp
                   tests/TestTrunk.cpp)
    target_include_directories(trees_tests PRIVATE src)
    target_link_libraries(trees_tests PRIVATE septim_trees septim_test)
    target_compile_definitions(trees_tests
                               PRIVATE SEPTIM_RANDOM_BY_SEED="${CMAKE_CURRENT_SOURCE_DIR}/measured/random-by-seed.csv")
    # Tests of their own, so that the slow ones, of 10 to 20 seconds, can run beside the others.
    add_test(NAME trees COMMAND trees_tests "trees ")
    add_test(NAME trees_trunk COMMAND trees_tests "trunk: ")
    add_test(NAME trees_branches COMMAND trees_tests "branches: ")
    add_test(NAME trees_whole COMMAND trees_tests "tree: ")
    add_test(NAME trees_extremes COMMAND trees_tests "extremes: ")
    add_test(NAME trees_random COMMAND trees_tests "random: ")
endif()
