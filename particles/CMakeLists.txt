# septim_particles: fire, smoke, sparks and other effects made of many small pictures.
add_library(septim_particles STATIC src/Births.cpp src/Copy.cpp src/Effect.cpp src/Exact.cpp src/Forces.cpp
            src/System.cpp src/Timeline.cpp)
target_include_directories(septim_particles PUBLIC include)
# Without this a compiler may join a * b + c into one step where the processor can, and the same seed would give other
# particles on another computer.
if(NOT MSVC)
    target_compile_options(septim_particles PRIVATE -ffp-contract=off)
endif()

if(PROJECT_IS_TOP_LEVEL)
    add_executable(particle_measure tools/ParticleMeasure.cpp)
    target_include_directories(particle_measure PRIVATE src)
    target_link_libraries(particle_measure PRIVATE septim_particles)
    add_executable(particle_time tools/ParticleTime.cpp)
    target_include_directories(particle_time PRIVATE src)
    target_link_libraries(particle_time PRIVATE septim_particles)
endif()

if(SEPTIM_PARTS_TESTS)
    find_package(Threads REQUIRED)
    add_executable(particles_tests tests/CountMemory.cpp tests/TestCases.cpp tests/TestParticles.cpp
                   tests/TestRules.cpp tests/TestTimeline.cpp)
    target_include_directories(particles_tests PRIVATE src tools)
    target_link_libraries(particles_tests PRIVATE septim_particles septim_test Threads::Threads)
    target_compile_definitions(particles_tests
                               PRIVATE SEPTIM_PARTICLE_CASES="${CMAKE_CURRENT_SOURCE_DIR}/measured/cases.json")
    add_test(NAME particles COMMAND particles_tests)
endif()
