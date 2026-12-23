# septim_trees: reads the game's tree files.
add_library(septim_trees STATIC src/TreeFile.cpp)
target_include_directories(septim_trees PUBLIC include)

# The tool and the tests also use the table of fields.
if(PROJECT_IS_TOP_LEVEL)
    add_executable(tree_info tools/TreeInfo.cpp)
    target_include_directories(tree_info PRIVATE src)
    target_link_libraries(tree_info PRIVATE septim_trees)
endif()
