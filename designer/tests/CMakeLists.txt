qt_add_executable(board_catalog_model_tests
    test_board_catalog_model.cpp
)

target_link_libraries(board_catalog_model_tests
    PRIVATE
        pegboards_designer_core
        Qt6::Core
        Qt6::Test
)

target_compile_definitions(board_catalog_model_tests PRIVATE
    PEGBOARDS_TEST_CATALOG_PATH="${CMAKE_SOURCE_DIR}/../boards/boards.json"
    PEGBOARDS_TEST_PROFILE_ROOT="${CMAKE_SOURCE_DIR}/../targets"
)

add_test(NAME board_catalog_model_tests COMMAND board_catalog_model_tests)
