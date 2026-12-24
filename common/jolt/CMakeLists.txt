# Jolt Physics for every part that is built on it, and septim_jolt: starting it once.
#
# Jolt comes from outside: a project that has a target Jolt keeps it, or SEPTIM_JOLT names a folder with Jolt/ in it, or
# SEPTIM_FETCH_JOLT gets it from GitHub. Without any of them there is no target Jolt, and those parts are left out.
set(SEPTIM_JOLT "" CACHE PATH "A folder with the source of Jolt Physics, at the commit in walking/README.md")
option(SEPTIM_FETCH_JOLT "Get Jolt Physics from GitHub" OFF)

if(NOT TARGET Jolt)
    if(NOT SEPTIM_JOLT AND SEPTIM_FETCH_JOLT)
        include(FetchContent)
        FetchContent_Declare(septim_jolt_source
            GIT_REPOSITORY https://github.com/jrouwe/JoltPhysics.git
            GIT_TAG cf702b3f421e90f82c8310b0d1691bbc30db87b5
            SOURCE_SUBDIR Jolt) # No CMakeLists.txt there, so nothing is built but what jolt/ says.
        FetchContent_MakeAvailable(septim_jolt_source)
        set(SEPTIM_JOLT "${septim_jolt_source_SOURCE_DIR}")
    endif()
    if(NOT SEPTIM_JOLT)
        return()
    endif()
    add_subdirectory(library)
    get_target_property(jolt_includes Jolt INTERFACE_INCLUDE_DIRECTORIES)
    set_target_properties(Jolt PROPERTIES INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${jolt_includes}")
endif()

add_library(septim_jolt STATIC src/Start.cpp)
target_include_directories(septim_jolt PUBLIC include)
target_link_libraries(septim_jolt PUBLIC Jolt)

if(SEPTIM_PARTS_TESTS)
    # What is built on it, in one world.
    add_executable(jolt_together_tests tests/TestTogether.cpp)
    target_link_libraries(jolt_together_tests PRIVATE septim_walking septim_bodies septim_jolt septim_test)
    add_test(NAME jolt_together COMMAND jolt_together_tests)
endif()
