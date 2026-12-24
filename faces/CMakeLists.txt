# septim_faces: reads the files of faces and works out shape, colour and movements with them.
add_library(septim_faces STATIC src/Files.cpp src/Sums.cpp)
target_include_directories(septim_faces PUBLIC include)
# Without this a compiler may join a * b + c into one step where the processor can. Then a point could differ in its last digits
# from one computer to another, and from an equal point of another part beside it.
if(NOT MSVC)
    target_compile_options(septim_faces PRIVATE -ffp-contract=off)
endif()

# Holds the part to the game's own files, on the computer of somebody who has them.
if(PROJECT_IS_TOP_LEVEL)
    add_executable(faces_compare tools/FacesCompare.cpp)
    target_include_directories(faces_compare PRIVATE ../common/tests)
    target_link_libraries(faces_compare PRIVATE septim_faces)
endif()

if(SEPTIM_PARTS_TESTS)
    add_executable(faces_tests tests/CountMemory.cpp tests/TestCases.cpp tests/TestDamage.cpp tests/TestFaces.cpp)
    target_link_libraries(faces_tests PRIVATE septim_faces septim_test)
    target_compile_definitions(faces_tests PRIVATE SEPTIM_FACES_CASES="${CMAKE_CURRENT_SOURCE_DIR}/tests/cases/")
    add_test(NAME faces COMMAND faces_tests)
endif()
