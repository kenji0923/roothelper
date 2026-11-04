if(NOT IS_ABSOLUTE "${ROOTHELPER_TEST_BINARY_DIR}" OR
   NOT EXISTS "${ROOTHELPER_TEST_BINARY_DIR}/CMakeCache.txt")
    message(FATAL_ERROR "An absolute configured build directory is required")
endif()

# Only this suite's generated files are replaced. Other build artifacts are retained.
set(output_dir "${ROOTHELPER_TEST_BINARY_DIR}/graphics-tests")
file(REMOVE_RECURSE "${output_dir}")
file(MAKE_DIRECTORY "${output_dir}")
message(STATUS "Graphics test output: ${output_dir}")
