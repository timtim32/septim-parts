# septim_walking: how people and animals move through a world of Jolt Physics bodies.
#
# Jolt comes from outside: a project that has a target Jolt keeps it, or SEPTIM_JOLT names a folder with Jolt/ in it, or
# SEPTIM_FETCH_JOLT gets it from GitHub. Without any of them this part is left out.
set(SEPTIM_JOLT "" CACHE PATH "A folder with the source of Jolt Physics, at the commit in walking/README.md")
option(SEPTIM_FETCH_JOLT "Get Jolt Physics from GitHub for the walking part" OFF)

if(NOT TARGET Jolt)
    if(NOT SEPTIM_JOLT AND SEPTIM_FETCH_JOLT)
        include(FetchContent)
        FetchContent_Declare(septim_jolt
            GIT_REPOSITORY https://github.com/jrouwe/JoltPhysics.git
            GIT_TAG cf702b3f421e90f82c8310b0d1691bbc30db87b5
            SOURCE_SUBDIR Jolt) # No CMakeLists.txt there, so nothing is built but what jolt/ says.
        FetchContent_MakeAvailable(septim_jolt)
        set(SEPTIM_JOLT "${septim_jolt_SOURCE_DIR}")
    endif()
    if(NOT SEPTIM_JOLT)
        message(STATUS "walking: left out, because neither SEPTIM_JOLT nor SEPTIM_FETCH_JOLT is set")
        return()
    endif()
    add_subdirectory(jolt)
    get_target_property(jolt_includes Jolt INTERFACE_INCLUDE_DIRECTORIES)
    set_target_properties(Jolt PROPERTIES INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${jolt_includes}")
endif()

add_library(septim_walking STATIC src/Person.cpp src/Queries.cpp)
target_include_directories(septim_walking PUBLIC include)
target_link_libraries(septim_walking PUBLIC Jolt)

if(PROJECT_IS_TOP_LEVEL)
    add_executable(walking_routes tools/Routes.cpp tools/Scene.cpp)
    target_link_libraries(walking_routes PRIVATE septim_walking)
    add_executable(walking_wander tools/WanderMain.cpp tools/Wander.cpp tools/Scene.cpp)
    target_link_libraries(walking_wander PRIVATE septim_walking)
endif()

if(SEPTIM_PARTS_TESTS)
    add_executable(walking_tests tests/TestWalking.cpp tools/Scene.cpp tools/Wander.cpp)
    target_include_directories(walking_tests PRIVATE tools)
    target_link_libraries(walking_tests PRIVATE septim_walking septim_test)
    add_test(NAME walking COMMAND walking_tests)
endif()
