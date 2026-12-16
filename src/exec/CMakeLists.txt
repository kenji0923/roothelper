add_executable(TestGraphics test_graphics.cpp)
add_executable(TestDataSaver test_data_saver.cpp)
add_executable(TestLogAxisLabels test_log_axis_labels.cpp)
add_executable(TestLegendPlacement test_legend_placement.cpp)
add_executable(TestAxisLabelSpace test_axis_label_space.cpp)
add_executable(TestTwoColumnCanvas test_two_column_canvas.cpp)

set(graphics_tests
    TestGraphics
    TestDataSaver
    TestLogAxisLabels
    TestLegendPlacement
    TestAxisLabelSpace
    TestTwoColumnCanvas
)
set(graphics_output_dir "${CMAKE_BINARY_DIR}/graphics-tests")

find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_program(ROOTHELPER_PDFTOPPM NAMES pdftoppm REQUIRED)
execute_process(COMMAND "${Python3_EXECUTABLE}" -c "from PIL import Image"
    RESULT_VARIABLE pillow_status ERROR_QUIET)
if(NOT pillow_status EQUAL 0)
    message(FATAL_ERROR "Graphics regression requires Pillow for ${Python3_EXECUTABLE}")
endif()

# A fixture also resets the output when running CTest directly (including a subset).
add_test(NAME GraphicsOutputPrepare
    COMMAND "${CMAKE_COMMAND}"
        "-DROOTHELPER_TEST_BINARY_DIR=${CMAKE_BINARY_DIR}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/prepare_graphics_output.cmake"
)
set_tests_properties(GraphicsOutputPrepare PROPERTIES
    FIXTURES_SETUP graphics_output
    LABELS graphics
)

foreach(test IN LISTS graphics_tests)
    target_link_libraries(${test} PRIVATE RootHelper)
    add_test(NAME ${test} COMMAND ${test})
    set_tests_properties(${test} PROPERTIES
        WORKING_DIRECTORY "${graphics_output_dir}"
        FIXTURES_REQUIRED graphics_output
        FIXTURES_SETUP graphics_figures
        LABELS graphics
        TIMEOUT 120
    )
endforeach()

# Requiring the fixture also runs all figure producers when selecting this test alone.
add_test(NAME TestGraphicsRegression
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/compare_graphics.py"
        --figures "${graphics_output_dir}"
        --references "${CMAKE_CURRENT_SOURCE_DIR}/reference/graphics"
        --output "${CMAKE_BINARY_DIR}/graphics-regression"
        --pdftoppm "${ROOTHELPER_PDFTOPPM}"
        --root-version "${ROOT_VERSION}"
)
set_tests_properties(TestGraphicsRegression PROPERTIES
    FIXTURES_REQUIRED graphics_figures
    LABELS graphics
    TIMEOUT 180
)

add_custom_target(check-graphics
    COMMAND "${CMAKE_CTEST_COMMAND}" --test-dir "${CMAKE_BINARY_DIR}"
        --output-on-failure --label-regex "^graphics$" --parallel 1
    DEPENDS ${graphics_tests}
    COMMENT "Run graphics tests; figures: ${graphics_output_dir}"
    USES_TERMINAL
    VERBATIM
)

add_test(NAME TestProcessPDF
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_process_pdf.py"
      "${CMAKE_CURRENT_SOURCE_DIR}/../../script/ProcessPDF")
set_tests_properties(TestProcessPDF PROPERTIES LABELS conversion TIMEOUT 60)
