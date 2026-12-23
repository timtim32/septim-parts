cmake_minimum_required(VERSION 3.21)
project(septim_parts CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SEPTIM_PARTS_TESTS "Build the tests" ${PROJECT_IS_TOP_LEVEL})
if(SEPTIM_PARTS_TESTS)
    enable_testing()
endif()

# Warnings are errors here, not for a project that takes the parts over.
if(PROJECT_IS_TOP_LEVEL)
    if(MSVC)
        add_compile_options(/W4 /WX /utf-8 /permissive-)
    else()
        add_compile_options(-Wall -Wextra -Wpedantic -Werror)
    endif()
endif()

add_subdirectory(common)
add_subdirectory(animation)
add_subdirectory(movie)
add_subdirectory(trees)
add_subdirectory(models)
add_subdirectory(particles)
add_subdirectory(geometry)
add_subdirectory(pictures)
