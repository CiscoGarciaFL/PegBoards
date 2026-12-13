add_executable(pegboards_runtime_tests
    test_runtime.c
)

target_link_libraries(pegboards_runtime_tests PRIVATE pegboards_runtime)

if(MSVC)
    target_compile_options(pegboards_runtime_tests PRIVATE /W4 /permissive-)
else()
    target_compile_options(pegboards_runtime_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME pegboards_runtime_tests COMMAND pegboards_runtime_tests)
