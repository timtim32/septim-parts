# Jolt Physics, built from its own list of files. Its warnings are its own affair.
set_property(DIRECTORY PROPERTY COMPILE_OPTIONS "")
set(PHYSICS_REPO_ROOT "${SEPTIM_JOLT}")
include("${SEPTIM_JOLT}/Jolt/Jolt.cmake")
