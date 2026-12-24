# CMake generated Testfile for 
# Source directory: /Users/tim.janssen/Projects/septim-parts-worktrees/walking/walking
# Build directory: /Users/tim.janssen/Projects/septim-parts-worktrees/walking/build-san/walking
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test("walking" "/Users/tim.janssen/Projects/septim-parts-worktrees/walking/build-san/walking/walking_tests")
set_tests_properties("walking" PROPERTIES  _CMAKE_TEST_BUILD_DEPENDS "/Users/tim.janssen/Projects/septim-parts-worktrees/walking/build-san/walking/walking_tests" _BACKTRACE_TRIPLES "/Users/tim.janssen/Projects/septim-parts-worktrees/walking/walking/CMakeLists.txt;42;add_test;/Users/tim.janssen/Projects/septim-parts-worktrees/walking/walking/CMakeLists.txt;0;")
subdirs("jolt")
