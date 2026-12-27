# septim_models: reads the game's model and animation files.
add_library(septim_models STATIC src/Looks.cpp src/Model.cpp src/Nodes.cpp src/Skins.cpp src/Solids.cpp)
target_include_directories(septim_models PUBLIC include)

# The tool and the tests also use the description of the blocks.
if(PROJECT_IS_TOP_LEVEL OR SEPTIM_PARTS_TESTS)
    find_package(Threads REQUIRED)
endif()
if(PROJECT_IS_TOP_LEVEL)
    add_executable(model_info tools/ModelInfo.cpp)
    target_include_directories(model_info PRIVATE src)
    target_link_libraries(model_info PRIVATE septim_models Threads::Threads)
endif()

if(SEPTIM_PARTS_TESTS)
    add_executable(models_tests tests/TestLooks.cpp tests/TestModels.cpp tests/TestNodes.cpp
                   tests/TestSolids.cpp)
    target_include_directories(models_tests PRIVATE src)
    target_link_libraries(models_tests PRIVATE septim_models septim_test Threads::Threads)
    add_test(NAME models COMMAND models_tests "models ")
    add_test(NAME models_damaged COMMAND models_tests "damaged: ")
endif()
