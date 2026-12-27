# septim_walking: how people and animals move through a world of Jolt Physics bodies (see common/jolt/CMakeLists.txt).
if(NOT TARGET Jolt)
    message(STATUS "walking: left out, because neither SEPTIM_JOLT nor SEPTIM_FETCH_JOLT is set")
    return()
endif()

add_library(septim_walking STATIC src/Person.cpp src/Queries.cpp src/Saving.cpp)
target_include_directories(septim_walking PUBLIC include)
target_link_libraries(septim_walking PUBLIC Jolt PRIVATE septim_common)

if(PROJECT_IS_TOP_LEVEL)
    add_executable(walking_routes tools/Routes.cpp tools/Scene.cpp)
    target_link_libraries(walking_routes PRIVATE septim_walking septim_jolt)
    add_executable(walking_wander tools/WanderMain.cpp tools/Wander.cpp tools/Scene.cpp)
    target_link_libraries(walking_wander PRIVATE septim_walking septim_jolt)
endif()

if(SEPTIM_PARTS_TESTS)
    add_executable(walking_tests tests/TestWalking.cpp tests/TestSizes.cpp tests/TestExact.cpp tools/Scene.cpp tools/Wander.cpp)
    target_include_directories(walking_tests PRIVATE tools)
    target_link_libraries(walking_tests PRIVATE septim_walking septim_jolt septim_test)
    add_test(NAME walking COMMAND walking_tests)
endif()
