# septim_trees: reads the game's tree files.
add_library(septim_trees STATIC src/TreeFile.cpp)
target_include_directories(septim_trees PUBLIC include)
