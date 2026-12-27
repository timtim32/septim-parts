# septim_bodies: loose things that fall, slide and roll, on Jolt Physics (see common/jolt/CMakeLists.txt).
if(NOT TARGET septim_jolt)
    message(STATUS "bodies: left out, because neither SEPTIM_JOLT nor SEPTIM_FETCH_JOLT is set")
    return()
endif()

add_library(septim_bodies STATIC src/Blows.cpp src/Bounces.cpp src/Joining.cpp src/Looking.cpp src/Pulls.cpp src/Saving.cpp src/Seams.cpp src/Shape.cpp src/Sticking.cpp src/Touching.cpp src/Turning.cpp src/World.cpp)
target_include_directories(septim_bodies PUBLIC include)
target_link_libraries(septim_bodies PRIVATE septim_common septim_jolt)

if(PROJECT_IS_TOP_LEVEL)
    add_executable(bodies_cases tools/Cases.cpp tools/Scene.cpp)
    target_link_libraries(bodies_cases PRIVATE septim_bodies)
    add_executable(bodies_shots tools/Shots.cpp tools/Scene.cpp)
    target_link_libraries(bodies_shots PRIVATE septim_bodies)
    target_compile_definitions(bodies_cases PRIVATE _CRT_SECURE_NO_WARNINGS) # For fopen with MSVC.
endif()

if(SEPTIM_PARTS_TESTS)
    add_executable(bodies_tests tests/TestArrows.cpp tests/TestBlows.cpp tests/TestBounces.cpp tests/TestExact.cpp tests/TestFar.cpp tests/TestJoints.cpp tests/TestPeople.cpp tests/TestPulls.cpp tests/TestSaves.cpp tests/TestSeams.cpp tests/TestShapes.cpp tests/TestTouches.cpp tests/TestTraps.cpp tests/TestWorld.cpp)
    add_executable(bodies_throws tests/TestThrows.cpp)
    add_executable(bodies_cost tests/Cost.cpp) # No test: it only measures.
    target_link_libraries(bodies_cost PRIVATE septim_bodies septim_jolt septim_test)
    foreach(program bodies_tests bodies_throws)
        target_link_libraries(${program} PRIVATE septim_bodies septim_jolt septim_test)
        add_test(NAME ${program} COMMAND ${program})
    endforeach()
endif()
